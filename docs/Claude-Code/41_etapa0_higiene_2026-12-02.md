# Etapa 0: higiene del fork (ramas, README, dependencias de Python)

**Fecha:** 2026-12-02
**Rama:** `modernized`
**Plan:** etapa 0 del plan "Sourcetrail como CLI para agentes, todo como plugin, build dual
y pendientes de noviembre".

## Resumen

- Las ramas y copias propias no tienen features sin mergear. La única excepción era un
  parche que vivía solo en el `site-packages` de Python. Ese parche resultó innecesario,
  pero reveló que la versión actual de numbat deja a Python sin datos, y eso se arregló
  fijando versiones.
- **Upstream petermost** tiene 17 commits posteriores a nuestra base que nunca entraron
  (Clang 22, un arreglo del crash de listeners, refresco más rápido, menos recompilaciones
  de vcpkg) y una rama NumbatUI que se aparta del plan. La clasificación está en §6.
- Dentro de `modernized` hay restos que se apartan del plan: reglas de Graphify, la
  reescritura en Rust/Tauri (`alternativa/`), docs de agosto con errores y archivos basura
  (§6.3).
- `fix/skill-wsl-paths` está mergeada en `modernized`, que además ahora contiene la
  historia de `master`.
- El README, el CHANGELOG y AUTHORS describen este fork y agradecen a Coati Software y al
  fork de petermost. Se borró `.github/FUNDING.yml`.

## 1. Inventario de ramas

Remoto `git@github.com:5hif7y/sourcetrail.git`, revisado con `git ls-remote` el 02/12:

| Rama | Punta | Commits fuera de `modernized` (antes) | Estado |
|---|---|---|---|
| `modernized` | `03e8bd3a` → ahora el merge de esta etapa | — | rama de trabajo |
| `master` | `cda82d8a` | 2.764, todos de historia | ya estaba pusheado. El clon local tenía un refspec que solo traía `modernized`, por eso `origin/master` aparecía viejo (`221ff03f`) |
| `feat/ABI-writer-v2` | `70fd11f1` | 0 | mergeada |
| `feat/SCIP2Sourcetrail` | `e7df2619` | 0 | mergeada |
| `feat/SCIP-Rust-CSharp` | `1e103d4e` | 0 | mergeada |
| `fix/skill-wsl-paths` | `580aa012` | 1 (más la historia de `master`) | **mergeada en esta etapa** |

**Sobre `master`.** Sus 2.764 commits "de más" son la historia de upstream (CoatiSoftware,
el `028bf31c` del 28/04) más `fd5eb2bf` y el merge `cda82d8a`. `git diff modernized master`
estaba vacío: el árbol es idéntico y no se pierde código. El merge de
`fix/skill-wsl-paths` trae esa historia a `modernized`, así que el próximo merge de
`modernized` en `master` es directo.

**Refspec.** El clon `_work/modernized` tenía `fetch = +refs/heads/modernized:…` y nada
más. Se agregó `+refs/heads/*:refs/remotes/origin/*` para que el estado de todas las ramas
remotas sea visible.

## 2. Copias y repos fuera del fork

| Ubicación | Estado | Conclusión |
|---|---|---|
| `D:\RE-estudiar\Sourcetrail\_audit\fork` | clon completo, `master` = `028bf31c`, `modernized` = `ef54801a` (viejos) | sin trabajo propio: solo referencias viejas |
| `C:\…\Antigravity-DEV\refactorizacion-sourcetrail\sourcetrail` | `master` = `028bf31c`, limpio | el `minimal_indexer/` y el `main.cpp` del 28/04 los reemplazaron `src/cli` y `sourcetrail_cli`. Obsoleto |
| `C:\…\Antigravity-DEV\Sourcetrail-profundo\neo-sourcetrail` | `20ffe0b`, 1.968 cambios sin commitear | es la copia original de Antigravity (jul–sep) |
| `D:\RE-estudiar\Sourcetrail\Sourcetrail-profundo\neo-sourcetrail` | `eae59f6` (después de la purga), 1.602 cambios sin commitear | es la copia auditada en octubre, desde la que se portó |
| `SourcetrailPythonIndexer` (en las dos copias) | cambios sin commitear | ver §3 |

