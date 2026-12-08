//! End-to-end tests: build a SCIP index in memory, convert it, and read the
//! Sourcetrail database back with SQLite.

use protobuf::{Enum, EnumOrUnknown, MessageField};
use rusqlite::Connection;
use scip::types::symbol_information::Kind;
use scip::types::{
    Document, Index, Metadata, Occurrence, Relationship, SymbolInformation, SymbolRole, ToolInfo,
};
use scip2sourcetrail::{convert, Options};
use std::path::PathBuf;

const DEF: i32 = 1; // SymbolRole::Definition
const IMPORT: i32 = 2; // SymbolRole::Import

fn occ(range: &[i32], symbol: &str, roles: i32, enclosing: &[i32]) -> Occurrence {
    Occurrence {
        range: range.to_vec(),
        symbol: symbol.to_string(),
        symbol_roles: roles,
        enclosing_range: enclosing.to_vec(),
        ..Default::default()
    }
}

fn info(symbol: &str, kind: Kind, implements: &[&str]) -> SymbolInformation {
    SymbolInformation {
        symbol: symbol.to_string(),
        kind: EnumOrUnknown::new(kind),
        relationships: implements
            .iter()
            .map(|s| Relationship {
                symbol: s.to_string(),
                is_implementation: true,
                ..Default::default()
            })
            .collect(),
        ..Default::default()
    }
}

fn doc(
    path: &str,
    language: &str,
    occurrences: Vec<Occurrence>,
    symbols: Vec<SymbolInformation>,
) -> Document {
    Document {
        relative_path: path.to_string(),
        language: language.to_string(),
        occurrences,
        symbols,
        ..Default::default()
    }
}

fn index(tool: &str, root: &str, documents: Vec<Document>) -> Index {
    Index {
        metadata: MessageField::some(Metadata {
            tool_info: MessageField::some(ToolInfo {
                name: tool.to_string(),
                ..Default::default()
            }),
            project_root: root.to_string(),
            ..Default::default()
        }),
        documents,
        ..Default::default()
    }
}

const R: &str = "rust-analyzer cargo demo 0.1.0 ";
const CORE: &str = "rust-analyzer cargo core https://github.com/rust-lang/rust/library/core ";
const STD: &str = "rust-analyzer cargo std https://github.com/rust-lang/rust/library/std ";

