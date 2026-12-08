"""Check that a database written by the writer (src/writer) has the same schema as
one written by the Sourcetrail core: the same tables, the same columns (name, type,
NOT NULL, primary key) and the same storage_version.

    python scripts/check_writer_schema.py <core.srctrldb> <writer.srctrldb>

The schema lives in two places, the core (SqliteIndexStorage) and the vendored
SourcetrailDB writer; this check keeps them from drifting apart (doc 49, 3f).
"""
import sqlite3
import sys


def schema(path):
    db = sqlite3.connect(path)
    tables = [row[0] for row in db.execute(
        "select name from sqlite_master where type = 'table' and name not like 'sqlite_%' order by name")]
    columns = {
        table: [(row[1], row[2].upper(), row[3], row[5]) for row in db.execute(f'pragma table_info("{table}")')]
        for table in tables
    }
    version = db.execute("select value from meta where key = 'storage_version'").fetchone()
    db.close()
    return columns, version[0] if version else None


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    core, core_version = schema(sys.argv[1])
    writer, writer_version = schema(sys.argv[2])

    problems = []
    for table in sorted(set(core) - set(writer)):
        problems.append(f"table {table} only in the core")
    for table in sorted(set(writer) - set(core)):
        problems.append(f"table {table} only in the writer")
    for table in sorted(set(core) & set(writer)):
        if core[table] != writer[table]:
            problems.append(f"table {table} differs:\n  core   {core[table]}\n  writer {writer[table]}")
    if core_version != writer_version:
        problems.append(f"storage_version differs: core {core_version}, writer {writer_version}")

    for problem in problems:
        print(problem)
    if problems:
        sys.exit(1)
    print(f"{len(core)} tables, storage_version {core_version}: the writer matches the core")


if __name__ == "__main__":
    main()
