#!/usr/bin/env python3
"""Assertions over Sourcetrail databases produced by the native Odin indexer."""

import argparse
import sqlite3
import sys


def display_name(serialized: str) -> str:
    """Turn a serialized name hierarchy into `package.Symbol.field` form."""
    names = []
    for part in serialized.split("\t"):
        if not part or part in ("s", "p", ".", "/"):
            continue
        if len(part) > 1 and part[0] in ("m", "n", "f"):
            part = part[1:]
        names.append(part)
    return ".".join(names)


def read_database(path: str):
    connection = sqlite3.connect(path)
    nodes = {
        display_name(row[0])
        for row in connection.execute("select serialized_name from node")
    }
    edges = {
        (display_name(source), edge_type, display_name(target))
        for source, edge_type, target in connection.execute(
            """
            select source.serialized_name, edge.type, target.serialized_name
            from edge
            join node source on source.id = edge.source_node_id
            join node target on target.id = edge.target_node_id
            """
        )
    }
    connection.close()
    return nodes, edges


def split_names(value: str):
    return [item.strip() for item in value.split(",") if item.strip()]


def parse_edge(value: str):
    source, edge_type, target = value.split("|")
    return source, int(edge_type), target


def report_missing(label, expected, actual):
    missing = sorted(expected - actual)
    if missing:
        print(f"{label} missing: {missing}")
    return bool(missing)


def command_compare(args) -> int:
    nodes_a, edges_a = read_database(args.a)
    nodes_b, edges_b = read_database(args.b)

    print(f"A: {len(nodes_a)} nodes, {len(edges_a)} edges")
    print(f"B: {len(nodes_b)} nodes, {len(edges_b)} edges")

    failed = report_missing("nodes only in A", nodes_a, nodes_b)
    failed |= report_missing("nodes only in B", nodes_b, nodes_a)
    failed |= report_missing("edges only in A", edges_a, edges_b)
    failed |= report_missing("edges only in B", edges_b, edges_a)
    return 1 if failed else 0


def read_locations(path: str):
    """Token (type 0) and scope (type 1) locations of symbol nodes.

    Returns (name, kind, file path, start_line, start_col, end_line, end_col).
    Sourcetrail stores 1-based positions with an inclusive end column.
    """
    connection = sqlite3.connect(path)
    rows = connection.execute(
        """
        select node.serialized_name, location.type, file.path,
               location.start_line, location.start_column,
               location.end_line, location.end_column
        from source_location location
        join occurrence on occurrence.source_location_id = location.id
        join node on node.id = occurrence.element_id
        join file on file.id = location.file_node_id
        where location.type in (0, 1)
        """
    ).fetchall()
    connection.close()
    return [(display_name(row[0]),) + tuple(row[1:]) for row in rows]


def parse_range(value: str):
    """`name|kind|sl:sc-el:ec`, kind being `token` or `scope`."""
    name, kind, span = value.split("|")
    start, end = span.split("-")
    start_line, start_col = (int(part) for part in start.split(":"))
    end_line, end_col = (int(part) for part in end.split(":"))
    kinds = {"token": 0, "scope": 1}
    return name, kinds[kind], (start_line, start_col, end_line, end_col)


def source_text(sources, path, start_line, start_col, end_line, end_col):
    """The text covered by an inclusive 1-based range.

    The Odin indexer counts columns in bytes, so the file is sliced as bytes.
    """
    if path not in sources:
        with open(path, "rb") as handle:
            sources[path] = handle.read().split(b"\n")
    lines = sources[path]
    if start_line == end_line:
        text = lines[start_line - 1][start_col - 1:end_col]
    else:
        parts = [lines[start_line - 1][start_col - 1:]]
        parts += lines[start_line:end_line - 1]
        parts.append(lines[end_line - 1][:end_col])
        text = b"\n".join(parts)
    return text.decode("utf-8", errors="replace")


def check_ranges(args, locations) -> bool:
    failed = False
    for value in args.range or []:
        name, kind, expected = parse_range(value)
        actual = sorted(
            tuple(row[3:]) for row in locations if row[0] == name and row[1] == kind
        )
        if expected not in actual:
            print(f"range {value}: found {actual}")
            failed = True

    sources = {}
    if args.tokens_match_names:
        for name, kind, path, *span in locations:
            if kind != 0 or name == "unsolved symbol":
                continue
            text = source_text(sources, path, *span)
            if text != name.split(".")[-1]:
                print(f"token of {name} at {span} covers {text!r}")
                failed = True

    if args.scopes_close_braces:
        for name, kind, path, *span in locations:
            if kind != 1:
                continue
            text = source_text(sources, path, *span)
            if not text.startswith(name.split(".")[-1]) or not text.endswith("}"):
                print(f"scope of {name} at {span} covers {text[:20]!r}...{text[-8:]!r}")
                failed = True
    return failed


def command_check(args) -> int:
    nodes, edges = read_database(args.db)
    failed = False

    required = set(split_names(args.require)) if args.require else set()
    forbidden = set(split_names(args.forbid)) if args.forbid else set()
    required_edges = {parse_edge(value) for value in args.require_edge or []}
    forbidden_edges = {parse_edge(value) for value in args.forbid_edge or []}

    failed |= report_missing("required nodes", required, nodes)
    present_forbidden = sorted(forbidden & nodes)
    if present_forbidden:
        print(f"forbidden nodes present: {present_forbidden}")
        failed = True
    failed |= report_missing("required edges", required_edges, edges)
    present_forbidden_edges = sorted(forbidden_edges & edges)
    if present_forbidden_edges:
        print(f"forbidden edges present: {present_forbidden_edges}")
        failed = True

    if args.unsolved is not None:
        unsolved = sum(1 for node in nodes if node == "unsolved symbol")
        if unsolved != args.unsolved:
            print(f"unsolved symbol nodes: {unsolved} (expected {args.unsolved})")
            failed = True

    if args.min_edges is not None and len(edges) < args.min_edges:
        print(f"edges: {len(edges)} (expected at least {args.min_edges})")
        failed = True

    if args.range or args.tokens_match_names or args.scopes_close_braces:
        failed |= check_ranges(args, read_locations(args.db))

    if not failed:
        print(f"ok: {len(nodes)} nodes, {len(edges)} edges")
    return 1 if failed else 0


def main() -> int:
    # Symbol names and source text may hold non-ASCII characters (Odin's
    # core uses Greek identifiers); do not crash on a cp1252 console.
    sys.stdout.reconfigure(errors="backslashreplace")
    parser = argparse.ArgumentParser()
    subparsers = parser.add_subparsers(dest="command", required=True)

    compare = subparsers.add_parser("compare")
    compare.add_argument("a")
    compare.add_argument("b")
    compare.set_defaults(func=command_compare)

    check = subparsers.add_parser("check")
    check.add_argument("db")
    check.add_argument("--require", default="")
    check.add_argument("--forbid", default="")
    check.add_argument("--require-edge", action="append")
    check.add_argument("--forbid-edge", action="append")
    check.add_argument("--unsolved", type=int, default=None)
    check.add_argument("--min-edges", type=int, default=None)
    check.add_argument(
        "--range",
        action="append",
        help="exact location: name|token|scope|sl:sc-el:ec (inclusive end)",
    )
    check.add_argument(
        "--tokens-match-names",
        action="store_true",
        help="every token location covers exactly the symbol's own name",
    )
    check.add_argument(
        "--scopes-close-braces",
        action="store_true",
        help="every scope location runs from the name to the closing brace",
    )
    check.set_defaults(func=command_check)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