**Cómo se comparó.** Por archivos, no por hashes. Se listaron `src`, `cmake`, `docs`,
`bindings`, `qa_tests`, `java_indexer`, `scripts`, `vcpkg-overlay-ports`, `vcpkg-triplets`,
`bin/app/user/projects`, `BUILD_*.md`, `CMakeLists.txt`, `CMakePresets.json` y `vcpkg.json`
de cada copia, y se compararon con `modernized`.

- Sacando los artefactos (`.srctrldb`/`.srctrlbm`/`.srctrlprj` temporales, `java_indexer/target`
  y las bases de `qa_tests/fixtures`), **ningún archivo de las dos copias falta en
  `modernized`**.
- Tampoco falta en la copia de `D:` ningún archivo de la copia de `C:`.
- Los archivos que difieren entre `C:` y `D:` son la evolución de octubre: plugins,
  `LanguageRegistry`, Odin, CLI.

**Indexador Python.** `indexer.py`, `run.py`, `sourcetraildb.py` y `requirements.txt` de la
copia de `D:` coinciden con `bin/app/data/python/SourcetrailPythonIndexer` de `modernized`,
salvo por los finales de línea (`diff --strip-trailing-cr` vacío). Lo único que no estaba
en ningún repo era lo de §3.

## 3. El parche de numbat que solo existía en `site-packages`

**Qué era.** En agosto (sesión de Antigravity `8eb94fbf`, paso 10142) se editó a mano
`numbat/dao.py` en el `site-packages` de Python 3.11 (`out[0]` → `out[0][:3]`, tres lugares
de `NodeDAO`), porque la tabla `node` tenía columnas extra. No estaba en ningún repo.

**Medición del 02/12.** `sourcetrail_cli` de `_build-md`, `tutorial-py`, `--refresh=all
--threads=1`:

| Entorno de Python | Resultado |
|---|---|
| global 3.11, numbat 0.1.0 **con** el parche | 103 nodos / 394 aristas / 0 errores |
| venv 3.11, numbat 0.1.0 **sin** parche, jedi 0.20.0, parso 0.8.7 | 103 / 394 / 0 |
| venv 3.11, **numbat 0.2.7** (lo que instala `pip install numbat` hoy) | **0 / 0 / 0**, con "table node has no column named hover_display", y la CLI sale con 0 |

**Conclusiones.**

- El parche ya no hace falta, porque el esquema v25 actual tiene `node` con 3 columnas.
- La guía `pip install jedi parso numbat` daba un Python que no indexa nada.
- El `requirements.txt` empaquetado fijaba `jedi==0.17.2` y `parso==0.7.0`, pero el código
  usa la API de jedi 0.20, y además `pyinstaller==3.6`, que no instala en 3.11.

**Arreglo** (`a05acba2`): `requirements.txt` pasa a `parso==0.8.7`, `jedi==0.20.0` y
`numbat==0.1.0`, con un comentario. `BUILD_WINDOWS.md` y `BUILD_EMBEDDED.md` instalan desde
ese archivo. Se verificó en un venv nuevo que `pip install -r` instala exactamente esas
versiones, las mismas que dieron 103/394/0.

**Pendiente** (etapas 3 y 4):

- la CLI tiene que salir con error cuando un indexador falla (hoy sale con 0);
- el shim `sourcetraildb.py` debería soportar numbat 0.2.x o no depender de él.

## 4. README y créditos (`ba7c702f`)

- **README:** describe este fork (CLI headless por defecto, plugins, lenguajes, writer ABI,
  skill para agentes, builds). Se quitó la sección "Sponsoring", la lista de binarios y el
  changelog de petermost. Al final quedó un agradecimiento breve a Coati Software y al fork
  de Peter Most como punto de partida.
- **`CHANGELOG.md`:** el changelog propio de 2026.8 a 2026.11. Las versiones anteriores
  remiten al changelog de Coati (`docs/COATI_CHANGELOG.md`).
- **`AUTHORS.txt`:** mantenedor `@5hif7y`. Se conservan los autores y agradecimientos de
  Coati, más una línea sobre el fork de origen.
