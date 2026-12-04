# 47. Auditoría del proyecto (04/12)

Estado de `master` en `465de4df`, la única rama del remoto. El build prebuilt de Windows anda de
punta a punta desde un clone nuevo y da todas las referencias. Lo que falta son tres agujeros para
un usuario nuevo (§2.1), docs viejos (§2.2), tests que no corren en ningún lado (§2.3) y las
etapas 3 a 6 del plan, sin empezar (§3).

## 1. Verificado

**Repo y CI.** Remoto con una sola rama, sin PRs abiertos; issues #2 y #3 cerrados. El CI de
`465de4df` está en verde (28/28). El run de `78d59763` tuvo 3 jobs de macOS cancelados por falta
de runners de GitHub, que pasaron al reintentarlos en la rama.

**Build desde un clone nuevo de `master`** (`D:\RE-estudiar\Sourcetrail\_fresh2`, SSH, `.deps`
vacío, `prebuilt-desktop`, con otras sesiones usando la máquina):

| Paso | Tiempo |
|---|---:|
| `git clone` | 61 s |
| ICU | 34 s |
| Boost desde el source (b2) | 1.650 s |
| Qt (aqtinstall) | 129 s |
| LLVM `/MD` de conda-forge | 148 s |
| Compilador de Odin | 188 s |
| Configurar | 61 s |
| Compilar | 782 s |
| **Total** | **~51 min** |

Boost tardó 27,5 min contra los 8,5 min que midió la etapa 2. Esta vez la máquina estaba cargada.
Se repitió el 04/12 borrando Boost de `.deps` y su descarga: 1.835 s, con `mirai-import` usando
la mitad de la CPU. La máquina es un i5-7400 de 4 núcleos y 4 hilos, no de 16 como decían los docs
de build y los docs 43 y 45 (corregidos). El runner de Windows del CI tarda 1.151 s: 59 s en
descomprimir, 1.074 s en b2 y 17 s en mover. Los docs de build dan ahora las tres cifras y el
README, entre 22 y 51 min para un clone nuevo.

**Pruebas sobre ese build**, todas bien:

| Prueba | Resultado |
|---|---|
| `tictactoe_cpp`, 1 y 4 hilos | 381 / 819 / 0 |
| `tutorial-py`, 1 y 4 hilos | 103 / 177 / 0 |
| `odin-sample`, 1 y 4 hilos, indexador nativo | 32 / 42 / 0 |
| `javaparser` | 4.126 / 25.601, 187 errores (igual que antes) |
| fixture `dtor_cfg` | PASS |
| GUI | arranca y abre la ventana |
| `srctrl-index synth` sobre tictactoe sin proyecto | 381 nodos, 0 errores |
| `test_synth_cdb.py` | 13/13 |

## 2. Lo que está mal o falta

### 2.1 Bloquea o confunde a un usuario nuevo

1. **El build completo con vcpkg no funciona desde un clone.** `.gitmodules` declara el submódulo
   `vcpkg`, pero `master` no tiene el gitlink: lo agregó `ef54801a` (F1, octubre) sin el
   submódulo. Los presets `vcpkg-*` buscan `${sourceDir}/vcpkg/scripts/buildsystems/vcpkg.cmake`.
   Comprobado: `cmake --preset vcpkg-release` falla con "Could not find toolchain file". Sólo
   anda con un vcpkg externo (`vcpkg-external-*` y `VCPKG_ROOT`). Arreglo: agregar el gitlink
   fijado en el baseline `469a0504`, o documentar el vcpkg externo.
   - **Decisión pendiente:** la URL del submódulo. La regla de la memoria pide SSH también en
     submódulos, pero un `.gitmodules` con `git@github.com:` obliga a todo el que clone el repo
     público a tener una clave SSH de GitHub.
2. **El desktop necesita JDK 21 y nadie lo dice.** `CMakeLists.txt:405` exige
   `find_package(Java 21 REQUIRED)`, y los presets `*-desktop` encienden Java.
   `BUILD_WINDOWS.md` dice "JDK 17+". Maven hace falta para `java-indexer.jar`.
