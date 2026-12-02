# Etapa 0: higiene del fork (ramas, README, dependencias de Python)

**Fecha:** 2026-12-02
**Rama:** `modernized`
**Plan:** etapa 0 del plan "Sourcetrail como CLI para agentes, todo como plugin, build dual
y pendientes de noviembre".

## Resumen

- No hay ningún feature perdido en otras ramas o copias. La única excepción era un parche
  que vivía solo en el `site-packages` de Python. Ese parche resultó innecesario, pero
  reveló que la versión actual de numbat deja a Python sin datos, y eso se arregló fijando
  versiones.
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

## 6. Reglas de trabajo nuevas (fuera del repo)

El `CLAUDE.md` del workspace (`D:\RE-estudiar\Sourcetrail\CLAUDE.md`) cambió en tres
puntos:

- Graphify deja de usarse y la herramienta de navegación es el propio Sourcetrail;
- se puede crear ramas, repos de plugins y submódulos sin pedir permiso;
- hay que pedir permiso para mergear a `master` y para publicar Releases.
