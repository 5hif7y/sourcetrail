# Building on official prebuilt releases (`SOURCETRAIL_DEPS=prebuilt`)

There are two ways to get Sourcetrail's third-party libraries:

| | Complete build (`vcpkg`, default) | Modular build (`prebuilt`) |
|---|---|---|
| What is compiled | Sourcetrail **and** every dependency, from source, by vcpkg | Sourcetrail only, on the **official releases** of its libraries |
| Dependency versions | the vcpkg ports (`vcpkg.json`, overlay port for LLVM) | pinned in `deps/prebuilt.json` with URL and SHA-256 (the `/MD` LLVM for Windows comes from conda-forge, see §3) |
| Presets | `vcpkg-*` | `prebuilt-embedded`, `prebuilt-desktop`, `prebuilt-cxx-mt` (Windows) |
| First build | hours when LLVM and Qt are built (minutes with a warm binary cache) | minutes: download, unpack, compile Sourcetrail |

Both paths end in the same CMake targets (`cmake/deps/*.cmake`), so the rest of the build
does not know which one was used. Measured times are in `BUILD_WINDOWS.md` and
`BUILD_EMBEDDED.md`.

## 1. Fetch the dependencies

```powershell
.\scripts\deps\fetch-prebuilt.ps1                   # embedded: Boost, ICU, SQLite, tinyxml, nlohmann-json, Odin
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop  # adds Qt and the /MD LLVM (conda-forge)
.\scripts\deps\fetch-prebuilt.ps1 -Profile cxx-mt   # embedded + the official /MT LLVM (prebuilt-cxx-mt)
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop -Tests  # also googletest and Catch2 (unit tests)
```

```bash
scripts/deps/fetch-prebuilt.sh                      # Linux x64
scripts/deps/fetch-prebuilt.sh --profile desktop
```

The script downloads into `.deps/_downloads`, checks every archive against the SHA-256 in
`deps/prebuilt.json`, unpacks into `.deps/<platform>/<name>` and writes `.deps/deps.cmake`,
which the configure step includes. A package that is already unpacked from the same URL
and hash is skipped, so running it again is cheap. `-Only qt,llvm` (`--only`) restricts a
run to some packages. `-Tests` adds googletest and Catch2, built from their official source
releases into `.deps`, for `-DBUILD_UNIT_TESTS_PACKAGE=ON` (section 2).

Requirements: CMake (also used to unpack), curl, Python 3 (aqtinstall for Qt; JSON on
Linux), and on Windows Visual Studio 2022 or 2026 with the C++ workload, from a *Developer
PowerShell for VS* (Boost is compiled with the newest installed MSVC).
The desktop profile also needs **JDK 21** (`find_package(Java 21)`) and **Maven** for the Java
plugin; Rust and C# projects need `scip2sourcetrail` (see `BUILD_WINDOWS.md`, step 6).

### What comes from where

| Dependency | Windows | Linux |
|---|---|---|
| Boost 1.92.0 | official source release (`boost-1.92.0-b2-nodocs.tar.xz` from GitHub, 52 MB) built with b2: date_time, filesystem, locale, program_options, system; static, `/MD` (also `/MT` with `-Profile cxx-mt`) | official source release built with b2 (same libraries) |
| Boost.Locale | built by b2 with the ICU and WinAPI backends, against the official ICU (see below) | built with ICU by b2 |
| ICU 78.3 | official `icu4c-78.3-Win64-MSVC2022.zip` (DLLs, copied next to the executables) | official `icu4c-78.3-Ubuntu22.04-x64.tgz` |
| SQLite 3.53.4 | official amalgamation, compiled in the tree | same |
| tinyxml 2.6.2 | official sources, compiled in the tree with `TIXML_USE_STL` | same |
| nlohmann-json 3.12.0 | official single header | same |
| Qt 6.10.3 | official Qt repository through aqtinstall 3.3.0 (`qtbase`, `qtsvg`, `qtimageformats`) | same, `linux_gcc_64` |
| LLVM 22.1.8, profile `desktop` | `llvm-md`: the **conda-forge** build of the same release (**/MD**), 13 `.conda` packages (`clangdev`, `llvmdev`, `clang-22`, ...), see §3 | official `LLVM-22.1.8-Linux-X64.tar.xz` |
| LLVM 22.1.8, profile `cxx-mt` | official `clang+llvm-22.1.8-x86_64-pc-windows-msvc.tar.xz` (**/MT**) | - |
| Odin dev-2026-10 | official `odin-windows-amd64-dev-2026-10.zip`, only to build the native Odin indexer (see below) | - |

Notes:

