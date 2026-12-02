//! SCIP symbols to Sourcetrail names and kinds.
//!
//! A global SCIP symbol is `<scheme> <manager> <package> <version>
//! <descriptors>`. Each descriptor becomes one level of the Sourcetrail name;
//! for Rust, the crate is the first level.
//! The name depends only on the symbol string, so the same symbol gets the
//! same Sourcetrail node in every batch.

use crate::writer::{NameElement, SymbolKind};
use protobuf::Enum;
use scip::types::descriptor::Suffix;
use scip::types::symbol_information::Kind;
use scip::types::SymbolInformation;

/// What a SCIP symbol becomes in Sourcetrail.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Target {
    /// A node with a qualified name and a kind guessed from its last
    /// descriptor (the SymbolInformation kind, when there is one, wins).
    Global {
        name: Vec<NameElement>,
        kind: Option<SymbolKind>,
        /// The symbol is another name for an existing node (rust-analyzer's
        /// `impl#[T]` is `Self`, i.e. `T`): no kind is recorded for it.
        alias: bool,
        /// A method of `impl Trait for T` (rust-analyzer): the trait's simple
        /// name. `name` is then `T::method` and T implements the trait.
        trait_impl: Option<String>,
    },
    /// A local symbol (a `local N` symbol or a parameter). The string is a
    /// globally unique name for it.
    Local(String),
}

/// A descriptor reduced to what the name needs.
struct Level {
    name: String,
    suffix: i32,
    disambiguator: String,
}

/// `Add<Self>` (written with backticks in SCIP) -> `Add`.
fn simple_type_name(name: &str) -> String {
    let n = name.trim_matches('`');
    n.split('<').next().unwrap_or(n).trim().to_string()
}

/// rust-analyzer names a crate root `crate/`, and an impl block `impl#` with
/// its self type and trait as type parameters: `impl#[Square]new().` and
/// `impl#[Square][Area]area().`. This turns them into what a Rust programmer
/// writes: `Square::new` and `Square::area` (for Area). Returns the levels,
/// whether the symbol is the `Self` alias, and the trait.
fn rust_levels(mut levels: Vec<Level>) -> (Vec<Level>, bool, Option<String>) {
    let namespace = Suffix::Namespace.value();
    let type_ = Suffix::Type.value();
    let type_parameter = Suffix::TypeParameter.value();
    if levels
        .first()
        .is_some_and(|l| l.suffix == namespace && l.name == "crate")
    {
        levels.remove(0);
    }
    let mut alias = false;
    let mut trait_name = None;
    if let Some(i) = levels
        .iter()
        .position(|l| l.suffix == type_ && l.name == "impl")
    {
        let params: Vec<String> = levels[i + 1..]
            .iter()
            .take_while(|l| l.suffix == type_parameter)
            .map(|l| simple_type_name(&l.name))
            .collect();
        if let Some(self_type) = params.first() {
            let rest: Vec<Level> = levels.split_off(i + 1 + params.len());
            levels.truncate(i);
            levels.push(Level {
                name: self_type.clone(),
                suffix: type_,
                disambiguator: String::new(),
            });
            alias = rest.is_empty();
            trait_name = params.get(1).cloned();
            levels.extend(rest);
        }
    }
    (levels, alias, trait_name)
}

/// scip-dotnet names constructors `.ctor` and static constructors `.cctor`,
/// as in IL. Name them after their type, as C# does: `Square.Square()`,
/// and `Square.static Square()` for the static one, so they stay apart.
fn dotnet_levels(mut levels: Vec<Level>) -> Vec<Level> {
    for i in 1..levels.len() {
        let owner = levels[i - 1].name.clone();
        match levels[i].name.as_str() {
            ".ctor" => levels[i].name = owner,
            ".cctor" => levels[i].name = format!("static {owner}"),
            _ => {}
        }
    }
    levels
}

