# Sourcetrail

Sourcetrail is a free, open-source source explorer. It indexes a code base into a SQLite
database (`.srctrldb`) and lets people and tools navigate symbols, references, calls and
inheritance across the whole project.

This tree turns Sourcetrail into a **modular indexing engine**:

* **Headless first.** The default build is a small command-line tool (`sourcetrail_cli`)
  with no Qt, no LLVM and no Java. The desktop GUI is an opt-in profile.
* **Plugins.** Languages and services are plugins over a small core
  (`src/lib/plugin`): reversible registrations, a C ABI for dynamic plugins, and runtime
  profiles.
* **Languages.**

  | Language | Indexer |
  |---|---|
  | C, C++ | Clang/LLVM 22 or 23 plugin (`cxx` feature) |
  | Java | Eclipse JDT through JNI |
  | Python | `SourcetrailPythonIndexer` (jedi, parso, numbat) |
  | Odin | native indexer written in Odin (`plugins/odin/indexer`) |
  | Rust | `rust-analyzer scip` + `scip2sourcetrail` |
  | C# | `scip-dotnet` + `scip2sourcetrail` |

* **Writer ABI.** External indexers write databases through a small C ABI
  (`src/writer`, ABI v2), with bindings for Odin, Rust and C#.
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

The submodules are vcpkg and the language plugins, each in its own repository:
`plugins/odin` ([sourcetrail-plugin-odin](https://github.com/5hif7y/sourcetrail-plugin-odin)),
`plugins/scip` ([sourcetrail-plugin-scip](https://github.com/5hif7y/sourcetrail-plugin-scip), Rust
and C#), `plugins/python` ([sourcetrail-plugin-python](https://github.com/5hif7y/sourcetrail-plugin-python)),
`plugins/cxx` ([sourcetrail-plugin-cxx](https://github.com/5hif7y/sourcetrail-plugin-cxx)) and
`plugins/java` ([sourcetrail-plugin-java](https://github.com/5hif7y/sourcetrail-plugin-java)).
The build needs the plugins; a clone made without `--recurse-submodules` gets them with
`git submodule update --init plugins/odin plugins/scip plugins/python plugins/cxx plugins/java`.

On Windows, creating symlinks needs Developer Mode (or an elevated shell); without it this
command aborts the checkout. The symlinks are only test data
(`bin/test/data/FileSystemTestSuite`), so there you can drop `--config core.symlinks=true`.

There are two profiles and two ways to get the dependencies:

| Profile | What you get |
|---|---|
| Embedded | `sourcetrail_cli` with the Python, Odin, Rust and C# source groups (external indexers) |
| Desktop | the GUI plus the C/C++ and Java plugins |

### Quick: on the official releases of the dependencies

Only Sourcetrail is compiled; Boost, ICU, Qt, LLVM and the rest are downloaded and checked
against the SHA-256 in `deps/prebuilt.json` ([BUILD_PREBUILT.md](BUILD_PREBUILT.md)). On
Windows, from a *Developer PowerShell for VS* (Visual Studio 2022 or 2026 with the C++
workload, CMake, Python 3; the desktop profile also needs JDK 21 and Maven for the Java plugin):

```
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop
cmake --preset prebuilt-desktop
cmake --build --preset prebuilt-desktop
```

On Linux: `scripts/deps/fetch-prebuilt.sh --profile desktop`, then the same two `cmake`
commands. Use `embedded` instead of `desktop` for the CLI alone. The build lands in
`../build/prebuilt-desktop/app`.

From a fresh clone on a 4-core Windows desktop this took 22 to 51 minutes, depending on what
else the machine was running. Most of the difference is Boost, built from source: 8.5 to 31
minutes there, 19 on the Windows CI runner. Sourcetrail itself compiles in 9 to 13 minutes, and
later builds only take those minutes.

### Complete: every dependency from source with vcpkg

vcpkg comes as a submodule (the `--recurse-submodules` of the clone above, or
`git submodule update --init vcpkg`), pinned to the baseline of `vcpkg.json`:

```
cmake --preset vcpkg-release
cmake --build ../build/vcpkg-release
```

`vcpkg-release-desktop` is the desktop profile. The C/C++ plugin needs LLVM, which takes hours to
build from source the first time. See [BUILD_WINDOWS.md](BUILD_WINDOWS.md) and
[BUILD_EMBEDDED.md](BUILD_EMBEDDED.md).

### Python indexer

The Python indexer (and the Python fallback of the Odin indexer) runs on the `python` of the
`PATH` and needs its own packages, at the versions it was tested with:

```
python -m pip install -r plugins/python/indexer/requirements.txt
```

Without them, or with numbat 0.2 or newer, every Python file gets a fatal error that says so.

### Odin indexer

The native Odin indexer (`plugins/odin/indexer`) is an Odin program. On Windows, the prebuilt
profiles fetch the official Odin compiler and the build puts the indexer into
`app/data/odin`. Another build can pass `-DSOURCETRAIL_ODIN_COMPILER=<path to odin.exe>`.
Without it, the CLI uses the Python fallback above. See
[BUILD_PREBUILT.md](BUILD_PREBUILT.md).

### Rust and C# indexers

Rust and C# are indexed through SCIP: `rust-analyzer scip` or `scip-dotnet` writes the index and
`scip2sourcetrail` converts it. That converter is a Rust program built apart from CMake (it needs
cargo) and deployed next to the executables:

```
.\src\scip2sourcetrail\build.ps1 -AppDir ..\build\prebuilt-desktop\app
```

`rust-analyzer` or `scip-dotnet` must be on the `PATH` when indexing.

## Command line

```
sourcetrail_cli [--refresh=all|updated] [--threads=N] [--java-heap=MB] [--python-shallow] project.srctrlprj
```

`--refresh=updated` (the default) reindexes changed files and the files that had errors. The CLI
exits with 0 even when files fail to index: check the error count it prints, or the `error` table
of the database. Resource limits and
environment variables are described in [BUILD_EMBEDDED.md](BUILD_EMBEDDED.md).

## Documentation

* [User documentation](DOCUMENTATION.md): Coati's manual of version 2021.4, from before this
  fork; the build and language sections above replace its installation chapters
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