3. **Rust y C# necesitan un paso que sólo describe la skill:** `src/scip2sourcetrail/build.ps1
   -AppDir <app>` (cargo), más rust-analyzer o scip-dotnet en el PATH.

### 2.2 Docs desactualizados

| Dónde | Qué dice | Qué es hoy |
|---|---|---|
| `README.md:76` | clone nuevo "about an hour", casi todo Boost | 22 a 51 min según la carga; Boost de 8,5 a 31 min (§1) |
| `BUILD_WINDOWS.md:140-141` | numbat 0.2 "produce no nodes" | error fatal por archivo, con el comando `pip` |
| `BUILD_WINDOWS.md:165-168`, `BUILD_EMBEDDED.md:49-53` | instalador de Boost de SourceForge, `.deps` de 3 GB | Boost desde el source, 181 MB |
| `BUILD_WINDOWS.md:76` | JDK 17+ | JDK 21 |
| `BUILD_WINDOWS.md:16-22,31` | inicializar el submódulo vcpkg | no hay submódulo (§2.1) |
| `BUILD_EMBEDDED.md:83` | copia `fallback`, `license`, `python`, `java` | también `odin` |
| `BUILD_PREBUILT.md:35-37` | requisitos sin JDK | JDK 21 y Maven para `desktop` |
| `CHANGELOG.md` | termina en 2026.11 | falta 2026.12: Clang 22, prebuilt, Odin nativo en el build, duplicados (doc 46), numbat, `synth`, #2 y el fin de `modernized` |
| `SourcetrailPythonIndexer/README.md:16-26,120-128` | jedi 0.17.2, bindings `.pyd`, Custom Command de Coati | `pip install -r requirements.txt`, source group propio |
| `SKILL.md:32` | `<build>/Release/app/sourcetrail_cli.exe` | `<build>/app/sourcetrail_cli.exe` con Ninja |
| `esquema.md:28-29` | separadores sin Rust (`::`) ni C# (`.`) | agregarlos |
| `CMakePresets.json:103-104` | `clang-21` en los presets `clang-*` | Clang 22 |
| `CMakeLists.txt:276` | el indexador de Odin lo compila `build.ps1` | lo compila `cmake/odin_indexer.cmake` |
| `DOCUMENTATION.md` (manual de Coati 2021.4) | C/C++, Java y Python; Clang 11; instaladores; 38 anclas rotas | falta Odin, Rust y C#; el resto es historia |

Además: "Neo-Sourcetrail" en los títulos de `BUILD_WINDOWS.md` y `BUILD_EMBEDDED.md`. El doc 46
decía que `root-ctest` corría el test nuevo, y el doc 43 citaba §4 y §6 en lugar de §3 y §7. Las
tres cosas se corrigieron en esta rama.

### 2.3 Lo que no se prueba en ningún lado

- **Los tests unitarios no corren.** `root-ctest` configura con `BUILD_UNIT_TESTS_PACKAGE=OFF`, y
  con `prebuilt` no se pueden compilar (falta GTest y los datos de test usan symlinks). El test de
  `inject` del doc 46 está escrito pero nunca se ejecutó.
- **No hay job de CI para `prebuilt-desktop`** (doc 43 §10).
- **No se probaron** `prebuilt-desktop` en Linux y macOS, ni el camino vcpkg-desktop.
- **El recorrido manual de la GUI** (doc 37 §1.3, 11 pasos más los wizards de Rust y C#) sigue
  pendiente. Sólo se comprobó que la GUI arranca.
- **Los scripts de la skill en macOS:** el job `skill-scripts` corre en Linux y Windows.

## 3. El plan contra lo hecho

| Etapa | Estado |
|---|---|
| 0. Higiene | hecha (doc 41) |
| 1. Pendientes de noviembre | hecha (doc 42): Odin, `68a38eca`, cinco arreglos de SCIP, bases regeneradas, rust-analyzer 1.99.1, FluentValidation |
| 2. Build dual | hecha (doc 43): `SOURCETRAIL_DEPS`, LLVM de conda-forge, Clang 22, baseline, GUI con Qt oficial; después Boost desde el source y Odin nativo en el build |
| Auditorías e integración | docs 44 a 46: ramas, clone nuevo, indexadores externos |
| 3. Núcleo mínimo y servicios como plugins | sin empezar. Incluye F6, `lib_presentation`, repos de plugins como submódulos, el renombre a `sourcetrail_writer`, `1293f80f`/`d98db3cc` y la doble carga de plugins en `Sourcetrail.exe` |
| 4. CLI para agentes | sin empezar. La CLI sigue saliendo con 0 aunque haya errores fatales |
| 5. Indexadores propios de C# y Rust | sin empezar |
| 6. Cierre | sin empezar: `RESUMEN-4.md`, recorrido de la GUI |

Pendientes viejos (informe técnico, sección 7) que se cerraron en esta etapa: los cinco de SCIP
(cuerpos de C#, encoding, tests de Rust, herencia por símbolo, bases regeneradas), el repo C#
real, rust-analyzer más nuevo, la columna final de Odin, la auditoría de `68a38eca`, las
diferencias de Python entre serie y paralelo (doc 46), `my_next_step` (ya se resuelve), la rama
`fix/skill-wsl-paths` y graphify (en desuso). Siguen abiertos el refresco incremental de Rust y
TypeScript/JS por SCIP, que no están en el plan.

## 4. Fuera del repo

- `D:\stb` (2,8 GB): la prueba de Boost del 03/12. Hay que borrarla a mano.
- `D:\RE-estudiar\Sourcetrail\_fresh`: el clone de prueba del 03/12, superado por `_fresh2`.
- `C:\Users\Shifty\estudio\tools\code-indexer\srctrl` y `ue-index\gen_cdb.py`: copias de
  octubre con bugs ya arreglados en la skill.
- La rama local `docs/etapa1-pendientes`, la única copia en git del reporte de Odin. El reporte
  también está en `D:\RE-estudiar\Sourcetrail\reportes-externos\`.
- El worktree `_wt\etapa2` en HEAD separado, de la sesión de la etapa 2.
