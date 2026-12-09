# Building Sourcetrail on Windows

This guide is the **complete** build: vcpkg compiles every dependency from source, which takes
hours the first time when LLVM and Qt are included. To compile only Sourcetrail on the official
releases of its libraries, see [BUILD_PREBUILT.md](BUILD_PREBUILT.md) (the comparison of both
ways is at the end of this guide).

## Prerequisites

1. **Visual Studio 2022 or newer** (2026 is supported) with the "Desktop development with C++"
   workload. Run the commands from a *Developer PowerShell for VS*: the presets use Ninja.
2. **CMake** 3.27 or higher, and **Git**.
3. **Python 3** with the Python indexer's packages (step 5).
4. For the desktop profile (GUI and Java plugin): **JDK 21** (`CMakeLists.txt` requires
   `find_package(Java 21)`) and **Maven**, which builds `java-indexer.jar`.
5. For Rust and C# projects: **Rust** (cargo) to build `scip2sourcetrail`, plus `rust-analyzer`
   or `scip-dotnet` on the `PATH` (step 6).

vcpkg itself comes as a submodule of the repository, pinned to the same commit as the
`builtin-baseline` of `vcpkg.json`.

## Step-by-Step Guide

### 1. Clone the repository with its submodules

```cmd
git clone https://github.com/5hif7y/sourcetrail.git --recurse-submodules
cd sourcetrail
```

A clone made without `--recurse-submodules` gets vcpkg with `git submodule update --init vcpkg`,
and the language plugins (`plugins/odin`, `plugins/scip`, `plugins/python`, `plugins/cxx`,
`plugins/java`, each in its own repository) with
`git submodule update --init plugins/odin plugins/scip plugins/python plugins/cxx plugins/java`.
The vcpkg toolchain bootstraps `vcpkg.exe` by itself on the first configure.

`--config core.symlinks=true` also checks out the symlinks of the test data
(`bin/test/data/FileSystemTestSuite`), but on Windows that needs Developer Mode or an elevated
shell; without it git aborts the whole checkout.

To use another vcpkg checkout instead of the submodule, set `VCPKG_ROOT` and use the
`vcpkg-external-release` (or `vcpkg-external-release-desktop`) preset.

### 2. Configure

The presets build into `../build/<preset>` (next to the repository, not inside it):

```cmd
cmake --preset vcpkg-release           # embedded: the CLI and the external indexers
cmake --preset vcpkg-release-desktop   # desktop: GUI, C/C++ and Java plugins
```

Without presets, pass the toolchain yourself:

```cmd
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="vcpkg/scripts/buildsystems/vcpkg.cmake"
```

**The default is the embedded/headless profile**: CLI only, no Qt GUI, no C++ indexer
and no Java indexer. The configure step installs only the base dependencies (Boost,
ICU, SQLite, tinyxml, nlohmann-json); it does **not** install Qt, LLVM or the JVM.

Dependencies are split into **vcpkg manifest features**:

- `gui` (Qt) is only installed when the GUI is enabled.
- `cxx` (LLVM/Clang) is only installed when the C/C++ indexer is enabled.
- `tests` (Catch2/GoogleTest) is only installed when the unit tests are enabled.

To build the full desktop application (GUI + C++ + Java + tests):

```cmd
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="vcpkg/scripts/buildsystems/vcpkg.cmake" ^
  -DBUILD_GUI=ON ^
  -DBUILD_CXX_LANGUAGE_PACKAGE=ON ^
  -DBUILD_JAVA_LANGUAGE_PACKAGE=ON ^
  -DBUILD_UNIT_TESTS_PACKAGE=ON
```

Other useful options:

| Option | Default | Meaning |
|---|---|---|
| `BUILD_GUI` | `OFF` | Build the Qt GUI (`Sourcetrail.exe`). |
| `BUILD_CXX_LANGUAGE_PACKAGE` | `OFF` | Build the C/C++ indexer (installs LLVM; hours from source). |
| `BUILD_JAVA_LANGUAGE_PACKAGE` | `OFF` | Build the Java indexer (requires JDK 21 and Maven). |
| `BUILD_UNIT_TESTS_PACKAGE` | `OFF` | Build the unit tests (requires `BUILD_GUI=ON`; installs Catch2/GoogleTest). |
| `COPY_SAMPLE_PROJECTS` | `OFF` | Copy the tutorial projects into the app data. |
| `SOURCETRAIL_SHARED_CORE` | `OFF` | Shared core for plugins; forced `ON` when CXX or Java is enabled. |