/// A small Rust crate, with symbols, roles and ranges shaped like the output
/// of rust-analyzer 1.97 (`rust-analyzer scip`):
/// - a `crate/` root and modules whose definitions enclose their whole file;
/// - `impl#[T]` and `impl#[T][Trait]` members, and the `impl#[T]` alias
///   for `Self`;
/// - one occurrence per character of an operator;
/// - no relationships;
/// - backslashes in relative paths.
///
/// ```text
/// src/shapes.rs
///  1 pub trait Area { fn area(&self) -> f64; }
///  2 pub struct Square { pub side: f64 }
///  3 impl Square { pub fn new(side: f64) -> Self { Square { side } } }
///  4 impl Area for Square {
///  5     fn area(&self) -> f64 { let s = self.side; s * s }
///  6 }
/// src/main.rs
///  1 mod shapes;
///  2 use crate::shapes::{Area, Square};
///  3 fn main() {
///  4     let q = Square::new(2.0);
///  5     println!("{}", total(&q));
///  6 }
///  7 fn total(q: &Square) -> f64 { q.area() + std::f64::consts::PI }
/// ```
fn rust_index() -> Index {
    let krate = format!("{R}crate/");
    let shapes_mod = format!("{R}shapes/");
    let area_trait = format!("{R}shapes/Area#");
    let area_trait_m = format!("{R}shapes/Area#area().");
    let square = format!("{R}shapes/Square#");
    let side = format!("{R}shapes/Square#side.");
    let new = format!("{R}shapes/impl#[Square]new().");
    let self_alias = format!("{R}shapes/impl#[Square]");
    let area_impl = format!("{R}shapes/impl#[Square][Area]area().");
    let main = format!("{R}main().");
    let total = format!("{R}total().");
    let add = format!("{CORE}ops/arith/impl#[f64][`Add<Self>`]add().");
    let mul = format!("{CORE}ops/arith/impl#[f64][`Mul<Self>`]mul().");
    let pi = format!("{CORE}f64/consts/PI.");
    let println = format!("{STD}macros/println!");

    let shapes = doc(
        r"src\shapes.rs",
        "rust",
        vec![
            occ(&[0, 0, 6, 0], &shapes_mod, DEF, &[0, 0, 6, 0]),
            occ(&[0, 10, 14], &area_trait, DEF, &[0, 0, 0, 41]),
            occ(&[0, 20, 24], &area_trait_m, DEF, &[0, 17, 39]),
            occ(&[0, 26, 30], "local 0", DEF, &[0, 25, 30]),
            occ(&[1, 11, 17], &square, DEF, &[1, 0, 1, 34]),
            occ(&[1, 24, 28], &side, DEF, &[1, 20, 32]),
            occ(&[2, 5, 11], &square, 0, &[1, 0, 1, 34]),
            occ(&[2, 21, 24], &new, DEF, &[2, 14, 63]),
            occ(&[2, 25, 29], "local 1", DEF, &[2, 25, 29]),
            occ(&[2, 40, 44], &self_alias, 0, &[2, 0, 65]),
            occ(&[2, 47, 53], &square, 0, &[1, 0, 1, 34]),
            occ(&[2, 56, 60], "local 1", 0, &[2, 25, 29]),
            occ(&[2, 56, 60], &side, 0, &[1, 20, 32]),
            occ(&[3, 5, 9], &area_trait, 0, &[0, 0, 0, 41]),
            occ(&[3, 14, 20], &square, 0, &[1, 0, 1, 34]),
            occ(&[4, 7, 11], &area_impl, DEF, &[4, 4, 4, 55]),
            occ(&[4, 13, 17], "local 2", DEF, &[4, 12, 17]),
            occ(&[4, 32, 33], "local 3", DEF, &[4, 32, 33]),
            occ(&[4, 41, 45], &side, 0, &[1, 20, 32]),
            occ(&[4, 47, 48], "local 3", 0, &[4, 32, 33]),
            occ(&[4, 48, 49], &mul, 0, &[]),
            occ(&[4, 49, 50], &mul, 0, &[]),
            occ(&[4, 50, 51], &mul, 0, &[]),
            occ(&[4, 51, 52], "local 3", 0, &[4, 32, 33]),
        ],
        vec![
            info(&shapes_mod, Kind::Module, &[]),
            info(&area_trait, Kind::Trait, &[]),
            info(&area_trait_m, Kind::TraitMethod, &[]),
            info(&square, Kind::Struct, &[]),
            info(&side, Kind::Field, &[]),
            info(&new, Kind::StaticMethod, &[]),
            info(&self_alias, Kind::TypeAlias, &[]),
            info(&area_impl, Kind::Method, &[]),
        ],
    );
    let main_rs = doc(
        r"src\main.rs",
        "rust",
        vec![
            occ(&[0, 0, 7, 0], &krate, DEF, &[0, 0, 7, 0]),
            occ(&[0, 4, 10], &shapes_mod, 0, &[]),
            occ(&[1, 4, 9], &krate, 0, &[0, 0, 7, 0]),
            occ(&[1, 11, 17], &shapes_mod, 0, &[]),
            occ(&[1, 20, 24], &area_trait, 0, &[]),
            occ(&[1, 26, 32], &square, 0, &[]),
            occ(&[2, 3, 7], &main, DEF, &[2, 0, 5, 1]),
            occ(&[3, 8, 9], "local 0", DEF, &[3, 8, 9]),
            occ(&[3, 12, 18], &square, 0, &[]),
            occ(&[3, 20, 23], &new, 0, &[]),
            occ(&[4, 4, 11], &println, 0, &[]),
            occ(&[4, 19, 24], &total, 0, &[6, 0, 64]),
            occ(&[4, 26, 27], "local 0", 0, &[3, 8, 9]),
            occ(&[6, 3, 8], &total, DEF, &[6, 0, 64]),
            occ(&[6, 9, 10], "local 1", DEF, &[6, 9, 10]),
            occ(&[6, 13, 19], &square, 0, &[]),
            occ(&[6, 30, 31], "local 1", 0, &[6, 9, 10]),
            occ(&[6, 32, 36], &area_impl, 0, &[]),
            occ(&[6, 38, 39], &add, 0, &[]),
            occ(&[6, 39, 40], &add, 0, &[]),
            occ(&[6, 40, 41], &add, 0, &[]),
            occ(&[6, 59, 61], &pi, 0, &[]),
        ],
        vec![
            info(&krate, Kind::Module, &[]),
            info(&main, Kind::Function, &[]),
            info(&total, Kind::Function, &[]),
        ],
    );
    index("rust-analyzer", "file:///proj/demo", vec![shapes, main_rs])
}

struct Db {
    conn: Connection,
}

impl Db {
    fn open(path: &PathBuf) -> Db {
        Db {
            conn: Connection::open(path).unwrap(),
        }
    }

    fn rows(&self, sql: &str) -> Vec<String> {
        let mut stmt = self.conn.prepare(sql).unwrap();
        let n = stmt.column_count();
        stmt.query_map([], |row| {
            Ok((0..n)
                .map(|i| match row.get_ref(i).unwrap() {
                    rusqlite::types::ValueRef::Null => "NULL".to_string(),
                    rusqlite::types::ValueRef::Integer(v) => v.to_string(),
                    rusqlite::types::ValueRef::Text(t) => String::from_utf8_lossy(t).into_owned(),
                    other => format!("{other:?}"),
                })
                .collect::<Vec<_>>()
                .join(" | "))
        })
        .unwrap()
        .map(|r| r.unwrap())
        .collect()
    }

    fn count(&self, sql: &str) -> i64 {
        self.conn.query_row(sql, [], |r| r.get(0)).unwrap()
    }
}

/// The qualified name of a node with the postfix of its last level, e.g.
/// `demo::shapes::Square::area() (Area)`. Prefixes are always empty here.
const NAME: &str = "replace(replace(replace(replace(substr(serialized_name, \
    instr(serialized_name, char(9)||'m') + 2), char(9)||'s'||char(9)||'p'||char(9)||'n', char(9)||'n'), \
    char(9)||'s'||char(9)||'p', ''), char(9)||'s', ''), char(9)||'n', \
    substr(serialized_name, 1, instr(serialized_name, char(9)||'m') - 1))";

fn edges(db: &Db, kind: i32) -> Vec<String> {
    db.rows(&format!(
        "SELECT a.n || ' | ' || b.n FROM edge e \
         JOIN (SELECT id, {NAME} AS n FROM node) a ON a.id = e.source_node_id \
         JOIN (SELECT id, {NAME} AS n FROM node) b ON b.id = e.target_node_id \
         WHERE e.type = {kind} ORDER BY 1"
    ))
}