- **`.github/FUNDING.yml` (`github: petermost`):** borrado.
- **Sin tocar, a propósito:**
  - `LICENSE.txt`;
  - `DOCUMENTATION.md`, el manual de usuario 2021.4 de Coati;
  - el comentario de `CMakeLists.txt:206`, que cita un issue técnico de petermost.

## 5. Movido a otra etapa

- **`builtin-baseline` en `vcpkg.json`.** `docs/DEPENDENCIES_COMPARISON.md:4` dice que está
  fijado, pero no lo está. Agregarlo ahora rompería el vcpkg local (`D:\RE-estudiar\vcpkg`
  es un clon shallow de 1 commit, sin `2475cc33`). Lo resuelve la etapa 2 (build dual),
  junto con la prueba del build completo.

## 6. Auditoría de ramas, upstreams y contenido frente al plan

Los §1 y §2 sólo comparan punteros y archivos. Esta sección revisa **commit por commit**
lo que hay fuera de `modernized`, en el fork y en sus upstreams, y lo que hay **dentro**
de `modernized` que se aparta del plan.

### 6.1 El fork `5hif7y/sourcetrail`

- **Ramas remotas:** `master`, `modernized`, `feat/ABI-writer-v2`, `feat/SCIP2Sourcetrail`,
  `feat/SCIP-Rust-CSharp` y `fix/skill-wsl-paths`. Todas están contenidas en `modernized`
  después del merge de esta etapa.
- **Lo demás:** no hay tags, releases ni forks.
- **PR abierto:** `5hif7y/sourcetrail#1` (`fix/skill-wsl-paths` → `master`), que se cierra
  con el próximo merge de `modernized` en `master`.
- **Commits de `master` fuera de `modernized`** (antes del merge), agrupados por autor:
  - unos 2.760 de **CoatiSoftware y colaboradores**, de 2014 a 2021-11-22. Son la base de
    petermost y por lo tanto de `modernized`: la importación `107a5f1f` tiene como padre a
    `028bf31c`, que está sobre esa historia;
  - `028bf31c` (abril, Antigravity): `minimal_indexer/` y un `src/indexer/main.cpp` que
    indexa un `.srctrlprj` sin IPC. **Obsoleto**: `src/cli` (`sourcetrail_cli`) hace lo
    mismo y más. Lo que planeaba (progreso por socket, GUI que lanza la CLI) lo retoman
    `ProgressSink` y `IndexerTransport` de la etapa 3;
  - `fd5eb2bf`, `221ff03f` y `cda82d8a`: normalización y merges, sin código propio.

### 6.2 Upstream petermost (`petermost/Sourcetrail`)

La base de `modernized` es `1d5fa2bf` (petermost, 2026-06-30), según el clon de
Antigravity `modernized-sourcetrail`. Desde entonces petermost/master tiene **17 commits**,
y ninguno está en `modernized`. Clon de consulta: `D:\RE-estudiar\Sourcetrail\_study\petermost`.