- **Boost.** Boost publishes MSVC binaries, but their Boost.Locale has only the WinAPI
  backend, and Sourcetrail uses ICU boundary analysis (`utilityString.cpp`). So the script
  builds the five libraries from the official sources with b2 (`cxxstd=17`, required by the
  ICU 78 headers) and checks that Boost.Locale references ICU. It unpacks and builds in a
  short directory under `%TEMP%`, because b2's object paths would pass Windows'
  260-character limit under a deep checkout. Then robocopy moves `boost/` (headers) and
  `lib/` (libraries and CMake packages) into `.deps`: 181 MB. From an empty `.deps`, Boost
  is the longest step of the fetch: 1151 s on the Windows CI runner (1074 s of it in b2);
  on a 4-core i5-7400, 8.5 minutes, or 27 to 31 with other processes using half the CPU.
  The binary installer it replaces took about 37 minutes on that desktop (18 to download
  244 MB from SourceForge, 7.5 to install and 19 to rebuild Boost.Locale with ICU, doc 45)
  and left 2.9 GB in `.deps`. Those times are for `/MD` and `/MT`. Since 2026-12-07 only
  `-Profile cxx-mt` builds the `/MT` libraries; `/MD` alone took 1314 s instead of 1835 s on
  the same loaded machine. On the CI's Windows runner the saving is smaller, 1087 s against
  1151 s. A Boost built for both CRTs also serves the other profiles.