fn scratch(name: &str) -> PathBuf {
    let dir = std::env::temp_dir().join("scip2sourcetrail-tests");
    std::fs::create_dir_all(&dir).unwrap();
    let p = dir.join(name);
    let _ = std::fs::remove_file(&p);
    p
}

fn opts(db: &std::path::Path) -> Options {
    Options {
        database: db.to_path_buf(),
        ..Default::default()
    }
}

#[test]
fn rust_crate_whole_index() {
    let db_path = scratch("rust.srctrldb");
    let stats = convert(&rust_index(), &opts(&db_path)).unwrap();
    assert_eq!(stats.documents, 2);
    assert_eq!(stats.missing_sources, 0);
    let db = Db::open(&db_path);

    // Names use the Rust delimiter and start at the crate; `crate/` is the
    // crate itself, and impl members hang from their type.
    let names = db.rows(&format!(
        "SELECT {NAME} FROM node WHERE type <> 262144 ORDER BY 1"
    ));
    for n in [
        "demo",
        "demo::shapes::Square::side",
        "demo::shapes::Square::new()",
        "demo::shapes::Square::area() (Area)",
        "demo::shapes::Area::area()",
        "demo::total()",
        "core::f64::consts::PI",
    ] {
        assert!(names.contains(&n.to_string()), "{n} missing from {names:?}");
    }
    assert!(
        !names
            .iter()
            .any(|n| n.contains("impl") || n.contains("crate")),
        "{names:?}"
    );

    // Calls: main -> new and total; total -> Square::area and one `+`.
    assert_eq!(
        edges(&db, 8),
        [
            "demo::main() | demo::shapes::Square::new()",
            "demo::main() | demo::total()",
            "demo::shapes::Square::area() (Area) | core::ops::arith::f64::mul() (Mul)",
            "demo::total() | core::ops::arith::f64::add() (Add)",
            "demo::total() | demo::shapes::Square::area() (Area)",
        ]
    );
    // The three characters of ` + ` are one call site, columns 39 to 41.
    assert_eq!(
        db.rows(
            "SELECT l.start_column, l.end_column FROM edge e \
             JOIN node t ON t.id = e.target_node_id JOIN occurrence o ON o.element_id = e.id \
             JOIN source_location l ON l.id = o.source_location_id \
             WHERE t.serialized_name LIKE '%add%'"
        ),
        ["39 | 41"]
    );
    assert_eq!(edges(&db, 2048), ["demo::main() | std::macros::println"]);

    // Field uses; `Self` (the impl#[Square] alias) is a type use of Square.
    let usages = edges(&db, 4);
    for u in [
        "demo::shapes::Square::new() | demo::shapes::Square::side",
        "demo::shapes::Square::area() (Area) | demo::shapes::Square::side",
    ] {
        assert!(
            usages.contains(&u.to_string()),
            "{u} missing from {usages:?}"
        );
    }
    let type_uses = edges(&db, 2);
    for u in [
        "demo::shapes::Square::new() | demo::shapes::Square",
        "demo | demo::shapes::Square",
        "demo::shapes | demo::shapes::Square",
    ] {
        assert!(
            type_uses.contains(&u.to_string()),
            "{u} missing from {type_uses:?}"
        );
    }

    // No relationships in the index: inheritance and override follow from
    // impl#[Square][Area]area().
    assert_eq!(
        edges(&db, 16),
        ["demo::shapes::Square | demo::shapes::Area"]
    );
    assert_eq!(
        edges(&db, 32),
        ["demo::shapes::Square::area() (Area) | demo::shapes::Area::area()"]
    );

    // std and core are only referenced: no definition kind, so non-indexed.
    assert_eq!(
        db.count(&format!(
            "SELECT count(*) FROM node n JOIN symbol s ON s.id = n.id \
             WHERE {NAME} LIKE 'std::%' OR {NAME} LIKE 'core::%'"
        )),
        0
    );
    assert_eq!(
        db.count(&format!(
            "SELECT definition_kind FROM node n JOIN symbol s ON s.id = n.id \
             WHERE {NAME} = 'demo::total()'"
        )),
        2
    );

    // Kinds: Square a struct (64) despite the TypeAlias of `Self`, Area an
    // interface (256), the impl members methods (8192), demo a module (8).
    let kind = |n: &str| db.count(&format!("SELECT type FROM node WHERE {NAME} = '{n}'"));
    assert_eq!(kind("demo::shapes::Square"), 64);
    assert_eq!(kind("demo::shapes::Area"), 256);
    assert_eq!(kind("demo::shapes::Square::area() (Area)"), 8192);
    assert_eq!(kind("demo::shapes::Square::new()"), 8192);
    assert_eq!(kind("demo"), 8);

    // Paths with forward slashes, though the index uses backslashes.
    assert_eq!(
        db.rows("SELECT path FROM file ORDER BY path"),
        ["/proj/demo/src/main.rs", "/proj/demo/src/shapes.rs"]
    );

    // `local N` is per file: 4 in shapes.rs, 2 in main.rs.
    assert_eq!(db.count("SELECT count(*) FROM local_symbol"), 6);

    // Scope of total(): line 7, the whole body.
    assert_eq!(
        db.rows(&format!(
            "SELECT l.start_line, l.start_column, l.end_line, l.end_column FROM node n \
             JOIN occurrence o ON o.element_id = n.id \
             JOIN source_location l ON l.id = o.source_location_id \
             WHERE {NAME} = 'demo::total()' AND l.type = 1"
        )),
        ["7 | 1 | 7 | 64"]
    );

    // Modules enclose their file, so every reference has a context.
    assert_eq!(stats.references_without_context, 0);
    assert_eq!(db.count("SELECT count(*) FROM error"), 0);
}

