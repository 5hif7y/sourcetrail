#!/usr/bin/env python3
"""Index inline-assembly fixtures for several targets with sourcetrail_cli and check them.

Usage: run.py <sourcetrail_cli> [work-dir]

Each case is one project with a single source file and the source group's
cross-compilation target options (see README.md). A case passes when the file is
indexed, the indexer did not crash, the function is recorded and the errors are the
expected ones.
"""

import os
import shutil
import sqlite3
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))

# name: (source file, function, target triple, extra compiler flags, expected error or None)
CASES = {
    "ms-x86_64-windows": ("ms_x86.cpp", "ms_x86", ("x86_64", "pc", "windows", "msvc"), [], None),
    "ms-i686-windows": ("ms_x86.cpp", "ms_x86", ("i686", "pc", "windows", "msvc"), [], None),
    "ms-x86_64-linux": ("ms_x86.cpp", "ms_x86", ("x86_64", "unknown", "linux", "gnu"), ["-fasm-blocks"], None),
    "gnu-x86_64-linux": ("gnu_x86.cpp", "gnu_x86", ("x86_64", "unknown", "linux", "gnu"), [], None),
    "gnu-aarch64-linux": ("gnu_arm64.cpp", "gnu_arm64", ("aarch64", "unknown", "linux", "gnu"), [], None),
    "gnu-riscv64-linux": ("gnu_riscv.cpp", "gnu_riscv", ("riscv64", "unknown", "linux", "gnu"), [], None),
    # Clang supports MS-style blocks only for x86: this error is expected on every host.
    "ms-aarch64-windows": ("ms_x86.cpp", "ms_x86", ("aarch64", "pc", "windows", "msvc"), ["-fasm-blocks"],
                           "unsupported architecture 'aarch64' for MS-style inline assembly"),
}

PROJECT = """<?xml version="1.0" encoding="utf-8" ?>
<config>
    <source_groups>
        <source_group_inline_asm>
            <compiler_flags>{flags}</compiler_flags>
            <cpp_standard>c++20</cpp_standard>
            <cross_compilation>
                <target>
                    <abi>{abi}</abi>
                    <arch>{arch}</arch>
                    <sys>{sys}</sys>
                    <vendor>{vendor}</vendor>
                </target>
                <target_options_enabled>1</target_options_enabled>
            </cross_compilation>
            <name>inline asm</name>
            <source_extensions>
                <source_extension>.cpp</source_extension>
            </source_extensions>
            <source_paths>
                <source_path>./src</source_path>
            </source_paths>
            <status>enabled</status>
            <type>Empty C++ Source Group</type>
        </source_group_inline_asm>
    </source_groups>
    <version>8</version>
</config>
"""


def run_case(cli, work, name, case):
    source, function, (arch, vendor, system, abi), flags, expected = case
    project_dir = os.path.join(work, name)
    shutil.rmtree(project_dir, ignore_errors=True)
    os.makedirs(os.path.join(project_dir, "src"))
    shutil.copy(os.path.join(HERE, "src", source), os.path.join(project_dir, "src", source))
    project = os.path.join(project_dir, "inline_asm.srctrlprj")
    with open(project, "w") as f:
        f.write(PROJECT.format(
            flags="".join(f"<compiler_flag>{flag}</compiler_flag>" for flag in flags),
            arch=arch, vendor=vendor, sys=system, abi=abi))
    out = subprocess.run([cli, "--refresh=all", project], capture_output=True, text=True, errors="replace")
    log = out.stdout + out.stderr
    problems = []
    if out.returncode != 0:
        problems.append(f"sourcetrail_cli exited with {out.returncode}")
    if "crashed translation unit" in log:
        problems.append("the indexer crashed")
    db = sqlite3.connect(os.path.join(project_dir, "inline_asm.srctrldb"))
    files = [p for (p,) in db.execute("select path from file") if p.replace("\\", "/").endswith("/" + source)]
    if not files:
        problems.append(f"{source} was not indexed")
    if not db.execute("select count(*) from node where serialized_name like ?", (f"%{function}%",)).fetchone()[0]:
        problems.append(f"{function} was not recorded")
    # Sourcetrail stores the messages with doubled single quotes.
    errors = sorted({message.replace("''", "'") for (message,) in db.execute("select message from error")})
    if errors != ([expected] if expected else []):
        problems.append(f"errors {errors}, expected {[expected] if expected else []}")
    triple = f"{arch}-{vendor}-{system}-{abi} {' '.join(flags)}".strip()
    print(f"{'PASS' if not problems else 'FAIL'} {name} (--target={triple})")
    for problem in problems:
        print(f"     {problem}")
    if problems:
        # The end of the CLI's own log says why (plugin not loaded, indexer failed, ...).
        lines = [line for line in log.splitlines() if line.strip()]
        print("     --- sourcetrail_cli output (last 25 lines) ---")
        for line in lines[-25:]:
            print(f"     | {line}")
    return not problems


def main():
    cli = sys.argv[1]
    work = sys.argv[2] if len(sys.argv) > 2 else tempfile.mkdtemp(prefix="sourcetrail-inline-asm-")
    os.makedirs(work, exist_ok=True)
    results = [run_case(cli, work, name, case) for name, case in CASES.items()]
    print(f"{sum(results)}/{len(results)} passed")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
