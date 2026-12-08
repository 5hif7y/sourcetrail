# Vendored SourcetrailDB writer core

Source: `sourcetrail-db` v4.db25.p1 (Apache-2.0, see `LICENSE.txt`).
Only the writer core (`core/include`, `core/src`, `version.h.in`) and the
bundled C++ SQLite wrapper (`external/cpp_sqlite`) plus its JSON headers are
included. Tests, examples and bindings are not.

## Local modifications

- `DatabaseStorage::openDatabase(path, fastMode)`: in fast mode it executes
  `PRAGMA synchronous=OFF` on the connection. This is intended for the
  disposable per-thread databases created by the Sourcetrail core, which are
  merged and removed after indexing. The journal mode is left alone: the core
  creates the temp databases in WAL mode and changing it breaks visibility for
  the core's already-open connection.
- `DatabaseStorage::applyFastModePragmas()` additionally disables foreign
  keys, stops WAL autocheckpointing, and sets a 64 MB cache with
  `temp_store=MEMORY`.
- `SourcetrailDBWriter::setFastMode(bool)` forwards the flag to the storage.
- `DatabaseStorage::setSourceLocationDedup(bool)` and
  `SourcetrailDBWriter::setSourceLocationDedup(bool)`: when disabled,
  `addSourceLocation()` skips the indexed lookup and always inserts. Ranges
  shared by different elements are valid but do not need to share a row. The
  default remains `true`; the Odin shim disables it because its indexer emits
  one location per occurrence.
- The Odin writer shim enables fast mode and disables source-location dedup
  for every database it opens.
- `SourcetrailDBWriter::recordReferenceIsAmbiguous` returned `false` after
  recording the ambiguity. It now returns `true` on success, as its header
  documents.
- `DatabaseStorage` stored the definition kind with `INSERT OR IGNORE`, so the
  first kind recorded for a symbol stuck. It now uses `INSERT OR REPLACE`: a
  later `recordSymbolDefinitionKind` overwrites the earlier one, as its header
  documents. This lets a symbol that was first recorded as implicit become
  explicit when its definition is found later.

These changes are deliberately small so the vendored copy can be refreshed
from a newer `sourcetrail-db` release with minimal conflict resolution.

To build against a standalone checkout instead:

```powershell
.\plugins\odin\indexer\build.ps1 -SourcetrailDB <path-to-sourcetrail-db>
# or
cmake -S src/odin_writer -B build/odin_writer -DSOURCETRAILDB_DIR=<path>
```
- `filecontent` was created with `id INTERGER` (a typo upstream) and without a
  primary key; the Sourcetrail core creates `id INTEGER` with `PRIMARY KEY(id)`.
  The table now matches the core (stage 3, doc 49). Each file's content is
  inserted once, after the check that the file is new, so the key never
  conflicts.