#[test]
fn batches_write_only_their_files() {
    let index = rust_index();
    let db_path = scratch("rust-batch.srctrldb");
    let mut o = opts(&db_path);
    // Sourcetrail passes absolute paths, possibly with other slashes.
    o.sources = vec![
        "/proj/demo/src/main.rs".to_string(),
        "/proj/demo/src/gone.rs".to_string(),
    ];
    let stats = convert(&index, &o).unwrap();
    assert_eq!(stats.documents, 1);
    assert_eq!(stats.missing_sources, 1);
    let db = Db::open(&db_path);
    assert_eq!(
        db.rows("SELECT path FROM file ORDER BY path"),
        ["/proj/demo/src/gone.rs", "/proj/demo/src/main.rs"]
    );
    // Square is defined in the other file, but it is still explicit here.
    assert_eq!(
        db.count(&format!(
            "SELECT definition_kind FROM node n JOIN symbol s ON s.id = n.id \
             WHERE {NAME} = 'demo::shapes::Square'"
        )),
        2
    );
    // The missing file gets a non-fatal error.
    assert_eq!(db.count("SELECT count(*) FROM error WHERE fatal = 0"), 1);
    assert_eq!(db.count("SELECT count(*) FROM error WHERE fatal = 1"), 0);
    assert_eq!(
        db.rows("SELECT message FROM error"),
        ["the file is not in the SCIP index (not part of the project?)"]
    );

    // An index made without the tests says why in that error.
    let db_path = scratch("rust-batch-no-tests.srctrldb");
    o.database = db_path.clone();
    o.tests_left_out = Some("thread 'main' panicked at callee.rs:587:17: boom".to_string());
    convert(&index, &o).unwrap();
    let message = &Db::open(&db_path).rows("SELECT message FROM error")[0];
    assert!(
        message.contains("rust-analyzer crashed on the tests")
            && message.ends_with("callee.rs:587:17: boom)"),
        "{message}"
    );
}

/// Shaped like rust-analyzer 1.99.1 on a package with integration tests:
/// every file in `tests/` is a crate of its own, yet its symbols carry the
/// package's name and a `crate/` root, so `check()` in tests/a.rs, in
/// tests/b.rs and in the library are the same SCIP symbol.
///
/// ```text
/// src/lib.rs            pub fn helper() -> i32 { 1 }  pub fn check() {}
/// tests/a.rs            mod common; fn check() -> i32 { demo::helper() + common::shared() }
///                       #[test] fn it() { check(); }
/// tests/b.rs            mod common; fn check() -> i32 { common::shared() }
///                       #[test] fn it() { check(); }
/// tests/common/mod.rs   pub fn shared() -> i32 { 1 }
/// ```
fn rust_tests_index() -> Index {
    let krate = format!("{R}crate/");
    let helper = format!("{R}helper().");
    let check = format!("{R}check().");
    let it = format!("{R}it().");
    let common = format!("{R}common/");
    let shared = format!("{R}common/shared().");
    let lib = doc(
        r"src\lib.rs",
        "rust",
        vec![
            occ(&[0, 0, 1, 0], &krate, DEF, &[0, 0, 1, 0]),
            occ(&[0, 7, 13], &helper, DEF, &[0, 0, 28]),
            occ(&[0, 37, 42], &check, DEF, &[0, 30, 47]),
        ],
        vec![
            info(&krate, Kind::Module, &[]),
            info(&helper, Kind::Function, &[]),
            info(&check, Kind::Function, &[]),
        ],
    );
    let test_a = doc(
        r"tests\a.rs",
        "rust",
        vec![
            occ(&[0, 0, 4, 0], &krate, DEF, &[0, 0, 4, 0]),
            occ(&[0, 4, 10], &common, 0, &[]),
            occ(&[1, 3, 8], &check, DEF, &[1, 0, 70]),
            occ(&[1, 26, 32], &helper, 0, &[]),
            occ(&[1, 45, 51], &common, 0, &[]),
            occ(&[1, 53, 59], &shared, 0, &[]),
            occ(&[3, 3, 5], &it, DEF, &[3, 0, 20]),
            occ(&[3, 10, 15], &check, 0, &[]),
        ],
        vec![
            info(&krate, Kind::Module, &[]),
            info(&check, Kind::Function, &[]),
            info(&it, Kind::Function, &[]),
        ],
    );
    let test_b = doc(
        r"tests\b.rs",
        "rust",
        vec![
            occ(&[0, 0, 4, 0], &krate, DEF, &[0, 0, 4, 0]),
            occ(&[0, 4, 10], &common, 0, &[]),
            occ(&[1, 3, 8], &check, DEF, &[1, 0, 40]),
            occ(&[1, 20, 26], &common, 0, &[]),
            occ(&[1, 28, 34], &shared, 0, &[]),
            occ(&[3, 3, 5], &it, DEF, &[3, 0, 20]),
            occ(&[3, 10, 15], &check, 0, &[]),
        ],
        vec![
            info(&krate, Kind::Module, &[]),
            info(&check, Kind::Function, &[]),
            info(&it, Kind::Function, &[]),
        ],
    );
    let common_mod = doc(
        r"tests\common\mod.rs",
        "rust",
        vec![
            occ(&[0, 0, 1, 0], &common, DEF, &[0, 0, 1, 0]),
            occ(&[0, 7, 13], &shared, DEF, &[0, 0, 28]),
        ],
        vec![
            info(&common, Kind::Module, &[]),
            info(&shared, Kind::Function, &[]),
        ],
    );
    index(
        "rust-analyzer",
        "file:///proj/demo",
        vec![lib, test_a, test_b, common_mod],
    )
}

