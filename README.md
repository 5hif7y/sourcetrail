# Sourcetrail

Sourcetrail is a free, open-source source explorer. It indexes a code base into a SQLite
database (`.srctrldb`) and lets people and tools navigate symbols, references, calls and
inheritance across the whole project.

This tree turns Sourcetrail into a **modular indexing engine**:

* **Headless first.** The default build is a small command-line tool (`sourcetrail_cli`,
  about 2 MB) with no Qt, no LLVM and no Java. The desktop GUI is an opt-in profile.
* **Plugins.** Languages and services are plugins over a small core
  (`src/lib/plugin`): reversible registrations, a C ABI for dynamic plugins, and runtime
  profiles.
* **Languages.**

  | Language | Indexer |
  |---|---|
  | C, C++ | Clang/LLVM 22 plugin (`cxx` feature) |
  | Java | Eclipse JDT through JNI |
  | Python | `SourcetrailPythonIndexer` (jedi, parso, numbat) |
  | Odin | native indexer written in Odin (`src/odin_indexer`) |
  | Rust | `rust-analyzer scip` + `scip2sourcetrail` |
  | C# | `scip-dotnet` + `scip2sourcetrail` |

* **Writer ABI.** External indexers write databases through a small C ABI
  (`src/odin_writer`, ABI v2), with bindings for Odin, Rust and C#.
* **Agents.** The `.claude/skills/sourcetrail` skill queries an index for callers,
  callees, references and members, so coding agents can navigate large code bases
  without reading every file.

Sourcetrail is licensed under the [GNU General Public License Version 3](LICENSE.txt).

## Contents

* [Building](#building)
* [Command line](#command-line)
* [Documentation](#documentation)
* [Acknowledgements](#acknowledgements)

## Building

Clone with submodules and symlinks:

```
git clone https://github.com/5hif7y/sourcetrail.git --recurse-submodules --config core.symlinks=true
```

On Windows, creating symlinks needs Developer Mode (or an elevated shell); without it this
command aborts the checkout. The symlinks are only test data
(`bin/test/data/FileSystemTestSuite`), so there you can drop `--config core.symlinks=true`.

Dependencies come from [vcpkg](https://vcpkg.io/). Only the features you enable are built:

| Profile | What you get | Guide |
|---|---|---|
| Embedded (default) | `sourcetrail_cli` with the Python, Odin, Rust and C# source groups (external indexers) | [BUILD_EMBEDDED.md](BUILD_EMBEDDED.md) |
| Desktop | GUI plus the C/C++ and Java plugins | [BUILD_WINDOWS.md](BUILD_WINDOWS.md) |

```
cmake --preset vcpkg-release
cmake --build ../build/vcpkg-release
```

The C/C++ plugin needs LLVM, which takes hours to build from source the first time. See
[BUILD_WINDOWS.md](BUILD_WINDOWS.md) for reusing an existing LLVM build with `Clang_DIR`.

To skip compiling the dependencies, build on their official releases instead
([BUILD_PREBUILT.md](BUILD_PREBUILT.md)). On Windows, from a *Developer PowerShell for VS*:

```
.\scripts\depsetch-prebuilt.ps1 -Profile desktop
cmake --preset prebuilt-desktop
cmake --build --preset prebuilt-desktop
```

From a fresh clone this took about an hour, most of it downloading Boost from SourceForge and
rebuilding Boost.Locale with ICU; Sourcetrail itself compiles in about 9 minutes.

## Command line

```
sourcetrail_cli [--refresh=all|updated] [--threads=N] [--java-heap=MB] [--python-shallow] project.srctrlprj
```

`--refresh=updated` (the default) reindexes only changed files. Resource limits and
environment variables are described in [BUILD_EMBEDDED.md](BUILD_EMBEDDED.md).

## Documentation

* [User documentation (version 2021.4)](DOCUMENTATION.md)
* [Architecture and indexing flow](docs/Claude-Code/01_arquitectura_y_flujo_de_indexado.md)
* [Writing an indexer](docs/Claude-Code/02_como_escribir_un_indexer.md)
* [Plugin architecture](docs/Claude-Code/21_arquitectura_plugin_cordis_2026-10-18.md)
* [Writer ABI v2](docs/Claude-Code/38_abi_writer_v2_2026-11-08.md),
  [SCIP converter](docs/Claude-Code/39_scip2sourcetrail_2026-11-08.md),
  [Rust and C#](docs/Claude-Code/40_rust_csharp_scip_2026-11-09.md)
* [Changelog](CHANGELOG.md)

The design notes in `docs/Claude-Code` are written in Spanish.

## Acknowledgements

Thanks to the original Sourcetrail developers at **Coati Software**, who created and
open-sourced Sourcetrail ([original changelog](docs/COATI_CHANGELOG.md),
[authors](docs/COATI_AUTHORS.txt)).

This work started from [Peter Most's fork](https://github.com/petermost/Sourcetrail),
which kept Sourcetrail buildable after the original project was archived. Thank you. The
architecture has diverged substantially since then.
