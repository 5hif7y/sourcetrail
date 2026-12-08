# Sourcetrail plugin: C/C++

The C/C++ language plugin of [Sourcetrail](https://github.com/5hif7y/sourcetrail).
Sourcetrail checks it out as the submodule `plugins/cxx`.

## Contents

| Path | What |
|---|---|
| `settings/` | `sourcetrail_plugin_cxx`: the settings of the C/C++ source groups (empty C and C++ projects, compilation databases, Code::Blocks), the detectors of the system header and framework search paths, and the manifest `cxx-settings` (`makeCxxSettingsPluginManifest`). It registers the settings factories and the path prefillers with the core through reversible effects. Every Sourcetrail program loads it, also where the indexer is disabled (the embedded profile), to read and write C/C++ projects. |
| `lib/` | `Sourcetrail_lib_cxx`: the indexer, on Clang/LLVM, and its source group factory module. It is the plugin `cxx` (`sourcetrail_cxx_plugin`, loaded from `app/plugins`), or is linked into `sourcetrail_cli` and `sourcetrail_indexer` when Sourcetrail is built with the static CRT (`SOURCETRAIL_STATIC_CRT`). |
| `lib/tests/` | `dtor_cfg` and `inline_asm`, regression fixtures that run the indexer through `sourcetrail_cli`. |

## Building

The plugin builds inside a Sourcetrail checkout; Sourcetrail's `CMakeLists.txt`
adds it with `add_subdirectory(plugins/cxx)`. The indexer (`lib/`) is built
only with `BUILD_CXX_LANGUAGE_PACKAGE` and needs Clang/LLVM, which Sourcetrail
finds first (`cmake/deps/llvm.cmake`; see its `BUILD_WINDOWS.md` and
`BUILD_PREBUILT.md`).

With the shared core (the desktop build), `sourcetrail_plugin_cxx` is a shared
library next to it (`sourcetrail_cxx_settings`): the core, the indexer plugin
and the GUI wizard pages use the same copy of the settings classes.

## Tests and CI

The Sourcetrail repository's CI builds the plugin and runs its unit tests (the
C++ parser suites of `Sourcetrail_test`) and the `dtor_cfg` and `inline_asm`
fixtures with the core it belongs to.

## License

GPL-3.0, like Sourcetrail.
