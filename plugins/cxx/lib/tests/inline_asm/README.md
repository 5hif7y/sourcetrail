# Inline assembly (issue #2)

The C++ indexer runs only Clang's front end, and links and initializes only the LLVM
targets it needs (`cmake/deps/llvm.cmake`, `CxxParser::initializeLLVM()`):

- **GNU-style** `asm` statements: Clang checks the constraints with `clang::TargetInfo`
  (in `clangBasic`) and does not parse the assembly text, so no LLVM target is needed,
  for any `--target`.
- **MS-style** `__asm { }` blocks: Clang parses them with LLVM's MC layer, and supports
  them only for x86 (i386 and x86_64, both the X86 target). So the indexer links the
  host's target plus X86. Without X86, an ARM64 machine could not index x86 code with
  such blocks.

Each case is a project with one source file and the source group's cross-compilation
target options:

| Case | `--target` | Expected |
|---|---|---|
| `ms-x86_64-windows` | `x86_64-pc-windows-msvc` | indexed, no error |
| `ms-i686-windows` | `i686-pc-windows-msvc` | indexed, no error |
| `ms-x86_64-linux` | `x86_64-unknown-linux-gnu`, `-fasm-blocks` | indexed, no error |
| `gnu-x86_64-linux` | `x86_64-unknown-linux-gnu` | indexed, no error |
| `gnu-aarch64-linux` | `aarch64-unknown-linux-gnu` | indexed, no error |
| `gnu-riscv64-linux` | `riscv64-unknown-linux-gnu` | indexed, no error |
| `ms-aarch64-windows` | `aarch64-pc-windows-msvc`, `-fasm-blocks` | Clang's own error: unsupported architecture for MS-style inline assembly |

Run it with a `sourcetrail_cli` built with `BUILD_CXX_LANGUAGE_PACKAGE=ON`:

```
python3 plugins/cxx/lib/tests/inline_asm/run.py <build>/app/sourcetrail_cli
```

The CI job `cxx-inline-asm` runs it on `ubuntu-24.04-arm` and `ubuntu-24.04`, with
LLVM 22 from apt.llvm.org.