/// Parses a SCIP symbol. `document` is the relative path of the document the
/// symbol appears in; it makes `local N` names unique. Returns None for
/// symbols that cannot be parsed or have no descriptors.
pub fn parse(symbol: &str, document: &str) -> Option<Target> {
    if scip::symbol::is_local_symbol(symbol) {
        return Some(Target::Local(format!("{document}#{symbol}")));
    }
    let parsed = scip::symbol::parse_symbol(symbol).ok()?;
    if parsed.descriptors.is_empty() {
        return None;
    }
    let mut levels = Vec::new();
    for d in &parsed.descriptors {
        let suffix = d.suffix.value();
        if suffix == Suffix::Parameter.value() || suffix == Suffix::Local.value() {
            // Parameters are locals of their function in Sourcetrail.
            return Some(Target::Local(symbol.to_string()));
        }
        if !d.name.is_empty() {
            levels.push(Level {
                name: d.name.clone(),
                suffix,
                disambiguator: d.disambiguator.clone(),
            });
        }
    }
    let (levels, alias, trait_impl) = if parsed.scheme == "rust-analyzer" {
        rust_levels(levels)
    } else if parsed.scheme == "scip-dotnet" {
        (dotnet_levels(levels), false, None)
    } else {
        (levels, false, None)
    };

    let mut name = Vec::new();
    // A Rust crate is the first level of every Rust path. Other package
    // names (a NuGet assembly, a Maven artifact) are not part of the
    // qualified name.
    if let Some(package) = parsed
        .package
        .as_ref()
        .filter(|_| parsed.scheme == "rust-analyzer")
    {
        if !package.name.is_empty() {
            name.push(NameElement {
                name: package.name.clone(),
                ..Default::default()
            });
        }
    }
    let mut kind = if levels.is_empty() {
        Some(SymbolKind::Module)
    } else {
        None
    };
    let mut parent_is_type = false;
    let count = levels.len();
    for (i, l) in levels.into_iter().enumerate() {
        let mut element = NameElement {
            name: l.name,
            ..Default::default()
        };
        if l.suffix == Suffix::Method.value() {
            // The disambiguator tells overloads apart, e.g. `(+1)`; the trait
            // tells `Square::area` for Area from an inherent `Square::area`.
            element.postfix = if l.disambiguator.is_empty() {
                "()".to_string()
            } else {
                format!("({})", l.disambiguator)
            };
            if let Some(t) = &trait_impl {
                element.postfix.push_str(&format!(" ({t})"));
            }
        }
        if i + 1 == count {
            kind = kind_from_suffix(l.suffix, parent_is_type);
        }
        // Type parameters do not change what the member hangs from.
        if l.suffix != Suffix::TypeParameter.value() {
            parent_is_type = l.suffix == Suffix::Type.value();
        }
        name.push(element);
    }
    if name.is_empty() {
        return None;
    }
    let trait_impl = if alias { None } else { trait_impl };
    Some(Target::Global {
        name,
        kind,
        alias,
        trait_impl,
    })
}

fn kind_from_suffix(suffix: i32, parent_is_type: bool) -> Option<SymbolKind> {
    if suffix == Suffix::Namespace.value() {
        Some(SymbolKind::Namespace)
    } else if suffix == Suffix::Type.value() {
        Some(SymbolKind::Type)
    } else if suffix == Suffix::Term.value() {
        Some(if parent_is_type {
            SymbolKind::Field
        } else {
            SymbolKind::GlobalVariable
        })
    } else if suffix == Suffix::Method.value() {
        Some(if parent_is_type {
            SymbolKind::Method
        } else {
            SymbolKind::Function
        })
    } else if suffix == Suffix::TypeParameter.value() {
        Some(SymbolKind::TypeParameter)
    } else if suffix == Suffix::Macro.value() {
        Some(SymbolKind::Macro)
    } else {
        None
    }
}