#[test]
fn rust_integration_tests_are_crates_of_their_own() {
    let index = rust_tests_index();
    let db_path = scratch("rust-tests.srctrldb");
    convert(&index, &opts(&db_path)).unwrap();
    let db = Db::open(&db_path);

    // Each test file is a crate after the package, `tests/a`; the module it
    // shares with the other tests hangs from `tests`.
    let names = db.rows(&format!(
        "SELECT {NAME} FROM node WHERE type <> 262144 ORDER BY 1"
    ));
    for n in [
        "demo::check()",
        "demo::helper()",
        "demo::tests/a",
        "demo::tests/a::check()",
        "demo::tests/a::it()",
        "demo::tests/b::check()",
        "demo::tests/b::it()",
        "demo::tests::common::shared()",
    ] {
        assert!(names.contains(&n.to_string()), "{n} missing from {names:?}");
    }

    // Each test calls its own check(); the library's check() is not called,
    // and helper() is still the library's.
    assert_eq!(
        edges(&db, 8),
        [
            "demo::tests/a::check() | demo::helper()",
            "demo::tests/a::check() | demo::tests::common::shared()",
            "demo::tests/a::it() | demo::tests/a::check()",
            "demo::tests/b::check() | demo::tests::common::shared()",
            "demo::tests/b::it() | demo::tests/b::check()",
        ]
    );

    // A batch with only tests/b.rs names the symbols the same way.
    let db_path = scratch("rust-tests-batch.srctrldb");
    let mut o = opts(&db_path);
    o.sources = vec!["/proj/demo/tests/b.rs".to_string()];
    convert(&index, &o).unwrap();
    assert_eq!(
        edges(&Db::open(&db_path), 8),
        [
            "demo::tests/b::check() | demo::tests::common::shared()",
            "demo::tests/b::it() | demo::tests/b::check()",
        ]
    );
}

/// Shaped like rust-analyzer 1.99.1: two traits named `Area` and an
/// external generic trait. Both impls give their member the same symbol,
/// `impl#[Square][Area]area()`; only the `impl` line tells the traits apart.
///
/// ```text
/// src/lib.rs
///  1 pub mod a { pub trait Area { fn area(&self) -> f64; } }
///  2 pub mod b { pub trait Area { fn area(&self) -> f64; } }
///  3 pub struct Square { pub side: f64 }
///  4 impl a::Area for Square {
///  5     fn area(&self) -> f64 { let r = b::Area::area(self); r }
///  6 }
///  7 use b::Area;
///  8 impl Area for Square {
///  9     fn area(&self) -> f64 { 0.0 }
/// 10 }
/// 11 pub struct Circle;
/// 12 impl<T: Copy> From<T> for Circle { fn from(_: T) -> Self { Circle } }
/// ```
#[test]
fn rust_trait_impls_resolve_the_trait_of_their_impl_line() {
    let krate = format!("{R}crate/");
    let a = format!("{R}a/");
    let a_area = format!("{R}a/Area#");
    let a_area_m = format!("{R}a/Area#area().");
    let b = format!("{R}b/");
    let b_area = format!("{R}b/Area#");
    let b_area_m = format!("{R}b/Area#area().");
    let square = format!("{R}Square#");
    let member = format!("{R}impl#[Square][Area]area().");
    let circle = format!("{R}Circle#");
    let from = format!("{R}impl#[Circle][`From<T>`]from().");
    let copy = format!("{CORE}marker/Copy#");
    let core_from = format!("{CORE}convert/From#");
    let d = doc(
        r"src\lib.rs",
        "rust",
        vec![
            occ(&[0, 0, 12, 0], &krate, DEF, &[0, 0, 12, 0]),
            occ(&[0, 8, 9], &a, DEF, &[0, 0, 56]),
            occ(&[0, 22, 26], &a_area, DEF, &[0, 12, 54]),
            occ(&[0, 32, 36], &a_area_m, DEF, &[0, 29, 52]),
            occ(&[1, 8, 9], &b, DEF, &[1, 0, 56]),
            occ(&[1, 22, 26], &b_area, DEF, &[1, 12, 54]),
            occ(&[1, 32, 36], &b_area_m, DEF, &[1, 29, 52]),
            occ(&[2, 11, 17], &square, DEF, &[2, 0, 34]),
            occ(&[3, 5, 6], &a, 0, &[]),
            occ(&[3, 8, 12], &a_area, 0, &[]),
            occ(&[3, 17, 23], &square, 0, &[]),
            occ(&[4, 7, 11], &member, DEF, &[4, 4, 4, 61]),
            // A call through b::Area inside the body is not an `impl` line.
            occ(&[4, 39, 43], &b_area, 0, &[]),
            occ(&[4, 45, 49], &b_area_m, 0, &[]),
            occ(&[6, 4, 5], &b, 0, &[]),
            occ(&[6, 7, 11], &b_area, 0, &[]),
            occ(&[7, 5, 9], &b_area, 0, &[]),
            occ(&[7, 14, 20], &square, 0, &[]),
            occ(&[8, 7, 11], &member, DEF, &[8, 4, 8, 33]),
            occ(&[10, 11, 17], &circle, DEF, &[10, 0, 18]),
            occ(&[11, 8, 12], &copy, 0, &[]),
            occ(&[11, 14, 18], &core_from, 0, &[]),
            occ(&[11, 26, 32], &circle, 0, &[]),
            occ(&[11, 38, 42], &from, DEF, &[11, 35, 69]),
        ],
        vec![
            info(&krate, Kind::Module, &[]),
            info(&a, Kind::Module, &[]),
            info(&a_area, Kind::Trait, &[]),
            info(&a_area_m, Kind::TraitMethod, &[]),
            info(&b, Kind::Module, &[]),
            info(&b_area, Kind::Trait, &[]),
            info(&b_area_m, Kind::TraitMethod, &[]),
            info(&square, Kind::Struct, &[]),
            info(&member, Kind::Method, &[]),
            info(&circle, Kind::Struct, &[]),
            info(&from, Kind::StaticMethod, &[]),
        ],
    );
    let db_path = scratch("rust-traits.srctrldb");
    convert(
        &index("rust-analyzer", "file:///proj/demo", vec![d]),
        &opts(&db_path),
    )
    .unwrap();
    let db = Db::open(&db_path);
    // Each impl inherits from the trait its line names, though the name
    // `Area` is not unique; core's From has no SymbolInformation here.
    assert_eq!(
        edges(&db, 16),
        [
            "demo::Circle | core::convert::From",
            "demo::Square | demo::a::Area",
            "demo::Square | demo::b::Area",
        ]
    );
    assert_eq!(
        edges(&db, 32),
        [
            "demo::Square::area() (Area) | demo::a::Area::area()",
            "demo::Square::area() (Area) | demo::b::Area::area()",
        ]
    );
}

