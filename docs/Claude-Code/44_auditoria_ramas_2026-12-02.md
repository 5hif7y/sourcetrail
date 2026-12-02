# 44. Auditoría de ramas para integrar en `modernized` (02/12)

Base: `origin/modernized` `8e551dd3`. Se trajeron todas las ramas remotas (`git fetch --prune`)
y se compararon contenido y parches (`git cherry`), no sólo hashes. La integración de prueba
está en la rama `integration/2026-12-02`.

## 1. Inventario

| Rama | Adelante / atrás de `modernized` | Estado | Acción |
|---|---|---|---|
| `feat/ABI-writer-v2`, `feat/SCIP2Sourcetrail`, `feat/SCIP-Rust-CSharp` | 0 / ~2.800 | ya mergeadas (noviembre) | borrar |
| `feat/petermost-sync` | 0 / 1 | mergeada en `8e551dd3` | borrar |
| `fix/skill-wsl-paths` | 0 / 13 | mergeada | borrar |
| `master` | 0 / 14 | fast-forward posible a `modernized` | **requiere permiso** |
| `fix/scip-writer-dll` → `fix/scip-test-crates` → `fix/scip-trait-symbol` → `fix/scip-csharp-text` → `fix/scip-position-encoding` | 1, 2, 3, 4, 5 / 0 | pila lineal: cada una contiene a la anterior | **merge** de la punta (`fix/scip-position-encoding`); borrar las 5 |
| `fix/odin-end-col` | 5 / 0 | independiente | **merge** |
| `audit/cxx-dtor-cfg` | 1 / 0 | ya está mergeada dentro de `feat/build-prebuilt-rebased` | entra con esa; borrar |
| `feat/build-prebuilt-rebased` | 36 / 0 | etapa 2 completa (incluye Clang 22) | **merge** |
| `feat/build-prebuilt` | 20 / 9 | los 20 commits son equivalentes en parche a los de `-rebased` (`git cherry`: todos `-`) | obsoleta; borrar |
| `docs/etapa1-pendientes` | 5 / 0 | doc 42 + un reporte externo | **cherry-pick** de los 4 commits del doc 42, **sin** `aac80ae9` |

No quedan commits de petermost sin decidir: los 17 posteriores a `1d5fa2bf` están adoptados
(sync y etapa 2), descartados (`4b58233d`, LTO: rompe `bindexplib` con `/GL`), sin aplicación
(README y release) o asignados a la etapa 3 (`1293f80f`, `d98db3cc`). No hay commits nuevos
en `petermost/master`.

## 2. Merge o cherry-pick

- **Merge (`--no-ff`)** para las ramas de feature con historia propia y verificada: conserva
  los commits tal como se probaron (gates de las etapas 1 y 2) y deja visible cada etapa.
