# Building on official prebuilt releases (`SOURCETRAIL_DEPS=prebuilt`)

There are two ways to get Sourcetrail's third-party libraries:

| | Complete build (`vcpkg`, default) | Modular build (`prebuilt`) |
|---|---|---|
| What is compiled | Sourcetrail **and** every dependency, from source, by vcpkg | Sourcetrail only, on the **official releases** of its libraries |
| Dependency versions | the vcpkg ports (`vcpkg.json`, overlay port for LLVM) | pinned in `deps/prebuilt.json` with URL and SHA-256 |
| Presets | `vcpkg-*` | `prebuilt-embedded`, `prebuilt-desktop`, `prebuilt-cxx-mt` (Windows) |
| First build | hours when LLVM and Qt are built (minutes with a warm binary cache) | minutes: download, unpack, compile Sourcetrail |

Both paths end in the same CMake targets (`cmake/deps/*.cmake`), so the rest of the build
does not know which one was used. Measured times are in `BUILD_WINDOWS.md` and
`BUILD_EMBEDDED.md`.

## 1. Fetch the dependencies

```powershell
.\scripts\deps\fetch-prebuilt.ps1                   # embedded: Boost, ICU, SQLite, tinyxml, nlohmann-json
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop  # adds Qt and LLVM
```

```bash
scripts/deps/fetch-prebuilt.sh                      # Linux x64
scripts/deps/fetch-prebuilt.sh --profile desktop
```

The script downloads into `.deps/_downloads`, checks every archive against the SHA-256 in
`deps/prebuilt.json`, unpacks into `.deps/<platform>/<name>` and writes `.deps/deps.cmake`,
which the configure step includes. A package that is already unpacked from the same URL
and hash is skipped, so running it again is cheap. `-Only qt,llvm` (`--only`) restricts a
run to some packages.

Requirements: CMake (also used to unpack), curl, Python 3 (aqtinstall for Qt; JSON on
Linux), and on Windows Visual Studio 2022 or 2026 with the C++ workload.

### What comes from where

| Dependency | Windows | Linux |
|---|---|---|
| Boost 1.92.0 | official MSVC binaries (`boost_1_92_0-msvc-14.3-64.exe`), linked statically | official source release built with b2 (date_time, filesystem, locale, program_options, system) |
| Boost.Locale | **rebuilt** with b2 from the sources of the same installer, against the official ICU (see below) | built with ICU by b2 |
| ICU 78.3 | official `icu4c-78.3-Win64-MSVC2022.zip` (DLLs, copied next to the executables) | official `icu4c-78.3-Ubuntu22.04-x64.tgz` |
| SQLite 3.53.4 | official amalgamation, compiled in the tree | same |
| tinyxml 2.6.2 | official sources, compiled in the tree with `TIXML_USE_STL` | same |
| nlohmann-json 3.12.0 | official single header | same |
| Qt 6.10.3 | official Qt repository through aqtinstall 3.3.0 (`qtbase`, `qtsvg`, `qtimageformats`) | same, `linux_gcc_64` |
| LLVM 22.1.8 (default) | official `clang+llvm-22.1.8-x86_64-pc-windows-msvc.tar.xz` (**/MT**) | official `LLVM-22.1.8-Linux-X64.tar.xz` |

Notes:

- **Boost.Locale.** The official Windows binaries build Boost.Locale with the WinAPI backend
  only. Sourcetrail uses ICU boundary analysis (`utilityString.cpp`), so the script rebuilds
  that one library with b2 (`cxxstd=17`, required by the ICU 78 headers) and checks that the
  result references ICU. This takes a few minutes and is the only Boost code compiled.
- **Qt version.** The vcpkg port is at 6.11.2, but aqtinstall 3.3.0 (the newest release)
  cannot read the repository layout of Qt 6.11 yet, so the manifest pins 6.10.3, which
  satisfies the `>= 6.8.3` requirement.
- **LLVM version.** The manifest may list several LLVM versions per platform; the one
  marked `"default": true` is used unless `-LlvmVersion` (`--llvm-version`) names another.
  The C++ indexer targets Clang 22 (`cmake/deps/llvm.cmake` accepts 22.1 <= LLVM < 23); the
  21.1.8 entries are kept for comparison only.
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

## 3. The C++ indexer and LLVM's CRT on Windows