#[test]
fn csharp_overloads_and_relationships() {
    let shape = "scip-dotnet nuget . . App/IShape#";
    let shape_area = "scip-dotnet nuget . . App/IShape#Area().";
    let square = "scip-dotnet nuget . . App/Square#";
    let square_area = "scip-dotnet nuget . . App/Square#Area().";
    let a = "scip-dotnet nuget . . App/Square#Scale().";
    let b = "scip-dotnet nuget . . App/Square#Scale(+1).";
    let caller = "scip-dotnet nuget . . App/Program#Main().";
    let using = "scip-dotnet nuget . . System/";
    let d = doc(
        "Program.cs",
        "CSharp",
        vec![
            occ(&[0, 6, 12], using, IMPORT, &[]),
            occ(&[1, 17, 23], shape, DEF, &[1, 0, 1, 40]),
            occ(&[1, 30, 34], shape_area, DEF, &[1, 25, 38]),
            occ(&[2, 13, 19], square, DEF, &[2, 0, 9, 1]),
            occ(&[2, 22, 28], shape, 0, &[]),
            occ(&[3, 18, 22], square_area, DEF, &[3, 4, 3, 40]),
            occ(&[4, 16, 21], a, DEF, &[4, 4, 4, 40]),
            occ(&[5, 16, 21], b, DEF, &[5, 4, 5, 50]),
            occ(&[6, 16, 20], caller, DEF, &[6, 4, 8, 5]),
            occ(&[7, 8, 13], a, 0, &[]),
            occ(&[7, 20, 25], b, 0, &[]),
        ],
        vec![
            info(shape, Kind::Interface, &[]),
            info(shape_area, Kind::AbstractMethod, &[]),
            info(square, Kind::Class, &[shape]),
            info(square_area, Kind::Method, &[shape_area]),
            info(a, Kind::Method, &[]),
            info(b, Kind::Method, &[]),
            info(caller, Kind::StaticMethod, &[]),
        ],
    );
    let db_path = scratch("csharp.srctrldb");
    convert(
        &index("scip-dotnet", "file:///proj/app", vec![d]),
        &opts(&db_path),
    )
    .unwrap();
    let db = Db::open(&db_path);
    // Overloads are two symbols and two calls; `.` is the delimiter.
    assert_eq!(
        edges(&db, 8),
        [
            "App.Program.Main() | App.Square.Scale()",
            "App.Program.Main() | App.Square.Scale(+1)"
        ]
    );
    // Relationships from SymbolInformation.
    assert_eq!(edges(&db, 16), ["App.Square | App.IShape"]);
    assert_eq!(edges(&db, 32), ["App.Square.Area() | App.IShape.Area()"]);
    // The using directive is an import from the file.
    assert_eq!(edges(&db, 512).len(), 1);
    assert_eq!(db.rows("SELECT language FROM file"), ["csharp"]);
}

#[test]
fn reads_an_index_file() {
    let scip_path = scratch("rust.scip");
    scip::write_message_to_file(&scip_path, rust_index()).unwrap();
    let db_path = scratch("rust-file.srctrldb");
    let mut o = opts(&db_path);
    o.scip = scip_path;
    // A Windows-style path for a file of the index still matches.
    o.sources = vec![r"\proj\demo\src\shapes.rs".to_string()];
    let stats = scip2sourcetrail::run(&o).unwrap();
    assert_eq!((stats.documents, stats.missing_sources), (1, 0));
}

#[test]
fn bad_input_fails_cleanly() {
    let db_path = scratch("bad.srctrldb");
    let mut o = opts(&db_path);
    o.scip = scratch("not-an-index.scip");
    std::fs::write(&o.scip, b"\xff\xff\xff not protobuf").unwrap();
    assert!(scip2sourcetrail::run(&o).is_err());
    o.scip = scratch("does-not-exist.scip");
    assert!(scip2sourcetrail::run(&o)
        .unwrap_err()
        .contains("cannot read"));
}