- **Cherry-pick** sólo para `docs/etapa1-pendientes`, porque su primer commit (`aac80ae9`)
  agrega `docs/Claude-Code/reportes-externos/odin-matrix_inverse_generic.md`. La regla del
  usuario es que los reportes sobre proyectos externos quedan locales, y el repo es
  **público**: mergear la rama lo publicaría en `modernized`. El reporte se movió a
  `D:\RE-estudiar\Sourcetrail\reportes-externos\` (fuera de git) y el doc 42 §6 apunta ahí.
  **Sigue visible en la rama remota `docs/etapa1-pendientes`**; borrarla lo saca de la vista
  (un fork o un clon previo pueden tenerlo).
- **`cada5be9`** (dueño de `DiagnosticOptions`) no necesita cherry-pick aparte: entra con
  `feat/build-prebuilt-rebased`. Sólo haría falta cherry-pickearlo solo si se decidiera
  **no** mergear la etapa 2 todavía, porque el bug está en `modernized` y compila igual con
  Clang 21.

## 3. Conflictos

Ninguno textual. Archivos tocados por más de una rama:

- `src/lib_cxx/tests/dtor_cfg/*`: idénticos (misma rama `audit/cxx-dtor-cfg`).
- `.github/workflows/cmake-multi-platform.yml`: `fix/odin-end-col` agrega el job
  `odin-indexer` y la etapa 2 agrega `prebuilt-embedded` y mueve el `vcpkgGitCommitId` a
  `469a0504`. Git los combina sin conflicto y el resultado se revisó a mano.

## 4. Consecuencias de mergear la etapa 2

- **Clang 22.1 pasa a ser el mínimo** (`cmake/deps/llvm.cmake:31`, `CLANG_MIN_VERSION 22.1`;
  `clang/Driver/Options.h` pasa a `clang/Options/Options.h`). El LLVM 21 `/MD` de
  `D:\RE-estudiar\llvm-md` deja de servir para `modernized`; hace falta el LLVM 22.1.2 `/MD`
  del overlay port (etapa 2) o el release oficial 22.1.8 `/MT` con `SOURCETRAIL_STATIC_CRT`.
- **Conteos de referencia nuevos** (Clang 22): tictactoe 381/819/0 (el proyecto da idéntico;
  cambian sólo headers builtin), sqlite con los mismos conteos y 16 nodos renombrados
  (`size_t` → `__size_t`). Los gates de la etapa 3 tienen que usar estos números.
- **`builtin-baseline` `469a0504`** en `vcpkg.json` y CI, con overlay de `boost-locale`
  (`d34b34b6`) por CMake 4.5.
- `lib_gui` usa `Q_SIGNALS`/`Q_SLOTS`/`Q_EMIT` (98 archivos, `QT_NO_KEYWORDS`).

## 5. Estado del CI

Antes de integrar, `modernized` fallaba en dos jobs:

- `scip2sourcetrail (windows-latest)`: no encontraba la DLL del writer con el layout nuevo
  de Cargo. Lo arregla `fix/scip-writer-dll`.
- `root-ctest (macos-latest)`: `boost-locale` no configura con CMake 4.5 (`source_group`).
  Lo arregla el overlay `d34b34b6` de la etapa 2. (La etapa 2 vio el mismo error en Ubuntu
  y Windows tras mover el baseline.)

Ninguna rama sola tenía el CI en verde porque cada una arreglaba sólo uno de los dos.
Resultado de `integration/2026-12-02`: ver §6.

## 6. Resultado de la integración

Run `46932629459` sobre `f804fb30`: **24/24 jobs en verde**, la primera vez desde el 02/12
que el CI completo pasa. Incluye `odin-indexer`, `prebuilt-embedded` (Ubuntu y Windows),
`scip2sourcetrail` en los tres sistemas y `root-ctest` en los tres.

Los gates locales de cada rama ya estaban medidos por sus sesiones: el fixture `dtor_cfg`
PASS y tictactoe 381/819/0 con Clang 22 (`/MD` 22.1.2 y `/MT` 22.1.8; doc 43), `cargo test`
de `scip2sourcetrail` y `run_tests.ps1` de Odin (doc 42). La integración no toca código
fuera de lo que cada rama ya probó: no hubo conflictos ni resoluciones manuales.

## 7. Orden propuesto

1. `git merge --ff-only integration/2026-12-02` en `modernized` (mismo contenido que los
   merges de §1, ya probado en CI) y push.
2. Borrar las ramas remotas mergeadas u obsoletas de §1 (`feat/build-prebuilt` incluida,
   y `docs/etapa1-pendientes` por el reporte).
3. Con permiso del usuario: adelantar `master` a `modernized`.

## 8. Auditoría final antes de borrar y ejecución (02/12)

Antes de borrar se verificó rama por rama que no quedara nada sólo en ella:

- **Ya mergeadas** (`feat/ABI-writer-v2`, `feat/SCIP2Sourcetrail`, `feat/SCIP-Rust-CSharp`,
  `feat/petermost-sync`, `fix/skill-wsl-paths`): ningún commit fuera de `modernized`
  (`git cherry` sin `+`). Tienen 25 archivos que hoy no existen, y los 25 los sacó a
  propósito la etapa 0: 24 la limpieza `1a55100c` (movidos a `docs/historico/` o a
  `bindings/python/examples/`, o borrados por basura o por Graphify) y `.github/FUNDING.yml`
  el README nuevo `ba7c702f`. No se perdió ningún feature.
- **Pila `fix/scip-*`, `fix/odin-end-col` y `audit/cxx-dtor-cfg`**: son ancestros de la
  integración.
- **`feat/build-prebuilt`**: sus 20 commits son equivalentes en parche a los de `-rebased`.
- **`feat/build-prebuilt-rebased`**: sumó `3ceead87` (sólo doc 43) después del CI; se
  mergeó otra vez en la integración. Sin cambios de código respecto del run en verde.
- **`docs/etapa1-pendientes`**: los 4 commits del doc 42 están (cherry-pick). Lo único que
  falta es `aac80ae9`, el reporte de Odin, que queda fuera a propósito; la copia local en
  `D:\RE-estudiar\Sourcetrail\reportes-externos\` es idéntica byte a byte.

Ejecución: `modernized` avanzó por fast-forward a la integración y se borraron las ramas
remotas de arriba y `integration/2026-12-02`. Quedan `master` (pendiente de permiso) y
`modernized`.