The `gui` feature keeps Qt out of the dependency tree in embedded builds; the `cxx`
feature keeps LLVM out. This is what makes a fresh embedded configure fast.

#### Using an LLVM from outside the vcpkg tree

Building LLVM through vcpkg takes hours. An LLVM/Clang that is already built can be passed
explicitly, and it then takes precedence over the vcpkg path:

```cmd
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="vcpkg/scripts/buildsystems/vcpkg.cmake" ^
  -DBUILD_CXX_LANGUAGE_PACKAGE=ON ^
  -DLLVM_DIR="[llvm]/share/llvm" -DClang_DIR="[llvm]/lib/cmake/clang"
```

That LLVM must use the dynamic CRT (`/MD`), like the rest of the build; the overlay port in
`vcpkg-overlay-ports/llvm` enforces this with `ONLY_DYNAMIC_CRT`. The official LLVM release
archives for Windows are built with the static CRT (`/MT`). Mixed into this `/MD` build they used
to link and then crash while indexing; `cmake/deps/llvm.cmake` now refuses the combination. They
can still be used for a CLI-only build where everything is `/MT` (`SOURCETRAIL_STATIC_CRT=ON`, see
[BUILD_PREBUILT.md](BUILD_PREBUILT.md)). A package built earlier by the overlay port can be reused from the vcpkg binary cache
(`%LOCALAPPDATA%\vcpkg\archives`) by extracting it; changing the triplet changes the package ABI
and makes vcpkg rebuild LLVM from source.

The C++ indexer runs in a child process: build the `Sourcetrail_indexer` target too, or indexing
reports `0/N source files indexed`.

### 3. Build

```cmd
cmake --build ../build/vcpkg-release
```

(`../build/vcpkg-release-desktop` for the desktop preset; `cmake --build build --config Release
--parallel` for a build directory configured without presets.) The default `ALL` target of the
embedded profile builds only the headless pieces; `--target sourcetrail_cli` builds just the CLI.
The GUI target (`Sourcetrail`) only exists when `BUILD_GUI=ON`, and the language plugins only
exist when their options are enabled.

### 4. Run

With the presets the executables are in `../build/<preset>/app`; with the Visual Studio generator,
in `build/Release/app` (or `build/Debug/app`):

```cmd
..\build\vcpkg-release\app\sourcetrail_cli.exe project.srctrlprj
..\build\vcpkg-release-desktop\app\Sourcetrail.exe
```

### 5. Python indexing

The Python source group (and the Python fallback of the Odin indexer) runs on the `python` of the
`PATH`, which needs `jedi`, `parso` and `numbat` at the pinned versions:

```cmd
python -m pip install -r bin\app\data\python\SourcetrailPythonIndexer\requirements.txt
```

Without them, or with numbat 0.2.x (it writes a column the Sourcetrail database does not have),
every Python file gets a fatal error that says so and gives this command.

The indexer is deployed to `app/data/python/SourcetrailPythonIndexer` and is found
automatically. You can override its location with the `SourcetrailPythonIndexer`
environment variable pointing to the `SourcetrailPythonIndexer` directory.

### 6. Rust and C# (SCIP)

The Rust and C# source groups run `rust-analyzer scip` or `scip-dotnet` and convert the index with
`scip2sourcetrail`, a Rust program that is built apart from CMake and deployed next to the
executables:

```powershell
.\src\scip2sourcetrail\build.ps1 -AppDir ..\build\vcpkg-release\app
```