/// Shaped like scip-dotnet 0.2.16: no enclosing ranges, no kinds,
/// `.ctor` names, and assembly names as packages.
#[test]
fn csharp_without_scopes_or_kinds_uses_the_text() {
    const D: &str = "scip-dotnet nuget . . ";
    let text = "namespace Demo;\n\
                public class Square\n\
                {\n\
                \x20   public double Side { get; }\n\
                \x20   public Square(double side) { Side = side; }\n\
                \x20   public double Twice() => Side * 2;\n\
                }\n";
    let square = format!("{D}Demo/Square#");
    let side = format!("{D}Demo/Square#Side.");
    let ctor = format!("{D}Demo/Square#`.ctor`().");
    let twice = format!("{D}Demo/Square#Twice().");
    let console = "scip-dotnet nuget System.Console 10.0.0.0 System/Console#";
    let mut d = doc(
        "Shapes.cs",
        "C#",
        vec![
            occ(&[0, 10, 14], &format!("{D}Demo/"), 0, &[]),
            occ(&[1, 13, 19], &square, DEF, &[]),
            occ(&[3, 18, 22], &side, DEF, &[]),
            occ(&[4, 11, 17], &ctor, DEF, &[]),
            occ(&[4, 33, 37], &side, 0, &[]),
            occ(&[5, 18, 23], &twice, DEF, &[]),
            occ(&[5, 29, 33], &side, 0, &[]),
            occ(&[5, 37, 38], console, 0, &[]),
        ],
        [&square, &side, &ctor, &twice]
            .iter()
            .map(|s| info(s, Kind::UnspecifiedKind, &[]))
            .collect(),
    );
    d.text = text.to_string();
    let db_path = scratch("csharp-text.srctrldb");
    let stats = convert(
        &index("scip-dotnet", "file:///proj/app", vec![d]),
        &opts(&db_path),
    )
    .unwrap();
    let db = Db::open(&db_path);
    // Four bodies from the text; only `namespace Demo;` hangs from the file.
    assert_eq!(stats.scopes_from_text, 4);
    assert_eq!(stats.references_without_context, 1);
    assert_eq!(
        edges(&db, 4),
        [
            "/proj/app/Shapes.cs | Demo",
            "Demo.Square.Square() | Demo.Square.Side",
            "Demo.Square.Twice() | Demo.Square.Side",
        ]
    );
    // `class` before the name: a class (128), not a plain type.
    assert_eq!(
        db.count(&format!(
            "SELECT type FROM node WHERE {NAME} = 'Demo.Square'"
        )),
        128
    );
    // The assembly is not a level of the name.
    assert_eq!(
        db.count(&format!(
            "SELECT count(*) FROM node WHERE {NAME} = 'System.Console'"
        )),
        1
    );
    // The scope of Twice() ends at its `;`.
    assert_eq!(
        db.rows(&format!(
            "SELECT l.start_line, l.end_line, l.end_column FROM node n \
             JOIN occurrence o ON o.element_id = n.id \
             JOIN source_location l ON l.id = o.source_location_id \
             WHERE {NAME} = 'Demo.Square.Twice()' AND l.type = 1"
        )),
        ["6 | 6 | 38"]
    );
}

/// scip-dotnet gives no bodies, so they come from the text, which has an
/// `#if` with two headers for one method and quotes and braces inside the
/// hole of an interpolated string. Only the `#else` branch has occurrences:
/// it is the one that was compiled.
#[test]
fn csharp_text_with_conditional_compilation_and_interpolation() {
    const D: &str = "scip-dotnet nuget . . ";
    let text = "namespace Demo;\n\
                public class Box\n\
                {\n\
                #if LEGACY\n\
                \x20   public int Size(int[] s) {\n\
                #else\n\
                \x20   public int Size(System.Span<int> s) {\n\
                #endif\n\
                \x20       return Count;\n\
                \x20   }\n\
                \x20   public int Count => 3;\n\
                \x20   public string Show() => $\"{(Count > 0 ? \"}\" : \"{\")}\";\n\
                \x20   public string Again() => Show();\n\
                }\n";
    let class = format!("{D}Demo/Box#");
    let size = format!("{D}Demo/Box#Size().");
    let count = format!("{D}Demo/Box#Count.");
    let show = format!("{D}Demo/Box#Show().");
    let again = format!("{D}Demo/Box#Again().");
    let mut d = doc(
        "Box.cs",
        "C#",
        vec![
            occ(&[1, 13, 16], &class, DEF, &[]),
            occ(&[6, 15, 19], &size, DEF, &[]),
            occ(&[8, 15, 20], &count, 0, &[]),
            occ(&[10, 15, 20], &count, DEF, &[]),
            occ(&[11, 18, 22], &show, DEF, &[]),
            occ(&[11, 32, 37], &count, 0, &[]),
            occ(&[12, 18, 23], &again, DEF, &[]),
            occ(&[12, 29, 33], &show, 0, &[]),
        ],
        [&class, &size, &count, &show, &again]
            .iter()
            .map(|s| info(s, Kind::UnspecifiedKind, &[]))
            .collect(),
    );
    d.text = text.to_string();
    let db_path = scratch("csharp-if-interpolation.srctrldb");
    let stats = convert(
        &index("scip-dotnet", "file:///proj/app", vec![d]),
        &opts(&db_path),
    )
    .unwrap();
    let db = Db::open(&db_path);
    // Every definition has a body, and every reference a context.
    assert_eq!(stats.scopes_from_text, 5);
    assert_eq!(stats.references_without_context, 0);
    // The quotes in `"}"` do not end the interpolated string of Show().
    assert_eq!(
        edges(&db, 4),
        [
            "Demo.Box.Show() | Demo.Box.Count",
            "Demo.Box.Size() | Demo.Box.Count",
        ]
    );
    assert_eq!(edges(&db, 8), ["Demo.Box.Again() | Demo.Box.Show()"]);
    // The class ends on its own brace although the #if has two `{`.
    let scope = |n: &str| {
        db.rows(&format!(
            "SELECT l.start_line, l.end_line, l.end_column FROM node n \
             JOIN occurrence o ON o.element_id = n.id \
             JOIN source_location l ON l.id = o.source_location_id \
             WHERE {NAME} = '{n}' AND l.type = 1"
        ))
    };
    assert_eq!(scope("Demo.Box"), ["2 | 14 | 1"]);
    assert_eq!(scope("Demo.Box.Size()"), ["7 | 10 | 5"]);
}