/// The Sourcetrail kind for a SymbolInformation kind; it wins over the guess
/// from the descriptor. When SCIP gives no kind, or one without an
/// equivalent, the guess is kept.
pub fn kind_from_info(info: &SymbolInformation, guess: Option<SymbolKind>) -> Option<SymbolKind> {
    let Ok(kind) = info.kind.enum_value() else {
        return guess;
    };
    use Kind::*;
    let mapped = match kind {
        Class | SingletonClass | Object => SymbolKind::Class,
        Struct => SymbolKind::Struct,
        Interface | Trait | Protocol | TypeClass | Mixin => SymbolKind::Interface,
        Enum => SymbolKind::Enum,
        EnumMember => SymbolKind::EnumConstant,
        Union => SymbolKind::Union,
        TypeAlias | AssociatedType | Delegate => SymbolKind::Typedef,
        Type | TypeFamily | Concept => SymbolKind::Type,
        TypeParameter => SymbolKind::TypeParameter,
        Module | Library | File => SymbolKind::Module,
        Namespace | PackageObject => SymbolKind::Namespace,
        Package => SymbolKind::Package,
        Function => SymbolKind::Function,
        Method | AbstractMethod | Constructor | Getter | Setter | Accessor | StaticMethod
        | TraitMethod | ProtocolMethod | PureVirtualMethod | MethodSpecification
        | TypeClassMethod | SingletonMethod | MethodAlias | Operator | Extension => {
            SymbolKind::Method
        }
        Field | StaticField | StaticDataMember | Property | StaticProperty | Event
        | StaticEvent => SymbolKind::Field,
        Constant | Variable | StaticVariable | Value => match guess {
            Some(SymbolKind::Field) => SymbolKind::Field,
            _ => SymbolKind::GlobalVariable,
        },
        Macro => SymbolKind::Macro,
        Attribute => SymbolKind::Annotation,
        _ => return guess,
    };
    Some(mapped)
}

/// The Cargo directories whose files are crates of their own, not modules
/// of the package's library or binary.
const CARGO_TARGET_DIRS: [&str; 3] = ["tests", "examples", "benches"];

/// The separate Cargo crate a document belongs to, when it is an integration
/// test, an example or a bench: `tests/a.rs` and `tests/a/main.rs` are the
/// crate `tests/a`. Other files in those directories (`tests/common/mod.rs`)
/// are modules that several of those crates include: they get the directory
/// alone (`tests`). `main_dirs` holds the `tests/<dir>` prefixes (with the
/// package path in front) that have a `main.rs`, i.e. crates in a directory.
///
/// rust-analyzer gives every one of those crates the package's name and a
/// `crate/` root, so without this two tests that both define `check()`
/// become one node, and they share it with the library's own `check()`.
/// A `tests` directory under `src/` is an ordinary module and is left alone.
pub fn cargo_target(
    relative_path: &str,
    main_dirs: &std::collections::HashSet<String>,
) -> Option<String> {
    let path = relative_path.replace('\\', "/");
    let segments: Vec<&str> = path.split('/').collect();
    let i = segments
        .iter()
        .position(|s| CARGO_TARGET_DIRS.contains(s) || *s == "src")?;
    if segments[i] == "src" || i + 1 >= segments.len() {
        return None;
    }
    let dir = segments[i];
    let rest = &segments[i + 1..];
    // `examples/foo/src/main.rs` is a workspace package of its own, with its
    // own name in the symbols.
    if rest.contains(&"src") {
        return None;
    }
    if rest.len() == 1 {
        let stem = rest[0].strip_suffix(".rs")?;
        return Some(format!("{dir}/{stem}"));
    }
    let crate_dir = segments[..i + 2].join("/");
    if main_dirs.contains(&crate_dir) {
        Some(format!("{dir}/{}", rest[0]))
    } else {
        Some(dir.to_string())
    }
}