It needs cargo; `rust-analyzer` (Rust projects) or `scip-dotnet` (C# projects) must be on the
`PATH` when indexing.

## Complete build (vcpkg) or modular build (official releases)

Everything above is the **complete** build: vcpkg compiles Sourcetrail's dependencies from source.
The **modular** build compiles only Sourcetrail, on the official releases of its libraries
(`SOURCETRAIL_DEPS=prebuilt`, `scripts/deps/fetch-prebuilt.ps1`, presets `prebuilt-*`); see
[BUILD_PREBUILT.md](BUILD_PREBUILT.md).

Measured on 2026-12-02 on one machine (Intel i5-7400, 4 cores / 4 threads, VS 2026 / MSVC 14.51,
Ninja, Release), each from an empty build directory. The Boost and disk cells of the prebuilt
path were measured again on 2026-12-03/04, after Boost moved from the binary installer to a
source build:

**Embedded profile** (CLI only):

| | vcpkg, cold binary cache | vcpkg, warm binary cache | prebuilt, first fetch | prebuilt, deps already fetched |
|---|---:|---:|---:|---:|
| Dependencies | 77 ports from source, inside configure | restored from the binary cache, inside configure | Boost from source with b2 508 s (1650 to 1835 s with other processes using half the CPU), Odin compiler 22 s, ICU/SQLite/tinyxml/json < 5 s. The binary installer took 1068 s, plus 411 s to rebuild Boost.Locale with ICU | `fetch-prebuilt.ps1`: all "up to date", ~2 s |
| Configure | 3098 s | 58.5 s | 36.9 s | 9.4 s |
| Build | 125.0 s | 117.1 s | 119.8 s | 119.8 s |
| Disk, dependencies | `vcpkg_installed` 0.94 GB + vcpkg `buildtrees` 7.0 GB | `vcpkg_installed` 0.94 GB | `.deps` 0.7 GB (Odin compiler 0.42 GB, Boost 0.17 GB, ICU 0.09 GB) + 0.22 GB of archives (the binary installer left 2.9 GB of Boost) | same |
| Disk, build directory | 1.3 GB (with `vcpkg_installed`) | 1.3 GB | 0.26 GB | 0.26 GB |
| `app/` | 38 MB (ICU linked statically into the 38.9 MB CLI) | 38 MB | 42 MB (3.0 MB CLI + ICU DLLs) | 42 MB |

**Desktop profile** (GUI, C++ and Java plugins, no unit tests):

| | vcpkg | prebuilt-desktop (official Qt 6.10.3, `/MD` LLVM 22.1.8 from conda-forge) | prebuilt-desktop with `-LlvmDir` (`/MD` LLVM 22.1.2 of the overlay port) | prebuilt-cxx-mt (official LLVM 22.1.8, CLI + indexer `/MT`, no GUI) |
|---|---:|---:|---:|---:|
| Dependencies | not measured: the LLVM 22.1.2 overlay port alone took 10,625 s from source (below); Qt adds more | Qt via aqtinstall 73 s; LLVM: 13 conda-forge packages, 1.15 GB downloaded and unpacked in 150 s | Qt as before; the LLVM is built locally by vcpkg (10,625 s, 11.8 GB installed, mostly `/Z7` debug info in the `.lib` files) | LLVM download 822 MB + unpacking 116 s |
| Configure | | 28.7 s | 24.6 s | 25.6 s |
| Build | | 440.4 s | 475.0 s | 172.3 s |
| Disk, dependencies | | `.deps` + Qt 0.31 GB + LLVM 5.8 GB (most of it executables the CMake exports require) | `.deps` + Qt 0.31 GB + LLVM 11.8 GB | `.deps` + LLVM 3.8 GB |
| Disk, build directory | | 1.4 GB | 1.4 GB | 1.1 GB |
| `app/` | | 236 MB (C++ plugin 52 MB, twice: in `app/` and `app/plugins/`) | 228 MB (C++ plugin 54 MB) | 165 MB (57 MB CLI and 55 MB indexer, each with LLVM linked in) |

The `/MD` LLVM 22.1.2 (`vcpkg-overlay-ports/llvm`, triplet `x64-windows-release`) took 10,625 s
to build, on the same machine while other builds were running. Only LLVM's host target (X86) is
linked and initialized, whatever targets the LLVM was built with (conda-forge: 20, the official
release: 7); on a non-x86 host X86 is added, for MS-style inline assembly (issue #2); linking all of them made the C++ plugin 124 MB and the `/MT` executables 83 and
81 MB. The `prebuilt-desktop` and `prebuilt-cxx-mt` columns are with host-only linking.

The indexes are the same: with Clang 22, `tictactoe_cpp` gives 381 nodes / 819 edges / 0 errors
with `prebuilt-desktop` (conda-forge 22.1.8 and overlay port 22.1.2, both `/MD`) and
`prebuilt-cxx-mt` (official 22.1.8 `/MT`), with identical nodes, edges and locations; `sqlite` gives 22,802 / 103,938 with `/MT`; `tutorial-py`
gives 103 / 177 / 0 with vcpkg and `prebuilt-embedded` (394 before the duplicate edges of the external indexers were merged, doc 46). Compared with Clang 21 (384 / 822), the
project's own symbols are identical; only Clang's builtin headers differ (see doc 43 §9).

## Coding Standards

The project uses `.clang-format` and `.clang-tidy` to enforce coding standards. Ensure you have the Clang tools installed (often included with Visual Studio C++ workloads) or configure your IDE to respect these files when formatting C++ code.