/// The location of the reference to `target` and the text it covers,
/// counting columns in characters as Sourcetrail does.
fn reference_text(db: &Db, target: &str, text: &str) -> (String, String) {
    let row = db.rows(&format!(
        "SELECT l.start_line, l.start_column, l.end_line, l.end_column FROM edge e \
         JOIN node t ON t.id = e.target_node_id JOIN occurrence o ON o.element_id = e.id \
         JOIN source_location l ON l.id = o.source_location_id \
         WHERE e.type <> 512 AND {} = '{target}'",
        NAME.replace("serialized_name", "t.serialized_name")
    ));
    let location = row.first().cloned().unwrap_or_default();
    let n: Vec<usize> = location
        .split(" | ")
        .filter_map(|v| v.parse().ok())
        .collect();
    let covered = match n.as_slice() {
        [l, s, _, e] => text
            .lines()
            .nth(l - 1)
            .unwrap()
            .chars()
            .skip(s - 1)
            .take(e + 1 - s)
            .collect(),
        _ => String::new(),
    };
    (location, covered)
}

/// Columns in the units each indexer declares (or uses): UTF-8 bytes for
/// rust-analyzer, UTF-16 for scip-dotnet, which leaves the field empty.
/// Sourcetrail counts characters.
#[test]
fn columns_follow_the_position_encoding_of_the_index() {
    use scip::types::PositionEncoding;

    // rust-analyzer 1.99.1 on this file: `name` is at bytes 44-48.
    let rust_text = "pub fn name() -> &'static str { \"x\" }\n\
                     pub fn twice() -> usize { let s = \"ñ😀\"; name().len() + s.len() }\n";
    let name = format!("{R}uni/name().");
    let twice = format!("{R}uni/twice().");
    let mut d = doc(
        r"src\uni.rs",
        "rust",
        vec![
            occ(&[0, 0, 2, 0], &format!("{R}uni/"), DEF, &[0, 0, 2, 0]),
            occ(&[0, 7, 11], &name, DEF, &[0, 0, 37]),
            occ(&[1, 7, 12], &twice, DEF, &[1, 0, 70]),
            occ(&[1, 44, 48], &name, 0, &[]),
        ],
        vec![],
    );
    d.text = rust_text.to_string();
    d.position_encoding = EnumOrUnknown::new(PositionEncoding::UTF8CodeUnitOffsetFromLineStart);
    let db_path = scratch("rust-utf8.srctrldb");
    convert(
        &index("rust-analyzer", "file:///proj/demo", vec![d]),
        &opts(&db_path),
    )
    .unwrap();
    assert_eq!(
        reference_text(&Db::open(&db_path), "demo::uni::name()", rust_text),
        ("2 | 41 | 2 | 44".to_string(), "name".to_string())
    );

    // scip-dotnet 0.2.16 on this file: `Name` is at UTF-16 units 60-64,
    // and the body of Twice() comes from the text, in characters.
    const D: &str = "scip-dotnet nuget . . ";
    let cs_text = "namespace Demo;\n\
                   public static class Uni\n\
                   {\n\
                   \x20   public static string Name() => \"ñandú 😀\";\n\
                   \x20   public static int Twice(int x) { var s = \"😀😀\"; return Name().Length + x * 2; }\n\
                   }\n";
    let name = format!("{D}Demo/Uni#Name().");
    let twice = format!("{D}Demo/Uni#Twice().");
    let mut d = doc(
        "Uni.cs",
        "C#",
        vec![
            occ(&[1, 20, 23], &format!("{D}Demo/Uni#"), DEF, &[]),
            occ(&[3, 25, 29], &name, DEF, &[]),
            occ(&[4, 22, 27], &twice, DEF, &[]),
            occ(&[4, 60, 64], &name, 0, &[]),
        ],
        vec![],
    );
    d.text = cs_text.to_string();
    let db_path = scratch("csharp-utf16.srctrldb");
    convert(
        &index("scip-dotnet", "file:///proj/app", vec![d]),
        &opts(&db_path),
    )
    .unwrap();
    let db = Db::open(&db_path);
    assert_eq!(
        reference_text(&db, "Demo.Uni.Name()", cs_text),
        ("5 | 59 | 5 | 62".to_string(), "Name".to_string())
    );
    assert_eq!(edges(&db, 8), ["Demo.Uni.Twice() | Demo.Uni.Name()"]);
    let line_5 = cs_text.lines().nth(4).unwrap().chars().count();
    assert_eq!(
        db.rows(&format!(
            "SELECT l.end_line, l.end_column FROM node n \
             JOIN occurrence o ON o.element_id = n.id \
             JOIN source_location l ON l.id = o.source_location_id \
             WHERE {NAME} = 'Demo.Uni.Twice()' AND l.type = 1"
        )),
        [format!("5 | {line_5}")]
    );
}

#[test]
fn role_constants() {
    assert_eq!(SymbolRole::Definition.value(), DEF);
    assert_eq!(SymbolRole::Import.value(), IMPORT);
}
