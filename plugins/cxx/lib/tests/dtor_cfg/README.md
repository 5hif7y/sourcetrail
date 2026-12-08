# Destructor CFG regression (`68a38eca`)

`CxxAstVisitorComponentIndexer::recordNonTrivialDestructorCalls` builds a Clang CFG of
every function to record implicit destructor calls. For a destructor,
`CFGBuilder::addImplicitDtorsForDestructor` calls `hasTrivialDestructor()` on every base,
virtual base and member class, and that reads the class's `DefinitionData`. A class that
is only forward declared (for example because its header was not found) has none, and
the indexer crashed with an access violation. `68a38eca` skips the CFG of invalid
functions and of destructors whose class has a base or a member of an undefined class
(`hasDefinedBasesAndMembers`).

These fixtures need a build with `BUILD_CXX_LANGUAGE_PACKAGE=ON` (LLVM), which the CI does
not have, so they run by hand:

```powershell
.\plugins\cxx\lib\tests\dtor_cfg\run.ps1 -Cli <build>\Release\app\sourcetrail_cli.exe
```

| Fixture | What it covers |
|---|---|
| `holder_missing_member.cpp` | The repro of the commit: `struct Missing; struct Holder { Missing member; ~Holder(){} };` |
| `derived_missing_base.cpp` | A forward-declared base class |
| `virtual_base_missing_member.cpp` | A class with a virtual base (so `vbases()` is not empty) and a forward-declared member |
| `array_missing_member.cpp` | An array of a forward-declared class (the CFG strips array types) |
| `template_instantiated_missing.cpp` | `Box<Missing>`: the member's type comes from a template argument, and the destructor is instantiated by `delete` |
| `control_valid.cpp` | Valid code: `Holder::~Holder -> Item::~Item` and `Box<Item>::~Box -> Item::~Item` must still be recorded, and an uninstantiated template with a dependent member must not be skipped or crash |

`check.py` passes when the six files are indexed, each invalid fixture reports its compile
error, nothing reports a crash, and the two destructor calls of the control are there.
