# Embedded / low-resource profile

Sourcetrail builds a headless CLI by default: no Qt GUI, no LLVM/C++ indexer and no
Java indexer. The desktop application is opt-in.

## Build

```cmd
cmake -B build-embedded -S . ^
  -DCMAKE_TOOLCHAIN_FILE="[path_to_vcpkg]/scripts/buildsystems/vcpkg.cmake"
cmake --build build-embedded --config Release --parallel
```

The configure installs only the base dependencies (Boost, ICU, SQLite, tinyxml,
nlohmann-json); the `gui`, `cxx` and `tests` vcpkg features are off. The result is a
small CLI linked against a static core (no `Sourcetrail_lib.dll` in the default profile).

The embedded profile is size-oriented by default (`SOURCETRAIL_EMBEDDED=ON`: MSVC
`/O1`, GCC/Clang `-Os` + section GC). Pass `-DSOURCETRAIL_EMBEDDED=OFF` for the
speed-oriented `/O2`/`-O3` build; the `*-desktop` presets (`vcpkg-release-desktop`, `prebuilt-desktop`) do this.

To add a language plugin without the GUI:

```cmd
# Java (JNI + JDT)
cmake -B build-embedded -S . -DBUILD_JAVA_LANGUAGE_PACKAGE=ON ...
# C++ (LLVM; large)
cmake -B build-embedded -S . -DBUILD_CXX_LANGUAGE_PACKAGE=ON ...
```

Both force `SOURCETRAIL_SHARED_CORE=ON`, because the plugins are DLLs.

### Without vcpkg: official prebuilt releases

The same profile builds on the official releases of Boost, ICU, SQLite, tinyxml and
nlohmann-json instead of compiling them with vcpkg (details in
[BUILD_PREBUILT.md](BUILD_PREBUILT.md)):

```powershell
.\scripts\deps\fetch-prebuilt.ps1        # Linux: scripts/deps/fetch-prebuilt.sh
cmake --preset prebuilt-embedded
cmake --build --preset prebuilt-embedded
```

Measured on 2026-12-02, from an empty build directory. The Boost, disk and CI cells of the
prebuilt path are from 2026-12-03/04, after Boost moved to a source build:

| | vcpkg, cold cache | vcpkg, warm cache | prebuilt, first fetch | prebuilt, fetched |
|---|---:|---:|---:|---:|
| Windows, dependencies | in configure (77 ports) | in configure | Boost from source 508 s (1650 to 1835 s with half the CPU busy), Odin 22 s, the rest < 5 s | ~2 s |
| Windows, configure | 3098 s | 58.5 s | 36.9 s | 9.4 s |
| Windows, build | 125.0 s | 117.1 s | 119.8 s | 119.8 s |
| Windows, disk for dependencies | 0.94 GB installed + 7.0 GB `buildtrees` | 0.94 GB | 0.7 GB `.deps` + 0.22 GB archives | same |
| Windows CI (`windows-latest`), fetch / configure / build | | | 1159 s (Boost 1151 s) / 12 s / 125 s | 14 s cache restore + 1 s / 25 s / 123 s |
| Linux CI (`ubuntu-latest`), fetch / configure / build | | | 133 s / 2 s / 92 s | 5 s cache restore + 0 s / 3 s / 98 s |

Windows: Intel i5-7400 (4 cores / 4 threads), VS 2026, Ninja. The CI rows are the `prebuilt-embedded` job, first with an
empty `.deps` cache, then with the cache it saved. Both systems build Boost from its official source release: about 2 minutes on the Linux
runner and 19 on the Windows one. The CLI indexes `tutorial-py` to 103 / 177 / 0 with both paths (394 edges before the duplicates of the external indexers were merged, doc 46).

## Resource controls

| Environment variable | Default | Meaning |
|---|---|---|
| `SOURCETRAIL_INDEXER_THREADS` | `min(cores, 2)` headless | Number of indexing workers. |
| `SOURCETRAIL_JAVA_HEAP` | 25% of RAM, 256..2048 MB | JVM `-Xmx` in MB (accepts `512` or `512m`). |
| `SOURCETRAIL_PYTHON_SHALLOW` | off | Use the parso shallow indexer (less precise, lighter). |
| `SOURCETRAIL_FTS` | `0` in CLI, on in GUI | Build the in-memory full-text search index. |
| `SOURCETRAIL_PYTHON_DAEMON` | on | Keep a Python daemon per database (client + warm imports). Set `0` for one process per file. |
| `SOURCETRAIL_PYTHON_DAEMON_IDLE` | 60 | Seconds before an idle daemon exits. |
| `SOURCETRAIL_PYTHON_DAEMON_DEBUG` | off | Log daemon/client connection details to stderr. |

The CLI exposes the same controls:

```cmd
sourcetrail_cli.exe --refresh=updated --threads=1 --java-heap=512 --python-shallow project.srctrlprj
```

`--refresh=updated` (default) indexes only changed/incomplete files; use
`--refresh=all` for a full rebuild. The first run on an empty database is a full index.

## Data deployment

Only `fallback`, `license`, `python`, `odin` (when the native Odin indexer was built) and (when enabled) `java` are copied. Color schemes,
fonts, syntax rules, the GUI templates and the tutorial projects are not copied. Set
`-DCOPY_SAMPLE_PROJECTS=ON` if you want the tutorials in the app data.

## Cross-compiling for ARM64 Linux

The repository ships `vcpkg-triplets/arm64-linux-embedded.cmake` (static libraries,
release only) and `cmake/toolchains/aarch64-linux-gnu.cmake`. Install the GNU ARM64
cross compiler in the build host, then:

```cmd
cmake -B build-arm64 -S . ^
  -DCMAKE_TOOLCHAIN_FILE="[path_to_vcpkg]/scripts/buildsystems/vcpkg.cmake" ^
  -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE="cmake/toolchains/aarch64-linux-gnu.cmake" ^
  -DVCPKG_TARGET_TRIPLET=arm64-linux-embedded ^
  -DVCPKG_OVERLAY_TRIPLETS="vcpkg-triplets"
cmake --build build-arm64 --config Release --target sourcetrail_cli --parallel
```

The target still needs a Python runtime with `jedi`, `parso` and `numbat` for Python
indexing. For very small images, pre-index on a desktop and ship the `.srctrldb`, or use
`SOURCETRAIL_PYTHON_SHALLOW=1` (parso only).

## Notes

- The Python indexer needs `jedi`, `parso` and `numbat` in the `python` environment used
  to run it. Install the pinned versions from
  `bin/app/data/python/SourcetrailPythonIndexer/requirements.txt` (numbat 0.2.x is not
  compatible).
- The C++ indexer needs LLVM and is only recommended on larger machines.
- The Java indexer needs a JDK; its heap is capped automatically.