The official LLVM release for Windows is built with the **static** MSVC runtime (`/MT`). The
rest of Sourcetrail, Qt and the JVM bridge use the dynamic one (`/MD`). Mixing them in one
process links, but crashes at run time. Worse, the official `LLVMConfig.cmake` sets
`CMAKE_MSVC_RUNTIME_LIBRARY` to `MultiThreaded` in the caller's scope, which silently turned
every later target into `/MT`. `cmake/deps/llvm.cmake` now restores the build's own setting,
and stops with an error when an `/MT` LLVM meets an `/MD` build.

There are two ways to get the C++ indexer:

1. **`prebuilt-cxx-mt`: CLI and indexer, `/MT`, on the official LLVM.**
   `SOURCETRAIL_STATIC_CRT=ON` builds `sourcetrail_cli` and `sourcetrail_indexer` as
   self-contained `/MT` executables. The C++ plugin is linked in and registered directly,
   instead of being loaded as a DLL. Boost uses its `-mt-s` libraries, and ICU stays a DLL,
   because its API is C and it has its own allocator. Qt and the Java plugin are `/MD`, so
   this mode refuses `BUILD_GUI`, `BUILD_JAVA_LANGUAGE_PACKAGE` and the unit tests.

   ```powershell
   .\scripts\deps\fetch-prebuilt.ps1 -Profile desktop -Only icu,boost,sqlite,tinyxml,nlohmann-json,llvm
   cmake --preset prebuilt-cxx-mt
   cmake --build --preset prebuilt-cxx-mt
   ```

   This gives the same index as the `/MD` vcpkg build: for `tictactoe_cpp` the two
   databases are identical in nodes, edges and locations (see doc 43).

2. **GUI with the C++ indexer: an `/MD` LLVM.** The GUI process needs the C++ plugin in
   process, so it needs an LLVM built with `/MD`. That is what the vcpkg overlay port
   builds. Pass such a tree to the fetch script, and it replaces the official LLVM in
   `deps.cmake`:

   ```powershell
   .\scripts\deps\fetch-prebuilt.ps1 -Profile desktop -LlvmDir D:\path\to\llvm-md
   cmake --preset prebuilt-desktop
   cmake --build --preset prebuilt-desktop
   ```

   This was verified with the overlay port's LLVM 22.1.2 (`x64-windows-release`): the GUI
   builds with the C++ indexer and the destructor fixture passes. vcpkg compiles release
   with `/Z7`, so that installed tree is about 12 GB, most of it debug info in the `.lib`
   files.

   An `/MD` LLVM is not published by the LLVM project. The fork can publish its vcpkg
   package (`vcpkg export llvm`) as a release asset. That would be a release *of the fork*,
   not an official one, and it has not been published yet.

LLVM also exports the absolute path of `diaguids.lib` on its own build machine
(`LLVMDebugInfoPDB`). `llvm.cmake` replaces it with the DIA SDK of the local Visual Studio.

On Linux there is no CRT split: `prebuilt-desktop` uses the official LLVM directly.

## 4. Running

The executables are in `build/<preset>/app`. With `prebuilt`, the ICU DLLs are copied next
to them. For the GUI, `windeployqt` (from the official Qt) copies the Qt DLLs and plugins.

## 5. Troubleshooting

| Symptom | Cause |
|---|---|
| `No suitable build variant has been found` for a Boost library | The compiler tag differs from the binaries (`vc145` against `vc143`). `deps.cmake` sets `Boost_COMPILER` from the `lib64-msvc-14.x` directory; rerun the fetch script. |
| `'bootstrap.bat' is not recognized` while rebuilding Boost.Locale | `NoDefaultCurrentDirectoryInExePath` is set. The script clears it for b2; if you run b2 yourself, clear it first. |
| b2 says `icu : no` | ICU 75+ headers need C++17 (`cxxstd=17`). The script passes it. |
| `diaguids.lib ... missing` | The DIA SDK is not installed with Visual Studio. |
| `The LLVM in ... uses the static CRT (/MT)` | You configured the GUI or Java with the official Windows LLVM. Use `prebuilt-cxx-mt`, or `-LlvmDir` with an `/MD` LLVM. |

## 6. vcpkg baseline and LTO

The complete build is pinned with `builtin-baseline` in `vcpkg.json` (vcpkg `469a0504`, the
commit the CI also checks out), so vcpkg and prebuilt resolve the same library versions.

Link-time optimization (`CMAKE_INTERPROCEDURAL_OPTIMIZATION`) is not enabled. With MSVC it
breaks the shared core: `WINDOWS_EXPORT_ALL_SYMBOLS` generates the export list from the
object files (`cmake -E __create_def`), which cannot read `/GL` objects ("unrecognized file
format").
