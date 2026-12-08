# 48. Pendientes del doc 47 y unit tests en CI (07–08/12)

`master` pasó de `465de4df` a `d56f3cc5` por fast-forward. Entraron las ramas
`docs/auditoria-2026-12-04` y `fix/newcomer-blockers`, con 18 commits. El usuario aprobó el merge
el 07/12 ("hagamos todos los pendientes que mencionas, incluyendo opcionales"). El CI de `d56f3cc5`
dio 29/29 en verde. `prebuilt-desktop` es un job nuevo y corre los 784 unit tests: 779 pasan y
5 se saltan a propósito.

## 1. Estado al volver (07/12)

- **Nuestro fork.** No cambió desde el 04/12: `master` seguía en `465de4df`.
- **petermost.** Agregó `6f419a46`, que arregla el stylesheet de `QToolBar`. Se adoptó como
  `22a8996a`, con autor Peter Most.

## 2. vcpkg y CI

- **Submódulo vcpkg.** `e02dd41d` lo fija en el `builtin-baseline` `469a0504`.
  `lukka/run-vcpkg@v11` detecta el submódulo e ignora `vcpkgGitCommitId`, así que `root-ctest`
  hace el checkout con `submodules: true` (`e65d9c75`).
- **Clone nuevo por SSH con el submódulo** (`D:\RE-estudiar\Sourcetrail\_fresh3`). El build
  `vcpkg-release` funciona.
- **`.gitmodules`.** Queda con la URL https, que es la que sirve a cualquiera. Para clonar por
  SSH se pasa `insteadOf` en el mismo comando, sin tocar la configuración global:

  ```
  git -c url.git@github.com:.insteadOf=https://github.com/ clone --recurse-submodules git@github.com:5hif7y/sourcetrail.git
  ```

## 3. Build prebuilt (`c9fe5cab`)

- **Boost con `/MT` sólo en el perfil `cxx-mt`.** Los otros perfiles compilan sólo `/MD`, y el
  sello `crt=` dice qué CRTs tiene el Boost de `.deps`. Una compilación para los dos CRTs sirve
  también para los demás perfiles.

  | Dónde | Sólo `/MD` | `/MD` y `/MT` |
  |---|---:|---:|
  | Esta máquina, cargada | 1.314 s | 1.835 s |
  | Runner Windows del CI | 1.087 s | 1.151 s |

- **`fetch-prebuilt.ps1 -Tests`.** Agrega googletest 1.17.0 y Catch2 3.8.1, compilados desde
  sus releases oficiales con un tipo nuevo, `cmake-source`.
- **Error de PowerShell 5.1.** Con `2>&1` y `ErrorActionPreference=Stop`, las líneas INFO que
  `aqt` y `cmake` escriben en stderr cortaban el script. Ahora se capturan con `Continue`.
- **Job de CI `prebuilt-desktop`.** Corre en Windows:
  - JDK 21 y `core.symlinks=true`;
  - fetch con `-Tests`;
  - GUI con C/C++ y Java;
  - unit tests y `ctest`.
- **Fetch medido de desktop con `-Tests`.**

  | Dónde | Total | Boost | Catch2 | googletest | LLVM `/MD` | Qt |
  |---|---:|---:|---:|---:|---:|---:|
  | CI | 1.258 s | 1.087 s | 59 s | 31 s | 35 s | 31 s |
  | Local, con Boost en caché | 228 s | — | — | — | — | — |

## 4. Unit tests: por qué no compilaban ni corrían

Ningún build compilaba los unit tests desde la división en plugins (F1–F5). Upstream tampoco los
corre en su CI. Estos son los problemas que aparecieron, en el orden en que salieron:

| Problema | Arreglo |
|---|---|
| Con MSVC 14.52 (VS 18, el del CI), `lib_cxx` no compila en C++23: el `unique_ptr` constexpr instancia el destructor de `clang::DiagnosticConsumer`, que está incompleto (C2027 en el PCH, `Diagnostic.h:344`). | `lib_cxx` compila como C++20 (`CXX_STANDARD 20`). |
| Los tests usan `CxxParser` y `CxxTypeName`, que están en la DLL del plugin C/C++ y no se exportaban. | Se exportan sólo esas dos clases con `SOURCETRAIL_CXX_EXPORT`. `WINDOWS_EXPORT_ALL_SYMBOLS` da LNK1106 (tabla de exports demasiado grande), y una copia estática del plugin da LNK2005. |
| Los tests no linkeaban la GUI ni los plugins. Faltaba `AidKit_qt` en `AidKit_test`. | Ahora los linkean. CMake rechaza `BUILD_UNIT_TESTS_PACKAGE` sin las opciones desktop. |
| Los ejecutables de test salían con 0xc0000135: faltaban el core, los plugins, Qt, ICU y zlib. | Se agregaron `deploySourcetrailCore` y `sourcetrailDeployRuntimeDlls`, y el discovery pasó a `PRE_TEST`. |
| Crash en los tests de storage: el destructor implícito de `SqliteIndexStorage` se generaba en el exe y finalizaba las sentencias con la copia de SQLite del exe, que nunca se inicializó. Es una llamada a un puntero nulo (el mutex de `sqlite3GlobalConfig`). | Los destructores de `SqliteIndexStorage`, `SqliteBookmarkStorage` y `PersistentStorage` pasan al `.cpp`, dentro del core (`56e5d1fe`). |
| `FilePath` normalizaba con `lexically_normal`, agregado en el desacople de Qt (commit WIP `5f735e9e`, 18/10, sin motivo escrito): `include/` daba `include/.` y `:/dir` daba `:dir`. | La normalización se conserva, pero respeta la barra final y los nombres de recursos Qt (`936b11e0`). tictactoe sigue en 381/819/0 y odin-sample en 32/42/0. |
| Los tests de Java usaban la Application que crea un test anterior en el mismo proceso, pero ctest corre cada test en su propio proceso. Además, crear la Application recarga los settings y pierde la ruta de Java. | Cada test de Java prepara su entorno, y los tests de Application no dejan instancias vivas (`9040a309`). |
| "message queue dispatching within message handling" (marcado `// FAIL` en upstream): la cola está vacía mientras se maneja el primer mensaje. | El test espera el resultado, con un límite de 2 s. |

Hay fallas que sólo aparecen en esta máquina:

- **Gradle.** El JDK local es el 25, que Gradle 8.14.2 no soporta. Con JDK 21, en CI, pasan.
- **Paralelo.** `ctest -j 2` hace chocar los tests que comparten archivos SQLite. El CI corre en
  serie.
- **Symlinks.** El Developer Mode está apagado, así que `bin/test/data` no se puede enlazar con
  symlink. Para la prueba local se usó un junction, sin commitearlo.
- **tutorial-py.** Al Python local le falta `jedi`, así que el gate da 20/0/1. No tiene que ver
  con estos cambios.

Los tests escriben la ruta de Java en el `ApplicationSettings.xml` real del usuario
(`%LOCALAPPDATA%\Sourcetrail`). Upstream hace lo mismo y quedó como está.

## 5. Lo que sigue

Etapas 3 a 6 del plan, sin cambios respecto del doc 47 §3. Después, el code-indexer del
prototipo de Mirai (`5hif7y/mirai`, rama `feat/code-indexer`, `da525bc4`) como plugin del Mirai
actual.
