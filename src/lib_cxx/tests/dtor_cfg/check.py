#!/usr/bin/env python3
"""Checks the database of the destructor CFG regression project (see README.md)."""

import sqlite3
import sys

FIXTURES = {
    "holder_missing_member.cpp",
    "derived_missing_base.cpp",
    "virtual_base_missing_member.cpp",
    "array_missing_member.cpp",
    "template_instantiated_missing.cpp",
    "control_valid.cpp",
}

# Implicit member destructor calls that the CFG of valid destructors records.
REQUIRED_CALLS = {
    ("Holder::~Holder", "Item::~Item"),
    ("Box<Item>::~Box", "Item::~Item"),
}


def display_name(serialized: str) -> str:
    """`::\tmHolder\ts\tp\tn~Holder\ts\tp()` -> `Holder::~Holder`."""
    names = []
    for level in serialized.split("\tn"):
        parts = level.split("\t")
        name = parts[1][1:] if parts[0] == "::" and len(parts) > 1 else parts[0]
        names.append(name)
    return "::".join(names)


def main() -> int:
    connection = sqlite3.connect(sys.argv[1])
    files = {
        path.replace("\\", "/").rsplit("/", 1)[-1]
        for (path,) in connection.execute("select path from file")
    }
    names = dict(connection.execute("select id, serialized_name from node"))
    calls = {
        (display_name(names[source]), display_name(names[target]))
        for source, target in connection.execute(
            "select source_node_id, target_node_id from edge where type = 8"
        )
    }
    # The error table holds each message once; its locations tell the files.
    errors = [
        (message, fatal, path.replace("\\", "/").rsplit("/", 1)[-1])
        for message, fatal, path in connection.execute(
            """
            select error.message, error.fatal, file.path
            from error
            join occurrence on occurrence.element_id = error.id
            join source_location on source_location.id = occurrence.source_location_id
            join file on file.id = source_location.file_node_id
            """
        )
    ]
    print(f"files: {len(files & FIXTURES)}/{len(FIXTURES)}")
    print(f"errors: {len(errors)} ({sum(1 for _, f, _ in errors if f)} fatal)")
    for message, fatal, file in sorted(errors, key=lambda e: e[2]):
        print(f"  {file}: {'fatal ' if fatal else ''}{message}")
    print("calls:")
    for call in sorted(calls):
        print(f"  {call[0]} -> {call[1]}")

    failed = False
    missing_files = FIXTURES - files
    if missing_files:
        print(f"FAIL files not indexed: {sorted(missing_files)}")
        failed = True
    crashed = [m for m, _, _ in errors if "crash" in m.lower() or "exit code" in m.lower()]
    if crashed:
        print(f"FAIL the indexer crashed: {crashed}")
        failed = True
    missing_calls = REQUIRED_CALLS - calls
    if missing_calls:
        print(f"FAIL missing destructor calls: {sorted(missing_calls)}")
        failed = True
    # The other fixtures are invalid on purpose: each must report its error.
    files_with_errors = {file for _, _, file in errors}
    if files_with_errors != FIXTURES - {"control_valid.cpp"}:
        print(f"FAIL compile errors in {sorted(files_with_errors)}")
        failed = True
    print("FAIL" if failed else "PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