| Commit | Qué hace | Clasificación | Etapa |
|---|---|---|---|
| `a250b9c6` | `MessageListenerBase`: `getType`/`handleMessageBase` dejan de ser puras (evita el purecall en `unregisterListener`) | **adoptar**: complementa nuestro `eca6b558` (mismo crash, otra defensa) | 0/1 |
| `f3eca942` | "Updated files" más rápido (`SourceGroup.cpp`: comparar `getPath()`) | **adoptar** (refresco incremental de la CLI) | 3 |
| `aec5f6c7` | `RefreshInfoGenerator::didFileChange` simplificado (−33 líneas) | **adoptar** junto con el anterior | 3 |
| `6ea217cf` | logging apagado por defecto | **adoptar**: una CLI para agentes no debe escribir logs sin pedirlo | 3/4 |
| `2db0bf3a` | `CompilationDatabase` genérica en vez de `JSONCompilationDatabase` | **adoptar** (trivial, `lib_cxx`) | 1 |
| `361d9f83` | corrige `checkVersionRange` (expansión de variables en CMake) | **adoptar** | 2 |
| `5dab2613` | `VCPKG_INSTALL_OPTIONS=--x-abi-tools-use-exact-versions` para evitar recompilaciones de vcpkg | **adoptar**: es exactamente el objetivo de la etapa 2 | 2 |
| `4b58233d` | LTO con `CMAKE_INTERPROCEDURAL_OPTIMIZATION` | **evaluar**. En agosto `/GL` rompió `bindexplib` (ver `python_integration_log.md`); medirlo en la etapa 2 | 2 |
| `d23da3b7`, `0d474c27` | rangos de versiones de dependencias y submódulo vcpkg | **evaluar** con las versiones del modo prebuilt | 2 |
| `fd51e620` | macros `Q_SIGNALS`/`Q_SLOTS` en `lib_gui` (prepara TBB y Clang 22) | **adoptar** (sólo GUI, sin riesgo) | 2/6 |
| `1293f80f` | `getType()` devuelve `std::type_info` (bus de mensajes) | **evaluar** en la etapa 3: toca el bus que se vuelve servicio | 3 |
| `d98db3cc` | `MessageRefresh` usa `RefreshMode` | **evaluar** en la etapa 3 | 3 |
| `5d632a1d`, `50ae8027` | **LLVM/Clang 22.1.2** (overlay port y cambios en `CxxAstVisitor*`, `CxxSpecifierNameResolver`, `CxxTypeNameResolver`) | **decisión del usuario**: hoy el plan fija LLVM 21.x. Además `50ae8027` reescribe `CxxAstVisitorComponentIndexer.cpp`, el mismo archivo de `68a38eca` | 1/2 |
| `aecf68be`, `1c540216` | README y release 2026.10 de petermost | **no aplica** | — |

Ramas de petermost:

- `Clang-22-WIP`: ya está mergeada en su master.
- `numbat-changes`: 21 commits de 2024 que traen **NumbatUI** de quarkslab (74 archivos,
  +1.809 líneas). Extiende el esquema con colores de nodos y aristas, `hover_display`
  (texto de hover propio), tipos de nodo propios, carga lateral de archivos y comandos
  propios.
  - Por eso numbat 0.2.x escribe `hover_display`: apunta a ese esquema y no al v25 (ver §3).
  - **Se aparta del plan.** Es extensión de esquema y GUI, no indexado. Si algún día
    interesa "metadatos propios para agentes", el lugar es un plugin de storage (etapa 3),
    no este fork.
  - Lo que sí conviene de ahí es la causa del bug: el shim de Python tiene que hablar con
    el writer ABI v2 (etapa 3), no depender del esquema de numbat.

**CoatiSoftware/Sourcetrail** está archivado. Su último commit (2021-11-22) ya está en la
base.

### 6.3 Contenido de `modernized` que se aparta del plan

| Ruta | Qué es | Propuesta |
|---|---|---|
| `.agents/rules/graphify.md`, `.agents/workflows/graphify.md` | reglas de Antigravity para usar Graphify | **quitar**: Graphify queda en desuso; la regla equivalente es la skill `sourcetrail` |
| `alternativa/01–05` | reescritura hipotética en Rust/Tauri/tree-sitter (07/08) | **se aparta del plan** (seguimos en C++ modular). Mover a `docs/historico/` |
| `rehacer/01–05` | plan de reestructuración de agosto, fases 1–4 | ya lo superaron el doc 21 y el plan actual. Mover a `docs/historico/` |
| `docs/Gemini-Claude-mixed/`, `docs/PHASE6_*.md`, `docs/API.md`, `docs/CLI_TEST_RESULTS.md`, `docs/DEPENDENCIES_COMPARISON.md` | docs de la sesión de Antigravity | mover a `docs/historico/` con una fe de erratas: el `builtin-baseline` que nunca se fijó, LLVM "irreconciliable" (refutado), numbat "de petermost" (es de quarkslab) |
| `tutorial_search.txt` | salida de grep en UTF-16, 70 KB | **borrar** (basura) |
| `my_test.srctrlprj` | proyecto vacío (`<version>0</version>`) | **borrar** (basura) |
| `test_api.py` (raíz), `python_test_project/` | pruebas sueltas de la C-API de la Fase 5 | mover a `bindings/python/examples/` o reemplazar por los tests de la CLI (etapa 4) |
| `qa_tests/qa_cli_test.py` | QA de la CLI de agosto | se conserva y se integra con los tests de la etapa 4 |
| `projects/`, `archive/projects/` | `.srctrlprj` para indexar el propio Sourcetrail (de petermost) | **se conservan**: son la base para "Sourcetrail se indexa a sí mismo" (etapa 6, reemplazo de Graphify) |
| `bindings/python/sourcetrail.py` + `src/lib_api` | C-API mínima (init, load, contadores) | se conservan. La etapa 3 la monta sobre el `Bootstrap` único y la etapa 4 la expone vía CLI |