/// The `tests/<dir>` prefixes (see [`cargo_target`]) that hold a `main.rs`.
pub fn cargo_main_dirs<'a>(
    relative_paths: impl Iterator<Item = &'a str>,
) -> std::collections::HashSet<String> {
    let mut dirs = std::collections::HashSet::new();
    for p in relative_paths {
        let path = p.replace('\\', "/");
        let Some(prefix) = path.strip_suffix("/main.rs") else {
            continue;
        };
        let segments: Vec<&str> = prefix.split('/').collect();
        if segments.len() >= 2 && CARGO_TARGET_DIRS.contains(&segments[segments.len() - 2]) {
            dirs.insert(prefix.to_string());
        }
    }
    dirs
}

/// The name delimiter for a language: `::` for Rust and C/C++, `.` otherwise.
pub fn delimiter_for(language: &str, scheme: &str) -> &'static str {
    let l = language.to_ascii_lowercase();
    if l == "rust"
        || l == "c"
        || l == "cpp"
        || l == "c++"
        || scheme == "rust-analyzer"
        || scheme == "scip-clang"
    {
        "::"
    } else {
        "."
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn names(t: &Target) -> Vec<String> {
        match t {
            Target::Global { name, .. } => name
                .iter()
                .map(|e| format!("{}{}", e.name, e.postfix))
                .collect(),
            Target::Local(s) => vec![format!("local:{s}")],
        }
    }

    #[test]
    fn rust_method() {
        let t = parse(
            "rust-analyzer cargo demo 0.1.0 shapes/Box#grow().",
            "src/lib.rs",
        )
        .unwrap();
        assert_eq!(names(&t), ["demo", "shapes", "Box", "grow()"]);
        assert!(matches!(
            t,
            Target::Global {
                kind: Some(SymbolKind::Method),
                ..
            }
        ));
    }

    #[test]
    fn free_function_and_field() {
        let f = parse("rust-analyzer cargo demo 0.1.0 util/helper().", "a.rs").unwrap();
        assert!(matches!(
            f,
            Target::Global {
                kind: Some(SymbolKind::Function),
                ..
            }
        ));
        let g = parse("rust-analyzer cargo demo 0.1.0 shapes/Box#width.", "a.rs").unwrap();
        assert!(matches!(
            g,
            Target::Global {
                kind: Some(SymbolKind::Field),
                ..
            }
        ));
    }

    #[test]
    fn overloads_differ() {
        let a = parse("scip-dotnet nuget . . App/Shape#Area().", "a.cs").unwrap();
        let b = parse("scip-dotnet nuget . . App/Shape#Area(+1).", "a.cs").unwrap();
        assert_eq!(names(&a), ["App", "Shape", "Area()"]);
        assert_eq!(names(&b), ["App", "Shape", "Area(+1)"]);
    }

    #[test]
    fn locals_and_parameters() {
        assert_eq!(
            parse("local 3", "src/a.rs"),
            Some(Target::Local("src/a.rs#local 3".into()))
        );
        let p = parse("rust-analyzer cargo demo 0.1.0 util/helper().(x)", "a.rs").unwrap();
        assert!(matches!(p, Target::Local(_)));
    }

    #[test]
    fn rust_analyzer_impls_and_crate_root() {
        const R: &str = "rust-analyzer cargo demo 0.1.0 ";
        let root = parse(&format!("{R}crate/"), "src/main.rs").unwrap();
        assert_eq!(names(&root), ["demo"]);
        assert!(matches!(
            root,
            Target::Global {
                kind: Some(SymbolKind::Module),
                ..
            }
        ));

        let inherent = parse(&format!("{R}shapes/impl#[Square]new()."), "a.rs").unwrap();
        assert_eq!(names(&inherent), ["demo", "shapes", "Square", "new()"]);
        assert!(matches!(
            inherent,
            Target::Global {
                kind: Some(SymbolKind::Method),
                alias: false,
                trait_impl: None,
                ..
            }
        ));

        let trait_impl = parse(&format!("{R}shapes/impl#[Square][Area]area()."), "a.rs").unwrap();
        assert_eq!(
            names(&trait_impl),
            ["demo", "shapes", "Square", "area() (Area)"]
        );
        assert!(matches!(&trait_impl, Target::Global { trait_impl: Some(t), .. } if t == "Area"));

        // `Self` names the type: an alias without a kind of its own.
        let alias = parse(&format!("{R}shapes/impl#[Square]"), "a.rs").unwrap();
        assert_eq!(names(&alias), ["demo", "shapes", "Square"]);
        assert!(matches!(
            alias,
            Target::Global {
                alias: true,
                trait_impl: None,
                ..
            }
        ));

        // Generic traits lose their arguments and backticks.
        let core = "rust-analyzer cargo core https://github.com/rust-lang/rust/library/core \
                    ops/arith/impl#[f64][`Add<Self>`]add().";
        assert_eq!(
            names(&parse(core, "a.rs").unwrap()),
            ["core", "ops", "arith", "f64", "add() (Add)"]
        );

        // Other schemes keep `impl` and `crate` as plain names.
        let other = parse("scip-other cargo demo 0.1.0 crate/impl#", "a.rs").unwrap();
        assert_eq!(names(&other), ["crate", "impl"]);

        // NuGet assemblies are not levels: System.Console.WriteLine.
        let nuget = "scip-dotnet nuget System.Console 10.0.0.0 System/Console#WriteLine(+6).";
        assert_eq!(
            names(&parse(nuget, "a.cs").unwrap()),
            ["System", "Console", "WriteLine(+6)"]
        );
        let ctor = "scip-dotnet nuget . . Demo/Square#`.ctor`().";
        assert_eq!(
            names(&parse(ctor, "a.cs").unwrap()),
            ["Demo", "Square", "Square()"]
        );
        let cctor = "scip-dotnet nuget . . Demo/Square#`.cctor`().";
        assert_eq!(
            names(&parse(cctor, "a.cs").unwrap()),
            ["Demo", "Square", "static Square()"]
        );
    }

    #[test]
    fn cargo_targets() {
        let docs = [
            "src/lib.rs",
            r"tests\a.rs",
            "tests/common/mod.rs",
            "tests/big/main.rs",
            "tests/big/util.rs",
            "crates/eps/tests/x.rs",
            "crates/eps/src/import/ai/tests.rs",
            "src/tests/mod.rs",
            "examples/demo.rs",
            "benches/speed.rs",
        ];
        let mains = cargo_main_dirs(docs.iter().copied());
        let t = |p: &str| cargo_target(p, &mains);
        assert_eq!(t("src/lib.rs"), None);
        assert_eq!(t(r"tests\a.rs").as_deref(), Some("tests/a"));
        assert_eq!(t("tests/common/mod.rs").as_deref(), Some("tests"));
        assert_eq!(t("tests/big/main.rs").as_deref(), Some("tests/big"));
        assert_eq!(t("tests/big/util.rs").as_deref(), Some("tests/big"));
        assert_eq!(t("crates/eps/tests/x.rs").as_deref(), Some("tests/x"));
        // A `tests` module of the library is not a crate.
        assert_eq!(t("crates/eps/src/import/ai/tests.rs"), None);
        assert_eq!(t("src/tests/mod.rs"), None);
        assert_eq!(t("examples/demo.rs").as_deref(), Some("examples/demo"));
        assert_eq!(t("benches/speed.rs").as_deref(), Some("benches/speed"));
        // A workspace member that lives in `examples/` is a package.
        assert_eq!(t("examples/app/src/main.rs"), None);
    }

    #[test]
    fn delimiters() {
        assert_eq!(delimiter_for("rust", ""), "::");
        assert_eq!(delimiter_for("", "rust-analyzer"), "::");
        assert_eq!(delimiter_for("CSharp", "scip-dotnet"), ".");
    }
}
