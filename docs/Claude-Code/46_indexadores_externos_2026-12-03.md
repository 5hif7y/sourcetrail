# 46. Indexadores externos: duplicados, ocurrencias perdidas y fallas silenciosas (03/12)

Sale del doc 45 §4. La "pérdida de aristas en paralelo" de los indexadores externos (Python,
Odin en Python) **no era una pérdida de aristas**: eran aristas duplicadas que sólo se
deduplicaban en paralelo. Detrás había dos defectos reales del core y tres del indexador de
Python.

## 1. Diagnóstico

Medido en `tutorial-py` y `odin-sample` con el build del doc 45, antes del arreglo:

| | 1 hilo | 2 hilos | 4 hilos |
|---|---:|---:|---:|
| tutorial-py, aristas | 394 | 248 / 305 | 216 |
| tutorial-py, aristas **distintas** (tipo, origen, destino) | 177 | 177 | 177 |
| tutorial-py, ocurrencias distintas | 276 | | 272 |
| odin-sample, aristas (distintas) | 61 (42) | 53 (42) | |

- **Duplicados.** numbat (y el writer de SourcetrailDB) guarda una arista, una ubicación o un
  símbolo local **por cada ocurrencia**, aunque se repitan. `TaskExecuteCustomCommands` hacía
  que los comandos en serie y el hilo 0 escribieran directo en la base destino, y sólo los
  demás hilos en bases propias que después se inyectaban con `Storage::inject`, que sí
  deduplica. El total dependía de cómo se repartían los archivos entre hilos. El conjunto de
  aristas distintas era siempre el mismo: las 394 de referencia incluían 217 duplicados.
- **Ocurrencias perdidas (real).** `inject` leía las ubicaciones y los símbolos locales de la
  base inyectada en `std::set`, cuyo comparador mira sólo los datos (no el id). Dos filas
  iguales se volvían una, el id de la otra no se mapeaba y sus ocurrencias se descartaban con
  "New occurrence location id could not be found" (los 2.067 avisos de vectorcraft, doc 42 §7).
  En tutorial-py con 4 hilos faltaban 4 de 276 ocurrencias, por ejemplo el uso de
  `self.step_count` en `__init__`.
- **Fallas silenciosas.** Un comando que falla (numbat 0.2.x, jedi ausente) sólo dejaba un
  `ERROR` en el log: el resumen decía "0 errors" y la base no registraba nada.
- **Daemon del indexador de Python.** Se identificaba sólo por la ruta de la base, así que una
  corrida con otro Python (otro venv, otro numbat) le mandaba los pedidos al daemon que había
  dejado la corrida anterior. Además creaba un entorno de jedi, con su subproceso, por archivo:
  un proyecto de miles de archivos dejaba miles de procesos vivos hasta que el daemon se
  cerraba.

## 2. Arreglos

| Dónde | Qué |
|---|---|
| `Storage::getAllStorageSourceLocations/LocalSymbols` (nuevo), `PersistentStorage`, `Storage::inject` | `inject` mapea **todas** las filas de la base inyectada, repetidas incluidas; `addSourceLocations` y `addLocalSymbols` las juntan en una. Los sets siguen deduplicando por datos para `IntermediateStorage`. |
| `TaskExecuteCustomCommands::useThreadDatabase` | Los comandos en serie (`_serial`) y todos los hilos (`_thread0`…) escriben en una base propia que después se inyecta: todo pasa por la deduplicación. |
| `TaskExecuteCustomCommands::runIndexerCommand` | Un comando que sale con código distinto de 0 deja un error fatal en su archivo, con la última línea de su salida. El archivo queda como no indexado, así que el próximo refresh lo reintenta. |
| `sourcetraildb.py` | Si numbat no está o no es 0.1.x, falla con el motivo y el comando `pip install -r …requirements.txt`. Lo usan los indexadores de Python y de Odin en Python. |
| `run.py` (daemon) | La dirección del daemon incluye el intérprete y el indexador, no sólo la base. |
| `indexer.py` | Un entorno de jedi por ruta de entorno, reusado entre archivos. |
| `SqliteIndexStorageTestSuite` | Test de `inject` con aristas, ubicaciones y símbolos locales repetidos: 1 arista, 1 símbolo, 2 ubicaciones y las 4 ocurrencias. |

## 3. Resultado

Mismo build, después del arreglo:

| Proyecto | 1 hilo | 2 hilos | 4 hilos |
|---|---|---|---|
| tutorial-py (nodos / aristas / ocurrencias / errores) | 103 / 177 / 276 / 0 | 103 / 177 / 276 / 0 | 103 / 177 / 276 / 0 |
| odin-sample | 32 / 42 / 48 / 0 | 32 / 42 / 48 / 0 | 32 / 42 / 48 / 0 |
| texturecraft (Rust por SCIP) | 15.651 / 127.122 / 304.712 / 1 | | 15.651 / 127.122 / 304.712 / 1 |

- Las aristas y ocurrencias de tutorial-py son exactamente el conjunto distinto de antes: no
  se perdió nada, sólo se fueron los duplicados. Ya no aparece "could not be found".
- odin-sample con el indexador de Odin en Python da ahora 32/42, los mismos conteos que el
  nativo (doc 42 §1.4).
- tictactoe (C++) sigue en 381/819/0, el fixture de destructores pasa y javaparser sigue con 187
  errores: C++ y Java no pasan por esta ruta.
- Con numbat 0.2.7: "20 errors (20 fatal)", y cada error dice "The indexer command failed with
  exit code 1: ImportError: numbat 0.2.7 is not supported … Run: python -m pip install -r …".
- Al terminar una corrida con 4 hilos quedan 4 daemons con un subproceso de jedi cada uno (antes,
  uno por archivo indexado), y se cierran a los 60 s sin actividad.

**Referencias nuevas:** tutorial-py 103/177/0 (antes 394 aristas), odin-sample 32/42/0, con
cualquier cantidad de hilos. Ya no hace falta `--threads=1` para medir.

## 4. Pendientes que aparecieron

- **Build incremental.** Al recompilar sólo `Sourcetrail_lib.dll`, la copia de `app/` no se
  actualiza (la de `src/lib` sí): la copia parece colgar de que se reenlace un ejecutable. Hubo
  que copiarla a mano para probar. Va a la etapa 2.
- **Tests unitarios con `prebuilt`.** `BUILD_UNIT_TESTS_PACKAGE=ON` no configura: falta GTest en
  `fetch-prebuilt` y los datos de test usan symlinks. **Corrección (doc 47):** el CI tampoco lo corre, porque `root-ctest` configura con `BUILD_UNIT_TESTS_PACKAGE=OFF`; el test nuevo no se ejecuta en ningún lado. Decía: "lo corre `root-ctest` (vcpkg)
  en el CI".
- La CLI sigue saliendo con 0 aunque haya errores fatales (etapa 4, códigos de salida).