No hay binarios ni bases `.srctrldb` rastreados. Los únicos `.jar` son datos de test de
upstream.

### 6.4 Decisiones y lo aplicado

Decisiones del usuario sobre el §6:

- adaptar los commits "adoptar" de petermost a nuestra arquitectura;
- subir a LLVM/Clang 22 en la etapa 2;
- mover lo histórico y borrar la basura. Hecho en `1a55100c`; ver `docs/historico/README.md`.

**Rama `feat/petermost-sync`.** Lleva un commit por commit de origen, con autor Peter Most
y la nota "Adapted from petermost/Sourcetrail <sha>". Sólo se tomó `src/`: el cambio de
versión y la parte de build van a la etapa 2.

| Commit nuestro | Origen | Adaptación |
|---|---|---|
| `ca72d6a3` | `a250b9c6` | se conserva nuestro `unregister()` idempotente (`eca6b558`); los métodos no puros son una segunda defensa |
| `654849d3` | `f3eca942` | tal cual |
| `842e6af3` | `aec5f6c7` | se conserva la excepción `proxy_dummy_file` |
| `837e0c21` | `6ea217cf` | la CLI mantiene su logger de consola; sólo cambia el valor por defecto del log a archivo |
| `53d92818` | `2db0bf3a` | tal cual |

**Verificación.** `_build-md` (Release, VS 2026, LLVM 21.1.2 `/MD`): `sourcetrail_cli` y
`sourcetrail_cxx_plugin` compilan sin errores (54 min, porque `MessageListenerBase.h` arrastra
casi todo el core).

- **tictactoe:** 384/822/0. Frente a la base del 19/10 (383/819), los **111 símbolos y todas
  las aristas que no son de include son idénticos**. La diferencia (+1 archivo, +3
  includes) viene de que MSVC pasó de 14.50 a 14.51, no del cambio.
- **tutorial-py** con `--threads=1`: 103/394, igual que antes del cambio.
- **`--refresh=updated` sin cambios** (tictactoe y tutorial-py): "Nothing to refresh, all
  files are up-to-date", con los conteos intactos.

**Hallazgo nuevo: el indexado paralelo de Python pierde aristas.** tutorial-py con
`--threads=2` dio 248, 268 y 282 aristas en tres corridas, contra 394 en serie (103 nodos
en todos los casos), o sea entre 28 % y 37 % de aristas de menos. Lo documentado ("263–283
según la corrida", "0,2 % en matplotlib") lo subestimaba.

- No lo causa esta rama: el binario anterior también daba 394 en serie, y el paralelo ya
  variaba.
- Sospecha: el merge de las bases por hilo (`foo_tmp_thread1.srctrldb`, fase 4 del
  18/10) o el daemon E3.
- Queda como pendiente de la etapa 3 (`IndexerTransport` y el shim de Python).
- **Mientras tanto, la referencia se mide con `--threads=1`.**

## 7. Reglas de trabajo nuevas (fuera del repo)

El `CLAUDE.md` del workspace (`D:\RE-estudiar\Sourcetrail\CLAUDE.md`) cambió en tres
puntos:

- Graphify deja de usarse y la herramienta de navegación es el propio Sourcetrail;
- se puede crear ramas, repos de plugins y submódulos sin pedir permiso;
- hay que pedir permiso para mergear a `master` y para publicar Releases.