- **Odin.** The native Odin indexer (`plugins/odin/indexer`) is an Odin program, so building it
  needs the Odin compiler. Every Windows profile fetches the official release that the CI
  uses, and `deps.cmake` sets `SOURCETRAIL_ODIN_COMPILER`. The build then compiles the
  SourcetrailDB writer DLL (`src/writer`) and the indexer, and puts both into
  `app/data/odin` (`plugins/odin/cmake/indexer.cmake`). Without it the CLI falls back to the Python
  Odin indexer, which needs Python with the packages of `SourcetrailPythonIndexer/requirements.txt`.
  Outside the prebuilt profiles, pass `-DSOURCETRAIL_ODIN_COMPILER=<path to odin.exe>`. On
  Linux the native indexer is not built yet (it links the writer's import library).
- **Qt version.** The vcpkg port is at 6.11.2, but aqtinstall 3.3.0 (the newest release)
  cannot read the repository layout of Qt 6.11 yet, so the manifest pins 6.10.3, which
  satisfies the `>= 6.8.3` requirement.
- **LLVM version.** The C++ indexer needs Clang 22 or 23 (`cmake/deps/llvm.cmake` accepts
  22.1 <= LLVM < 24); the manifest lists 22.1.8. It may list several LLVM versions per
  platform: the one marked `"default": true` is used unless `-LlvmVersion`
  (`--llvm-version`) names another.
- **Qt checksums.** aqtinstall verifies every archive against the SHA-256 published by the
  Qt repository; the manifest has no hash of its own for Qt.

## 2. Configure and build

```powershell
cmake --preset prebuilt-embedded
cmake --build --preset prebuilt-embedded
```

Run them from a *Developer PowerShell for VS* (the presets use Ninja). Without presets:

```powershell
cmake -S . -B build -DSOURCETRAIL_DEPS=prebuilt
cmake --build build --config Release --parallel
```

`SOURCETRAIL_DEPS=prebuilt` refuses the vcpkg toolchain file, and fails with a hint if
`.deps/deps.cmake` is missing.

**Unit tests** (`src/test`, `src/test_aidkit`) need the GUI build, googletest and Catch2:

```powershell
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop -Tests
cmake --preset prebuilt-desktop -DBUILD_UNIT_TESTS_PACKAGE=ON
cmake --build --preset prebuilt-desktop
ctest --test-dir ../build/prebuilt-desktop --output-on-failure
```

The test data in `bin/test/data` has symbolic links: clone with Developer Mode on and
`core.symlinks=true`, or the file system tests fail. The `prebuilt-desktop` CI job runs them
on Windows.

## 3. The C++ indexer and LLVM's CRT on Windows

The official LLVM release for Windows is built with the **static** MSVC runtime (`/MT`). The
rest of Sourcetrail, Qt and the JVM bridge use the dynamic one (`/MD`). Mixing them in one
process links, but crashes at run time. Worse, the official `LLVMConfig.cmake` sets
`CMAKE_MSVC_RUNTIME_LIBRARY` to `MultiThreaded` in the caller's scope, which silently turned
every later target into `/MT`. `cmake/deps/llvm.cmake` now restores the build's own setting,
and stops with an error when an `/MT` LLVM meets an `/MD` build.

There are two ways to get the C++ indexer on Windows:

1. **`prebuilt-cxx-mt`: CLI and indexer, `/MT`, on the official LLVM.**
   `SOURCETRAIL_STATIC_CRT=ON` builds `sourcetrail_cli` and `sourcetrail_indexer` as
   self-contained `/MT` executables. The C++ plugin is linked in and registered directly,
   instead of being loaded as a DLL. Boost uses its `-mt-s` libraries, and ICU stays a DLL,
   because its API is C and it has its own allocator. Qt and the Java plugin are `/MD`, so
   this mode refuses `BUILD_GUI`, `BUILD_JAVA_LANGUAGE_PACKAGE` and the unit tests.

   ```powershell
   .\scripts\deps\fetch-prebuilt.ps1 -Profile cxx-mt
   cmake --preset prebuilt-cxx-mt
   cmake --build --preset prebuilt-cxx-mt
   ```

   This gives the same index as the `/MD` vcpkg build: for `tictactoe_cpp` the two
   databases are identical in nodes, edges and locations (see doc 43).

2. **`prebuilt-desktop`: GUI with the C++ indexer, on an `/MD` LLVM from conda-forge.**
   The GUI process loads the C++ plugin, so it needs an LLVM built with `/MD`. The LLVM
   project does not publish one, but [conda-forge](https://conda-forge.org) builds the same
   22.1.8 sources with MSVC and `/MD` (its `llvmdev`/`clangdev` feedstocks). The desktop
   profile downloads those packages (`llvm-md` in the manifest), checks each against its
   SHA-256 and unpacks them into one prefix, as conda would; no conda installation is
   needed.

   ```powershell
   .\scripts\deps\fetch-prebuilt.ps1 -Profile desktop
   cmake --preset prebuilt-desktop
   cmake --build --preset prebuilt-desktop
   ```

   - The libraries are static, so the plugin links LLVM in. Only `zlib.dll` and `zstd.dll`
     come along; `deps.cmake` lists them (`SOURCETRAIL_LLVM_RUNTIME_DLLS`) and the build
     copies them next to the executables, like the ICU DLLs.
   - About 1.15 GB of downloads and 5.8 GB unpacked. Most of it is executables (`clang`,
     `clang-tools`, `llvm-tools`) that Sourcetrail never runs: LLVM's and Clang's CMake
     packages refuse to load when the files of their exported targets are missing.
   - Verified: the destructor fixture passes, `tictactoe_cpp` gives the same index as the
     official `/MT` LLVM, and the GUI starts (doc 43 §10).

   Another `/MD` LLVM can replace it with `-LlvmDir`, for example the package of the vcpkg
   overlay port (`vcpkg_installed\x64-windows-release`, about 12 GB because vcpkg compiles
   release with `/Z7`):

   ```powershell
   .\scripts\deps\fetch-prebuilt.ps1 -Profile desktop -LlvmDir D:\path\to\x64-windows-release
   ```

   Both LLVMs can stay unpacked side by side: `deps.cmake` points at the one of the profile
   of the last run (`desktop`: `llvm-md`, `cxx-mt`: `llvm`).

LLVM also exports the absolute path of `diaguids.lib` on its own build machine
(`LLVMDebugInfoPDB`). `llvm.cmake` replaces it with the DIA SDK of the local Visual Studio.

On Linux there is no CRT split: `prebuilt-desktop` uses the official LLVM directly.

## 4. Running

The executables are in `../build/<preset>/app`, next to the repository. With `prebuilt`, the ICU DLLs are copied next
to them. For the GUI, `windeployqt` (from the official Qt) copies the Qt DLLs and plugins.

## 5. Troubleshooting

| Symptom | Cause |
|---|---|
| `No suitable build variant has been found` for a Boost library | The compiler tag differs from the libraries (`vc145` against `vc143`). `deps.cmake` sets `Boost_COMPILER` from the name of the libraries in `.deps/windows-x64/boost/lib`; rerun the fetch script. |
| `'bootstrap.bat' is not recognized` while building Boost | `NoDefaultCurrentDirectoryInExePath` is set. The script clears it for b2; if you run b2 yourself, clear it first. |
| b2 says `icu : no` | ICU 75+ headers need C++17 (`cxxstd=17`). The script passes it. |
| `diaguids.lib ... missing` | The DIA SDK is not installed with Visual Studio, or the build does not run in a *Developer PowerShell for VS* (the conda-forge LLVM points at `$VSINSTALLDIR/DIA SDK`). |
| The configure step finds `c++.exe` from MinGW or Strawberry Perl | The shell has no Visual Studio environment and another compiler is in `PATH`. Configure from a *Developer PowerShell for VS*. |
| `The LLVM in ... uses the static CRT (/MT)` | `deps.cmake` points at the official `/MT` LLVM (last run with `-Profile cxx-mt`) and you configured the GUI or Java. Rerun `fetch-prebuilt.ps1 -Profile desktop`. |
| `SOURCETRAIL_STATIC_CRT=ON builds /MT executables, but the LLVM ... uses /MD` | The reverse: rerun `fetch-prebuilt.ps1 -Profile cxx-mt` before `prebuilt-cxx-mt`. |
| `sourcetrail_cxx_plugin.dll` fails to load, or the indexer exits at once | `zlib.dll`/`zstd.dll` are missing next to the executable. They are copied by the build from `SOURCETRAIL_LLVM_RUNTIME_DLLS`; reconfigure after fetching. |

## 6. vcpkg baseline and LTO

The complete build is pinned with `builtin-baseline` in `vcpkg.json` (vcpkg `469a0504`, the
commit the CI also checks out), so vcpkg and prebuilt resolve the same library versions.

Link-time optimization (`CMAKE_INTERPROCEDURAL_OPTIMIZATION`) is not enabled. With MSVC it
breaks the shared core: `WINDOWS_EXPORT_ALL_SYMBOLS` generates the export list from the
object files (`cmake -E __create_def`), which cannot read `/GL` objects ("unrecognized file
format").
