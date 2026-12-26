### Changelog

Design notes for each change are in `docs/Claude-Code` (in Spanish).

#### 2026.12
- Build: two ways to get the dependencies, from source with vcpkg (now a submodule pinned to
  the `vcpkg.json` baseline) or on their official releases (`SOURCETRAIL_DEPS=prebuilt`,
  `scripts/deps/fetch-prebuilt`, presets `prebuilt-*`); the `/MD` LLVM for Windows comes from
  conda-forge and Boost is built from its official sources
- C/C++: LLVM/Clang 22 is the minimum and 23 is accepted (Arch Linux); only the host target of LLVM is linked, plus X86 on
  other hosts for MS-style inline assembly; fixed a lifetime bug in the diagnostics consumer
- Odin: the build compiles the native indexer when an Odin compiler is available; inclusive
  end columns
- External indexers (Python, Odin, Rust, C#): duplicate edges are merged and no occurrences
  are lost, so the counts no longer depend on the thread count; a failing indexer command
  records a fatal error on its file
- Python: clear error when numbat is missing or not 0.1.x; one daemon per interpreter
- Rust and C# (SCIP): integration tests as crates, traits resolved by symbol, C# `#if` and
  interpolated strings, the index's position encoding
- Agents: `synth_cdb.py` and `srctrl-index synth` build a `compile_commands.json` for C/C++
  without a build system
- Repository: `master` is the only branch; Peter Most's later fixes adapted

#### 2026.11
- Writer: C ABI v2 (`sodb_symbol_ex`, signatures, qualifiers, ambiguous references, locals,
  `sodb_last_error`), with bindings for Rust and C#
- Rust and C#: indexing through SCIP (`rust-analyzer`, `scip-dotnet`) and the new
  `scip2sourcetrail` converter; `Rust` and `C#` source groups
- Rust: cache, lock and automatic retry without tests when `rust-analyzer` panics

#### 2026.10
- Build: embedded command-line profile is the default (no Qt, LLVM or Java); desktop is
  opt-in; LLVM is an optional vcpkg feature; unity builds and precompiled headers
- CLI: `--refresh`, `--threads`, `--java-heap`, `--python-shallow`; resource caps for
  embedded machines
- Python: support restored (parallel indexing, per-database daemon, shallow mode)
- Java: fixed indexing that produced no nodes, JVM shutdown hang and source-root explosion
- Odin: new native indexer written in Odin, batched writer
- Plugins: plugin context with reversible effects, C ABI v1 for dynamic plugins, C++ and
  Java as plugins, registries for languages, CLI options, menus, preferences and wizard
  pages, runtime profiles
- GUI: fixed a crash when activating a symbol (destroyed message listener)
- Agents: `sourcetrail` skill to query an index (callers, callees, references, members)
- CI: Linux, Windows and macOS for the plugin core, registries, writer ABI and converter

#### 2026.8
- Core: Qt removed from `src/lib`; new headless CLI and C API (`sourcetrail.dll`)
- Build: hybrid static or shared core (`SOURCETRAIL_SHARED_CORE`)

#### Earlier versions
- Versions up to 2021.4.19 are described in the [Coati changelog](docs/COATI_CHANGELOG.md).
