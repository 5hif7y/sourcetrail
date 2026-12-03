"""Pruebas de synth_cdb.py: python -m unittest discover -s .claude/skills/sourcetrail/scripts"""

import json
import os
import sqlite3
import sys
import tempfile
import textwrap
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import synth_cdb  # noqa: E402


def write(root, rel, text=""):
    path = os.path.join(root, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(textwrap.dedent(text))
    return synth_cdb.norm(path)


def run(argv):
    """Corre el subcomando y devuelve (entradas, informe)."""
    with tempfile.TemporaryDirectory() as out:
        output, report = os.path.join(out, "cdb.json"), os.path.join(out, "report.json")
        code = synth_cdb.main(argv + ["-o", output, "--report", report])
        with open(output, encoding="utf-8") as f:
            entries = json.load(f)
        with open(report, encoding="utf-8") as f:
            return code, entries, json.load(f)


def includes(entry):
    return [a[2:] for a in entry["arguments"] if a.startswith("-I")]


class TreeTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def test_include_next_to_the_includer_needs_no_flag(self):
        write(self.root, "src/a.c", '#include "a.h"\n')
        write(self.root, "src/a.h")
        code, entries, report = run(["tree", self.root, "--preset", "clang"])
        self.assertEqual(code, 0)
        self.assertEqual(includes(entries[0]), [])
        self.assertEqual(report["external"], {})

    def test_include_with_a_path_adds_the_prefix_directory(self):
        write(self.root, "src/main.cpp", '#include "core/log.h"\n#include <util/str.hpp>\n')
        write(self.root, "lib/include/core/log.h", '#include "util/str.hpp"\n')
        write(self.root, "third_party/include/util/str.hpp")
        _, entries, _ = run(["tree", self.root, "--preset", "clang"])
        dirs = includes(entries[0])
        self.assertIn(synth_cdb.norm(os.path.join(self.root, "lib/include")), dirs)
        self.assertIn(synth_cdb.norm(os.path.join(self.root, "third_party/include")), dirs)

    def test_headers_reached_through_other_headers_are_followed(self):
        write(self.root, "app/main.c", '#include "a.h"\n')
        write(self.root, "app/a.h", '#include "deep/b.h"\n')
        write(self.root, "vendor/deep/b.h")
        _, entries, _ = run(["tree", self.root, "--preset", "clang"])
        self.assertEqual(includes(entries[0]), [synth_cdb.norm(os.path.join(self.root, "vendor"))])

    def test_ambiguous_include_takes_the_closest_candidate_per_file(self):
        write(self.root, "boardA/main.c", '#include "config.h"\n')
        write(self.root, "boardA/inc/config.h")
        write(self.root, "boardB/main.c", '#include "config.h"\n')
        write(self.root, "boardB/inc/config.h")
        _, entries, report = run(["tree", self.root, "--preset", "clang"])
        by_file = {os.path.relpath(e["file"], self.root).replace("\\", "/"): includes(e) for e in entries}
        self.assertEqual(by_file["boardA/main.c"][0], synth_cdb.norm(os.path.join(self.root, "boardA/inc")))
        self.assertEqual(by_file["boardB/main.c"][0], synth_cdb.norm(os.path.join(self.root, "boardB/inc")))
        self.assertIn("config.h", report["ambiguous"])

    def test_system_headers_are_reported_as_external(self):
        write(self.root, "a.cpp", "#include <vector>\n#include <windows.h>\n")
        _, _, report = run(["tree", self.root, "--preset", "clang"])
        self.assertEqual(sorted(report["external"]), ["vector", "windows.h"])

    def test_case_insensitive_matching(self):
        write(self.root, "src/a.c", '#include "Drivers/GPIO.H"\n')
        write(self.root, "hal/drivers/gpio.h")
        _, entries, _ = run(["tree", self.root, "--preset", "clang", "--ignore-case"])
        self.assertEqual(includes(entries[0]), [synth_cdb.norm(os.path.join(self.root, "hal"))])
        _, entries, _ = run(["tree", self.root, "--preset", "clang", "--no-ignore-case"])
        self.assertEqual(includes(entries[0]), [])

    def test_excludes_and_language_flags(self):
        write(self.root, "src/a.c")
        write(self.root, "src/b.cpp")
        write(self.root, "build/gen.c")
        write(self.root, "tests/t.c")
        _, entries, _ = run(["tree", self.root, "--preset", "keil-armcc", "--exclude", "tests", "-D", "BOARD=2"])
        files = sorted(os.path.relpath(e["file"], self.root).replace("\\", "/") for e in entries)
        self.assertEqual(files, ["src/a.c", "src/b.cpp"])
        c = next(e for e in entries if e["file"].endswith("a.c"))
        cxx = next(e for e in entries if e["file"].endswith("b.cpp"))
        self.assertEqual(c["arguments"][:2], ["clang", "-std=c17"])
        self.assertEqual(cxx["arguments"][:2], ["clang++", "-std=c++20"])
        self.assertIn("-D__CC_ARM=1", c["arguments"])
        self.assertIn("-DBOARD=2", c["arguments"])
        self.assertEqual(c["arguments"][-2:], ["-c", c["file"]])


class ProjectTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def test_vcxproj_with_property_sheet_and_per_file_settings(self):
        write(self.root, "common.props", """\
            <?xml version="1.0" encoding="utf-8"?>
            <Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
              <ItemDefinitionGroup>
                <ClCompile><AdditionalIncludeDirectories>$(SolutionDir)shared;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories></ClCompile>
              </ItemDefinitionGroup>
            </Project>""")
        write(self.root, "app/app.vcxproj", """\
            <?xml version="1.0" encoding="utf-8"?>
            <Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
              <ImportGroup Label="PropertySheets"><Import Project="..\\common.props" /></ImportGroup>
              <ItemDefinitionGroup Condition="'$(Configuration)|$(Platform)'=='Release|x64'">
                <ClCompile>
                  <AdditionalIncludeDirectories>include;$(ProjectDir)gen;$(VC_IncludePath)</AdditionalIncludeDirectories>
                  <PreprocessorDefinitions>NDEBUG;APP_X64;%(PreprocessorDefinitions)</PreprocessorDefinitions>
                  <LanguageStandard>stdcpp20</LanguageStandard>
                </ClCompile>
              </ItemDefinitionGroup>
              <ItemDefinitionGroup Condition="'$(Configuration)|$(Platform)'=='Debug|Win32'">
                <ClCompile><PreprocessorDefinitions>_DEBUG</PreprocessorDefinitions></ClCompile>
              </ItemDefinitionGroup>
              <ItemGroup>
                <ClCompile Include="src\\main.cpp" />
                <ClCompile Include="src\\fast.c"><PreprocessorDefinitions>FAST=1</PreprocessorDefinitions></ClCompile>
                <ClCompile Include="src\\old.cpp"><ExcludedFromBuild Condition="'$(Configuration)|$(Platform)'=='Release|x64'">true</ExcludedFromBuild></ClCompile>
                <ClInclude Include="include\\app.h" />
              </ItemGroup>
            </Project>""")
        write(self.root, "all.sln", """\
            Microsoft Visual Studio Solution File, Format Version 12.00
            Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "app", "app\\app.vcxproj", "{1}"
            EndProject
            """)
        code, entries, report = run(["vcxproj", os.path.join(self.root, "all.sln")])
        self.assertEqual(code, 0)
        self.assertEqual(len(entries), 2)
        main = next(e for e in entries if e["file"].endswith("main.cpp"))
        fast = next(e for e in entries if e["file"].endswith("fast.c"))
        app = synth_cdb.norm(os.path.join(self.root, "app"))
        self.assertIn("--target=x86_64-pc-windows-msvc", main["arguments"])
        self.assertIn("-std=c++20", main["arguments"])
        self.assertEqual(includes(main), [synth_cdb.norm(os.path.join(self.root, "shared")), app + "/include", app + "/gen"])
        self.assertIn("-DAPP_X64", main["arguments"])
        self.assertNotIn("-D_DEBUG", main["arguments"])
        self.assertIn("-DFAST=1", fast["arguments"])
        self.assertNotIn("-DFAST=1", main["arguments"])
        self.assertIn("VC_IncludePath", report["unexpanded_macros"])

    def test_slnx_solution(self):
        write(self.root, "lib/lib.vcxproj", """\
            <?xml version="1.0" encoding="utf-8"?>
            <Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
              <ItemGroup><ClCompile Include="a.cpp" /></ItemGroup>
            </Project>""")
        write(self.root, "all.slnx", """\
            <Solution>
              <Folder Name="/libs/"><Project Path="lib/lib.vcxproj" /></Folder>
              <Project Path="tools/tool.csproj" />
            </Solution>""")
        _, entries, report = run(["vcxproj", os.path.join(self.root, "all.slnx")])
        self.assertEqual([os.path.basename(e["file"]) for e in entries], ["a.cpp"])
        self.assertEqual(len(report["projects"]), 1)

    def test_keil_project(self):
        write(self.root, "fw/fw.uvprojx", """\
            <?xml version="1.0" encoding="UTF-8" standalone="no" ?>
            <Project>
              <Targets><Target>
                <TargetName>Board</TargetName>
                <uAC6>0</uAC6>
                <TargetOption>
                  <TargetCommonOption><Cpu>IRAM(0x20000000,0x20000) IROM(0x08000000,0x100000) CPUTYPE("Cortex-M4") FPU2</Cpu></TargetCommonOption>
                  <TargetArmAds><Cads><VariousControls>
                    <MiscControls>--c99</MiscControls>
                    <Define>USE_HAL_DRIVER,STM32F407xx</Define>
                    <IncludePath>..\\Inc;..\\Drivers\\CMSIS\\Include</IncludePath>
                  </VariousControls></Cads></TargetArmAds>
                </TargetOption>
                <Groups><Group><GroupName>App</GroupName><Files>
                  <File><FileName>main.c</FileName><FileType>1</FileType><FilePath>..\\Src\\main.c</FilePath></File>
                  <File><FileName>startup.s</FileName><FileType>2</FileType><FilePath>startup.s</FilePath></File>
                </Files></Group></Groups>
              </Target></Targets>
            </Project>""")
        _, entries, report = run(["keil", os.path.join(self.root, "fw/fw.uvprojx")])
        self.assertEqual(len(entries), 1)
        e = entries[0]
        self.assertTrue(e["file"].endswith("/Src/main.c"))
        self.assertIn("-mcpu=cortex-m4", e["arguments"])
        self.assertIn("-DSTM32F407xx", e["arguments"])
        self.assertIn(synth_cdb.norm(os.path.join(self.root, "Inc")), includes(e))
        self.assertEqual(report["preset"], "keil-armcc")

    def test_iar_project(self):
        write(self.root, "ewarm/proj.ewp", """\
            <?xml version="1.0" encoding="UTF-8"?>
            <project>
              <configuration><name>Debug</name>
                <settings><name>ICCARM</name><data>
                  <option><name>CCDefines</name><state>USE_HAL_DRIVER</state><state>DEBUG=1</state></option>
                  <option><name>CCIncludePath2</name><state>$PROJ_DIR$\\..\\Inc</state><state>$TOOLKIT_DIR$\\inc</state></option>
                </data></settings>
              </configuration>
              <group><name>App</name>
                <file><name>$PROJ_DIR$\\..\\Src\\main.c</name></file>
                <file><name>$PROJ_DIR$\\startup.s</name></file>
              </group>
            </project>""")
        _, entries, _ = run(["iar", os.path.join(self.root, "ewarm/proj.ewp")])
        self.assertEqual(len(entries), 1)
        e = entries[0]
        self.assertIn("-DDEBUG=1", e["arguments"])
        self.assertIn("-D__ICCARM__=1", e["arguments"])
        self.assertEqual(includes(e), [synth_cdb.norm(os.path.join(self.root, "Inc"))])

    def test_build_log_with_directories_and_prefixes(self):
        text = textwrap.dedent(f"""\
            make: Entering directory '{self.root}/lib'
            ccache arm-none-eabi-gcc -DX=1 -Iinc -c util.c -o util.o
            make: Leaving directory '{self.root}/lib'
            g++ -std=c++17 -I"include dir" -c src/main.cpp -o main.o
            gcc -o app main.o util.o
            echo done
            """)
        path = write(self.root, "build.log", text)
        _, entries, _ = run(["log", path, "--dir", self.root])
        self.assertEqual(len(entries), 2)
        util, main = entries
        self.assertEqual(util["directory"], synth_cdb.norm(os.path.join(self.root, "lib")))
        self.assertEqual(util["arguments"][0], "arm-none-eabi-gcc")
        self.assertIn("-Iinclude dir", main["arguments"])
        self.assertTrue(main["file"].endswith("/src/main.cpp"))


class RefineTests(unittest.TestCase):
    def test_missing_headers_from_the_database_become_include_dirs(self):
        with tempfile.TemporaryDirectory() as root:
            source = write(root, "src/a.c", '#include "cfg.h"\n')
            write(root, "generated/cfg.h")
            cdb = os.path.join(root, "cdb.json")
            with open(cdb, "w") as f:
                json.dump([synth_cdb.entry(os.path.dirname(source), source, [], "c")], f)
            db = os.path.join(root, "x.srctrldb")
            con = sqlite3.connect(db)
            con.executescript("""
                CREATE TABLE error(id INTEGER, message TEXT);
                CREATE TABLE occurrence(element_id INTEGER, source_location_id INTEGER);
                CREATE TABLE source_location(id INTEGER, file_node_id INTEGER);
                CREATE TABLE file(id INTEGER, path TEXT);
            """)
            con.execute("INSERT INTO error VALUES (1, ?)", ("''cfg.h'' file not found",))
            con.execute("INSERT INTO error VALUES (2, ?)", ("''nowhere.h'' file not found",))
            con.execute("INSERT INTO occurrence VALUES (1, 10), (2, 10)")
            con.execute("INSERT INTO source_location VALUES (10, 100)")
            con.execute("INSERT INTO file VALUES (100, ?)", (source,))
            con.commit()
            con.close()
            _, entries, report = run(["refine", cdb, "--db", db, "--root", root])
            self.assertEqual(includes(entries[0]), [synth_cdb.norm(os.path.join(root, "generated"))])
            self.assertEqual(report["not_in_tree"], ["nowhere.h"])


if __name__ == "__main__":
    unittest.main()
