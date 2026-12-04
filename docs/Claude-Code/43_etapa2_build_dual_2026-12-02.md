# 43 · Etapa 2: build dual (completo con vcpkg, modular con releases oficiales)

Fecha: 02/12/2026. Rama `feat/build-prebuilt`, que salió de `modernized` en `8f9c0bbb`; rebasada sobre `8e551dd3` y pusheada como `feat/build-prebuilt-rebased` (§9). Worktree `D:\RE-estudiar\Sourcetrail\_wt\etapa2`.

## Resumen

- **`SOURCETRAIL_DEPS=vcpkg|prebuilt`**, con `vcpkg` por defecto. La búsqueda de dependencias pasó a `cmake/deps/*.cmake`, y los dos caminos terminan en los mismos targets.
- **`deps/prebuilt.json`** lleva versión, URL oficial, SHA-256, plataforma, CRT y licencia de cada dependencia.
- **`scripts/deps/fetch-prebuilt.ps1` y `.sh`** bajan, verifican, desempaquetan en `.deps/` y escriben `.deps/deps.cmake`.
- **Presets nuevos:** `prebuilt-embedded`, `prebuilt-desktop` y `prebuilt-cxx-mt` (Windows), cada uno con su build preset. También `vcpkg-external-release-desktop`.
- **Plugins de Qt:** la copia ya no depende de vcpkg. Con el Qt oficial se usa `windeployqt`; en los demás casos, la DLL de `Qt6::QWindowsIntegrationPlugin`.
- **S1 pasó el gate.** La CLI y el indexador se compilan `/MT` con el LLVM oficial 21.1.8.
  - tictactoe da 384/822/0 y sqlite da 22.808/103.944.
  - En los dos casos la base tiene **el mismo contenido** que la del build `/MD` de vcpkg: nodos, aristas y ubicaciones.
  - El 383/819 del plan es de octubre. Hoy el build de vcpkg también da 384/822 (ver §3).
- **GUI con Qt oficial:** compila y arranca. El binario quedó listo para el recorrido manual del doc 37 §1.3 (§7).
- **CI:** el job `prebuilt-embedded` pasa en Linux y en Windows.
- **Ocho problemas preexistentes** salieron a la luz y se arreglaron, cada uno en su commit (§5).

## 1. Auditoría previa

| Lugar | Qué había |
|---|---|
| `CMakeLists.txt:9-15` | `isVcpkgBuild` se deducía del nombre del toolchain. |
| `CMakeLists.txt:290-602` | ICU, Boost, Qt, SQLite, tinyxml y LLVM estaban inline, con ramas `isVcpkgBuild` para SQLite y tinyxml y `Clang_DIR` forzado al árbol de vcpkg. |
| `src/app/CMakeLists.txt:33-40` | Los plugins de Qt se copiaban desde `${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/Qt6/plugins/platforms`. |
| `utilityString.cpp:608` | Usa `boost::locale::boundary`, que **sólo funciona con el backend ICU** de Boost.Locale. |
| `src/lib_cxx` | El lado host del plugin C++ también usa LLVM: `SourceGroupCxxCdb.cpp` y `utilitySourceGroupCxx.cpp` incluyen `clang/Tooling`. Un indexador `/MT` aislado no alcanzaba. |
| `nlohmann-json` | Está en `vcpkg.json`, pero el core no lo incluye: sólo lo usa el SourcetrailDB vendorizado, que trae su propia copia. |

## 2. Diseño

**Dependencias.** Cada `cmake/deps/<dep>.cmake` resuelve las tres fuentes (vcpkg, sistema y prebuilt) al mismo target:

| Archivo | Target | Con `prebuilt` |
|---|---|---|
| `icu.cmake` | `External_lib_icu` | FindICU con `ICU_ROOT`; las DLL de `bin64/` se registran para copiarse junto a los ejecutables (`sourcetrailDeployRuntimeDlls`). |
| `boost.cmake` | `External_lib_boost` | `Boost_DIR` de los binarios oficiales, `Boost_USE_STATIC_LIBS ON` y el runtime según `SOURCETRAIL_STATIC_CRT`. |
| `qt.cmake` | `External_lib_qt` | `CMAKE_PREFIX_PATH` al Qt de aqtinstall. |
| `sqlite.cmake` | `External_lib_sqlite3` | La amalgamación oficial, compilada en el árbol. |
| `tinyxml.cmake` | `External_lib_tinyxml` | El fuente oficial 2.6.2 con `TIXML_USE_STL`, como el parche del port de vcpkg. |
| `json.cmake` | `nlohmann_json::nlohmann_json` | El header único oficial. |
| `llvm.cmake` | `External_lib_clang` | `Clang_DIR`/`LLVM_DIR` del release oficial, con control de CRT y arreglo de DIA (§4). |

**Versiones.** Siguen los ports del checkout de vcpkg: Boost 1.92.0, ICU 78.3, SQLite 3.53.4, tinyxml 2.6.2, nlohmann-json 3.12.0 y LLVM 21.1.8. **Qt quedó en 6.10.3** y no en la 6.11.2 del port, porque aqtinstall 3.3.0 (el último release) no entiende el layout del repositorio de Qt 6.11: falla con "Failed to locate XML data for Qt version '6.11.2'".

**De dónde sale cada cosa.**

| Dependencia | Windows | Linux |
|---|---|---|
| Boost | Instalador oficial `boost_1_92_0-msvc-14.3-64.exe`, silencioso, dentro de `.deps`. | Release oficial de fuente, compilado con b2. Boost no publica binarios para Linux. |
| ICU | `icu4c-78.3-Win64-MSVC2022.zip` | `icu4c-78.3-Ubuntu22.04-x64.tgz` |
| Qt | aqtinstall: `qtbase`, `qtsvg` y `qtimageformats`. | ídem |
| LLVM | `clang+llvm-21.1.8-x86_64-pc-windows-msvc.tar.xz` (`/MT`) | `LLVM-21.1.8-Linux-X64.tar.xz` |

Los hashes de LLVM e ICU coinciden con el `digest` que publica GitHub para cada asset. El de Boost se verificó contra el `Content-Length` oficial: 243.600.609 bytes.

**Boost.Locale.** El `boost_locale` oficial de Windows no tiene backend ICU: no importa ninguna DLL de ICU y no tiene símbolos `icu_78`. Como Sourcetrail necesita el análisis de fronteras, el script recompila **sólo esa librería** con el b2 y los fuentes del mismo instalador, contra el ICU oficial, y reemplaza las `.lib` estáticas de release (`-mt-` y `-mt-s-`). Después verifica que la librería referencie `@icu_`. Para que funcione hacen falta tres cosas:

- `cxxstd=17`, porque los headers de ICU 78 lo exigen y sin eso b2 decide "icu: no";
- los nombres de librería explícitos (`-sICU_ICUUC_NAME=icuuc`, etc.), porque con `runtime-link=static` b2 busca `sicuuc`;
- limpiar `NoDefaultCurrentDirectoryInExePath`, que este entorno define y que impide que `cmd` resuelva `call guess_toolset.bat`.

En Linux b2 compila Boost.Locale con ICU directamente, también con `cxxstd=17`.

## 3. Spike S1: el indexador C++ `/MT` con el LLVM oficial

**Por qué no alcanza un indexador `/MT` solo.** El host, sea la CLI o la GUI, usa el plugin `cxx` para armar los comandos de indexado: compilation database y PCH. Por eso necesita LLVM en su propio proceso, y todos los módulos de un proceso tienen que compartir un mismo CRT.

**Diseño elegido.** `SOURCETRAIL_STATIC_CRT=ON` (preset `prebuilt-cxx-mt`):

- `CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` en todo el build;
- el core estático;
- `Sourcetrail_lib_cxx` como **librería estática**, enlazada dentro de `sourcetrail_cli` y de `sourcetrail_indexer`, que la registran con `registerCxxPluginStatic()` en lugar de cargar la DLL;
- `SOURCETRAIL_CXX_EXPORT` vacío en ese modo;
- Boost `-mt-s`;
- ICU sigue como DLL, porque su API es C y usa su propio allocator.

GUI, Java y tests quedan rechazados en este modo, porque Qt y el puente JNI son `/MD`. El IPC por memoria compartida entre la CLI y el indexador no cambia.

**Resultado del gate** (Windows, 02/12). Las bases se compararon con `dbdiff.py`, que normaliza las rutas:

| Proyecto | `/MT`, LLVM oficial 21.1.8 | `/MD`, vcpkg con LLVM 21.1.2 (`_build-md`) | Diferencia de contenido |
|---|---|---|---|
| tictactoe_cpp | 384 / 822 / 0 en 15,3 s | 384 / 822 / 0 en 5,6 s | ninguna: 384 nodos, 822 aristas y 1396 ubicaciones iguales |
| sqlite (354 archivos, 4 hilos) | 22.808 / 103.944, 311 filas de error, 108 s | 22.808 / 103.944, 311 filas de error, 117 s | ninguna: 462.730 ubicaciones iguales |

- **Las cifras de referencia.** El 383/819 del doc 28 (octubre) ya no es la cifra vigente: el build `/MD` actual también da 384/822. Los cambios de indexado de noviembre (por ejemplo `68a38eca`) explican la diferencia. Lo mismo pasa con tutorial-py: 103/281 en el doc 28 y 103/394 en el doc 41.
- **Los errores de sqlite.** Son de parseo: el proyecto de prueba no tiene include paths. Son idénticos entre `/MT` y `/MD`.
- **No hubo crash.** Con el LLVM oficial, la CLI indexa sin caerse.

**Conclusión de S1.** El camino `/MT` sirve para la CLI y el indexador (perfil embedded con C++), **pero no para la GUI**: el proceso de la GUI necesita el plugin C++ en su mismo proceso, junto a Qt, que es `/MD`. Para la GUI con C++ sobre releases oficiales hace falta un LLVM `/MD`. El camino alternativo previsto en el plan es un release del fork con el paquete de vcpkg exportado (`vcpkg export`). Quedó **preparado, pero sin publicar**:

- `fetch-prebuilt.ps1 -LlvmDir <árbol>` reemplaza el LLVM oficial en `deps.cmake`;
- con eso se midió `prebuilt-desktop` sobre `D:\RE-estudiar\llvm-md` (LLVM 21.1.2 `/MD`, 12 GB desempaquetado).

**Pendiente de tu permiso:** publicar ese LLVM `/MD` como Release del fork. Habría que hacer `vcpkg export llvm --zip` desde un árbol instalado y sumar una entrada `llvm-md` a `deps/prebuilt.json` con su URL y su hash. Ese release es *del fork*, no oficial, y `BUILD_PREBUILT.md` ya lo aclara.

## 4. Lo que hubo que resolver con los releases oficiales

| Problema | Arreglo |
|---|---|
| El `LLVMConfig.cmake` oficial hace `set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)` en el scope de quien lo importa, y todo target posterior queda `/MT`. Probablemente esto explica el crash que documentaba `BUILD_WINDOWS.md`. | `llvm.cmake` guarda el valor y lo restaura (con `unset()` si no estaba definido; ver §5). Además falla si se mezcla un LLVM `/MT` con un build `/MD`, o al revés. |
| `LLVMDebugInfoPDB` exporta `C:/Program Files (x86)/Microsoft Visual Studio/2019/Professional/DIA SDK/lib/amd64/diaguids.lib`. | Se reescribe al DIA SDK del VS que compila. |
| Los binarios de Boost son `vc143` y el compilador es VS 2026 (`vc145`): "No suitable build variant". | `deps.cmake` fija `Boost_COMPILER` a partir del directorio `lib64-msvc-14.x`. |
| `tar.exe` de Windows no tiene filtro xz. | Se usa `cmake -E tar`. |
| El sello de Qt (sin SHA) terminaba en espacio, nunca coincidía y Qt se reinstalaba en cada corrida. | Se compara con `Trim()` de los dos lados. |
| El `.sh` no cortaba ante una descarga fallida (reset HTTP/2 de archives.boost.io). | `inherit_errexit`, `--retry-all-errors` y se borra el parcial. |

## 5. Problemas preexistentes encontrados y arreglados

Cada uno tiene su commit.

1. **Los presets `*-desktop` no activaban nada.** Ante valores en conflicto entre los padres de `inherits`, CMake toma el del **primero**. `sourcetrail-presets` (todo OFF) estaba antes que `desktop-presets`, así que `vcpkg-release-desktop` configuraba sin GUI ni plugins. Commit `4166ea83`.
2. **`vcpkg-external-release` usaba el submódulo y no `VCPKG_ROOT`,** por la misma regla de orden. Commit `819cabb9`.
3. **Con Ninja/Makefiles, `file(MAKE_DIRECTORY "${appDir}/user")` usaba una ruta relativa al *fuente*.** Creaba `<fuente>/app/user` y fallaba la copia de `ApplicationSettings_template.xml`. Commit `f645120c`.
4. **Los plugins C++ y Java tenían fijo `<build>/Release/app`.** Con Ninja, `app/plugins` quedaba vacío y la GUI y la CLI corrían sin C++ ni Java. Commit `ca24bac4`.
5. **`lib_gui` incluye headers de Clang a través de `lib_cxx` sin declararlo.** Con vcpkg compilaba porque `vcpkg_installed/include` está en todos los targets; con un LLVM fuera de vcpkg falla con C1083. Commit `e0c76ef6`.
6. **El core estático no era PIC en Linux.** `libsourcetrail.so` no enlazaba (`R_X86_64_TPOFF32`). El CI sólo prueba el core compartido. Commit `3c208b41`.
7. **Bug introducido en esta etapa y corregido en ella:** la primera restauración de `CMAKE_MSVC_RUNTIME_LIBRARY` usaba `set("")`. Eso dejaba los targets sin flag de runtime, `cl` caía a `/MT` y el plugin Java fallaba con LNK2038 contra el Boost `/MD`. Commit `4a740ce0`.
8. **`fetch-prebuilt.sh` sin bit de ejecución:** el CI falló con código 126. Commit `316d37df`.

## 6. Medidas

Windows: i5-7400 de 4 hilos (decía 16 por error; corregido en el doc 47), VS 2026 (MSVC 14.51), Ninja, Release, cada medida desde un directorio de build vacío. Las primeras medidas de `prebuilt-embedded` (325 s de build) y de `prebuilt-cxx-mt` se tomaron con carga concurrente en la máquina, así que se repitieron con la máquina tranquila; las tablas muestran las repetidas.

**Perfil embedded.**

| | vcpkg en frío | vcpkg en caliente | prebuilt, primer fetch | prebuilt, ya bajado |
|---|---:|---:|---:|---:|
| Dependencias | 77 ports desde fuente, dentro del configure | caché binaria | Boost 1068 s + Boost.Locale 411 s + resto < 5 s (más la bajada de 244 MB desde SourceForge, lenta) | ~2 s |
| Configure | **3098 s** | 58,5 s | 36,9 s | **9,4 s** |
| Build | 125,0 s | 117,1 s | 119,8 s | 119,8 s |
| Disco de dependencias | 0,94 GB instalado + 7,0 GB de `buildtrees` | 0,94 GB | 3,0 GB en `.deps` (Boost ocupa 2,9 GB: el instalador trae todas las variantes) + 0,27 GB de archivos | ídem |
| Directorio de build | 1,3 GB | 1,3 GB | 0,26 GB | 0,26 GB |
| `app/` | 38 MB (ICU estático dentro de la CLI de 38,9 MB) | 38 MB | 42 MB (CLI de 3,0 MB + DLL de ICU) | 42 MB |

**Perfil desktop y C++.**

| | prebuilt-desktop (Qt oficial 6.10.3 + LLVM `/MD` 21.1.2 con `-LlvmDir`) | prebuilt-cxx-mt (LLVM oficial 21.1.8, `/MT`) |
|---|---:|---:|
| Dependencias | Qt con aqtinstall: 73 s | LLVM: ~1 min de bajada (943 MB) + 444 s de desempaquetado |
| Configure | 16,0 s | 12,7 s |
| Build | 481,1 s | 189,3 s |
| Disco de dependencias | Qt 0,31 GB + LLVM `/MD` 12 GB | LLVM 3,9 GB |
| Directorio de build | 1,4 GB | 1,0 GB |

**vcpkg-desktop no se midió en esta sesión.** En frío compila Qt y LLVM desde fuente, lo que lleva horas. La medida anterior con caché caliente es de 26,7 min (plan, "Estado verificado › Build").

**CI, job `prebuilt-embedded` con caché vacía.** Fetch, configure y build:

| Runner | Fetch | Configure | Build | Job total |
|---|---:|---:|---:|---:|
| `windows-latest` | 1186 s | 11 s | 129 s | 23 min |
| `ubuntu-latest` | 121 s | 2 s | 79 s | 3,5 min |

Con la caché de `.deps` caliente (corrida manual `46890979307`): en Windows, restaurar la caché lleva 40 s y el fetch 1 s, con configure de 20 s y build de 134 s. En Linux, la caché se restaura en 5 s, el fetch es instantáneo, el configure lleva 3 s y el build 78 s.

Linux en WSL (Arch, 4 hilos, fuente en `/mnt/d`): fetch de Boost con b2 en 675 s. Compila, `ctest` pasa 6/6 y la CLI arranca. El tiempo de build no es representativo, por el disco 9p y porque había carga concurrente.

**Mismos resultados por los dos caminos:**

- tutorial-py da 103/394/0 con vcpkg y con `prebuilt-embedded`;
- tictactoe da el mismo grafo con vcpkg `/MD`, `prebuilt-desktop` (C++ y Java cargados por la ABI C) y `prebuilt-cxx-mt`.

## 7. GUI con Qt oficial (recorrido del doc 37 §1.3)

`build\prebuilt-desktop\app\Sourcetrail.exe` arranca: abre la ventana "Sourcetrail", responde y ocupa 82 MB al inicio. `windeployqt` despliega las DLL de Qt y los plugins de `platforms`, `styles` e `imageformats`. Los plugins C++ y Java están en `app\plugins`.

Para regenerarlo:

```powershell
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop -LlvmDir D:\RE-estudiar\llvm-md
cmake --preset prebuilt-desktop
cmake --build --preset prebuilt-desktop
```

Queda para vos el recorrido manual de 11 pasos del doc 37 §1.3.

## 8. Lo que no se verificó

- **El recorrido manual de la GUI** (doc 37 §1.3). Sólo se comprobó el arranque.
- **`prebuilt-desktop` en Linux y macOS:** Qt y el LLVM oficial de Linux no se probaron. El `.sh` tiene las entradas, pero el CI sólo corre embedded.
- **macOS:** no hay entradas en el manifiesto y `fetch-prebuilt.sh` lo rechaza.
- **vcpkg-desktop**, ni en frío ni en caliente (§6).
- **El release `/MD` de LLVM del fork:** no se publicó, porque necesita tu permiso.
- **Debug:** Boost.Locale con ICU sólo se recompila en release. Un build Debug de `prebuilt` usaría el Boost.Locale oficial, sin ICU.
- **El CI de `modernized`:** `root-ctest (macos)` y `scip2sourcetrail (windows)` ya fallaban antes de esta rama (por ejemplo en `8f9c0bbb`) y siguen fallando. No los toqué.
- **La base de la rama:** `modernized` avanzó a `8e551dd3` (merge de `feat/petermost-sync`) y esta rama sigue sobre `8f9c0bbb`. No se rebaseó.

## 9. Segunda tanda: rebase, Clang 22, commits de petermost y baseline

Pedidos de la sesión de informe, por decisión del usuario: subir a LLVM/Clang 22, adaptar los commits de build de petermost, fijar el `builtin-baseline` y rebasar.

**Rebase.** La rama se rebasó sobre `modernized` `8e551dd3` sin conflictos: 20 commits. `fb4d39cd` ya está incluido. El force-push sobre `feat/build-prebuilt` fue denegado por los permisos de esta sesión, así que la versión rebasada está en **`feat/build-prebuilt-rebased`**. `feat/build-prebuilt` quedó con la versión vieja (base `8f9c0bbb`).

**Commits de petermost adaptados.** Cada uno tiene autor Peter Most y la línea "Adapted from petermost/Sourcetrail …".

| petermost | Commit acá | Qué quedó |
|---|---|---|
| `361d9f83` | `602d05c0` | `checkVersionRange` sin expansión dentro de `if`, chequeo in-source antes del include, PkgConfig incondicional en el modo sistema. |
| `5dab2613` | `bbcc8899` | `VCPKG_INSTALL_OPTIONS` pasa a los presets vcpkg; rango de Catch2 < 3.17. |
| `d23da3b7` | `de783570` | `QT_CREATOR_SKIP_PACKAGE_MANAGER_SETUP`, versión mínima de Clang en `find_package` e include de `QtListBox.h`. |
| `0d474c27` | `8622af75` | SQLite por `FindSQLite3` también con vcpkg. Verificado: encuentra 3.53.4. |
| `a250b9c6` (sólo el port) | `9c97fd81` | `CLANG_BUILD_TOOLS/TESTS/DOCS=OFF`. Medido sobre la configuración de LLVM 22.1.2 con las opciones del port: **3765 pasos de Ninja contra 3830 sin los flags (−65, −1,7 %)**. El ahorro es chico: son los ejecutables de las herramientas de Clang. |
| `5d632a1d` | `b6992a85` | Overlay port a 22.1.2, rango 22.1 ≤ LLVM < 23 y `clangOptions`. |
| `50ae8027` | `cadc51c1` | Código de `lib_cxx` para Clang 22. Aplicó limpio sobre `audit/cxx-dtor-cfg` (`e1845d63`, mergeada en `8b867338`). |
| `fd51e620` | `11a83df8` | `Q_SIGNALS`/`Q_SLOTS`/`Q_EMIT` y `QT_NO_KEYWORDS`. El parche ya no aplicaba (`QtProjectWizard.h`, `QtMainWindow.h`), así que se rehízo con un reemplazo mecánico en 98 archivos. Nuestros `UiPlugin` y registros no usan las palabras clave. La GUI compila con el Qt oficial. |
| `4b58233d` (LTO) | **no adoptado** | Con MSVC, `CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE=TRUE` rompe el core compartido: `cmake -E __create_def` (`WINDOWS_EXPORT_ALL_SYMBOLS`) falla con "unrecognized file format in cmake_pch.cxx.obj" sobre los objetos `/GL`. Es lo mismo que pasó en agosto. |

**Clang 22 en el modo prebuilt.** `deps/prebuilt.json` admite varias entradas de LLVM por plataforma y elige la marcada `"default"`, o la que pida `-LlvmVersion`/`--llvm-version`. Si se pide una versión que no existe, falla. La default es el oficial **22.1.8** (Windows `/MT` y Linux); las 21.1.8 quedan sólo para comparar. Desempaquetar el de Windows llevó 116 s.

**Gates con Clang 22** (`prebuilt-cxx-mt`, LLVM oficial 22.1.8, `/MT`):

| Gate | Resultado |
|---|---|
| Fixture de destructores (`src/lib_cxx/tests/dtor_cfg/run.ps1`) | **PASS**: 6/6 archivos, 5 errores, sin crash, con la arista `Holder::~Holder -> Item::~Item`. |
| tictactoe | **381 / 819 / 0**. Comparado con el build LLVM 21 `/MD`, el contenido *del proyecto* es idéntico: 236 nodos, 599 aristas y 1435 ubicaciones. La diferencia de totales son sólo headers builtin de Clang (`app/data/cxx/include`): la 22 saca 6 headers AMX-transpose y suma 3 `__float_*`. El 383/819 del plan tenía otro juego de headers. |
| sqlite | 22.802 / 103.938 en 86 s (4 hilos). Fuera de los builtin, la cantidad de nodos, aristas y ubicaciones es idéntica. Cambian de nombre 16 nodos (y las 1624 aristas que los tocan), porque Clang 22 imprime `size_t` como `__size_t` y "unnamed at" en lugar de "unnamed struct at". |

Compilar `prebuilt-cxx-mt` con Clang 22 llevó 12,4 s de configure y 170,8 s de build, con un build de LLVM corriendo en paralelo; no es una medida limpia.

**`builtin-baseline`.** Quedó fijado a `469a0504` (19/10/2026), el commit del vcpkg local con el que se probó todo: Boost 1.92.0, ICU 78.3, SQLite 3.53.4, Qt 6.11.2. El CI pasa de `2475cc33` (Boost 1.91, Qt 6.11.1) al mismo commit. El vcpkg local es un clon shallow, pero alcanza, porque el baseline es su HEAD.

La prueba del build completo se hizo en una segunda raíz (`D:\RE-estudiar\vcpkg-b`, un worktree en `469a0504`), porque la primera estaba tomada por el build de LLVM:

- los 77 paquetes se restauran de la caché binaria con el mismo ABI que sin baseline;
- configure en 869 s, en su mayoría bajando las herramientas de vcpkg en la raíz nueva;
- build en 88,8 s;
- tutorial-py da 103/394/0 con `--threads=1`.

**LLVM 22.1.2 `/MD` por el overlay port.** Compilado con vcpkg (`x64-windows-release`, raíz de instalación `D:\RE-estudiar\llvm22-md-root`) en **10.625 s (2 h 57 min)**, compartiendo la máquina con los otros builds de esta tanda. Es lo que necesita la GUI con C++ en el modo prebuilt, y el candidato al release del fork. El árbol instalado pesa **11,8 GB**, casi todo en `lib` (`clangStaticAnalyzerCheckers.lib` 1,3 GB, `clangCodeGen.lib` 1,2 GB): el toolchain de vcpkg compila release con `/Z7`, así que cada `.lib` lleva la información de depuración. Para publicarlo como release habría que recompilar sin `/Z7` o sacar el debug info de las bibliotecas.

**`prebuilt-desktop` con Clang 22 `/MD`** (`fetch-prebuilt.ps1 -Profile desktop -LlvmDir D:\RE-estudiar\llvm22-md-rootd-windows-release`, Qt 6.10.3 oficial, C++ y Java activados, directorio nuevo):

- configure 24,6 s, build 475,0 s, directorio de build 1,42 GB;
- compila con `QT_NO_KEYWORDS` y los includes de Clang en `lib_gui`, es decir, los archivos del asistente de C++ que no se habían podido probar con LLVM 21;
- la GUI arranca: ventana "Sourcetrail", responde, 79 MB.

**El fixture de destructores falló con este build, y el fallo era nuestro.** El indexador terminaba con `0xC0000094` (división entera por cero) en `template_instantiated_missing.cpp`: 5/6 archivos. Con `cdb` y el plugin relinkeado con `/DEBUG` el stack termina en `clang::TextDiagnostic` (`TextDiagnostic.cpp:144`, `col % TabStop`), con `TabStop` en 0. La causa es `CxxParser::getDiagnostics()`: crea un `clang::DiagnosticOptions` local y se lo pasa a `CxxDiagnosticConsumer`, y desde Clang 21 `TextDiagnosticPrinter` guarda una *referencia* a las opciones. El consumer devuelto leía memoria de pila liberada. Con el `/MT` 22.1.8 la basura no era cero y el fixture pasaba de casualidad. El error viene de `ef54801a` (contexto de plugins F1) y también está en `modernized` `8e551dd3`.

Arreglo (`cada5be9`): el consumer es dueño de sus opciones, en una base privada declarada antes de `TextDiagnosticPrinter`, así se construyen primero y viven lo mismo que el printer. Las dos llamadas dejan de crear opciones locales. Después del arreglo:

| Build | Fixture de destructores | tictactoe |
|---|---|---|
| `prebuilt-desktop`, LLVM 22.1.2 `/MD` | **PASS** (6/6, 5 errores, `Holder::~Holder -> Item::~Item`) | 381 / 819 / 0, proyecto idéntico al de 22.1.8 (236 / 599 / 1435) |
| `prebuilt-cxx-mt`, LLVM 22.1.8 `/MT` | **PASS** | 381 / 819 / 0 |

**Hallazgo aparte, sin tocar:** `Sourcetrail.exe` linkea `Sourcetrail_lib_cxx` y `Sourcetrail_lib_java` (`src/app/CMakeLists.txt:17` y `:21`, igual en `modernized`). Por eso la GUI carga dos copias de cada plugin: la de `app\`, por las importaciones, y la de `app\plugins\`, por `loadPlugins`. Cada copia tiene sus propios estáticos. Hoy no rompe nada visible, pero conviene revisarlo.

**CI y CMake 4.5.** Con el baseline `469a0504`, `root-ctest` fallaba en Ubuntu y en Windows compilando `boost-locale` 1.92. Los runners ahora traen CMake 4.5 (4.5.1 y 4.5.0), y esa versión rechaza el `source_group(TREE …)` del port, porque `include/boost/locale.hpp` queda fuera del prefijo. En local había CMake 4.3.2, por eso no se vio. vcpkg ya lo arregló en `5ad42ec00d` (`boost-locale` 1.92.0#1), pero mover el baseline ahí también traía ICU 79.1, SQLite 3.54.1 y Qt 6.11.3, y se perdía la paridad con `deps/prebuilt.json`. Por eso el port arreglado se copió sin cambios como overlay (`d34b34b6`). Hay que borrarlo cuando el baseline pase de `5ad42ec00d`.

Run 46931435968 sobre `d34b34b6`, lanzado a mano con `workflow_dispatch`: **22 de 23 jobs verdes**. `root-ctest` pasa en Ubuntu, Windows y macOS; el de macOS falla en `modernized`. El único rojo es `scip2sourcetrail (windows-latest)`, el problema conocido del writer que arregla `fix/scip-writer-dll`. Corrección posterior: los pushes sí habían disparado el workflow (runs 46930946357 y 46931309247), pero el grupo de `concurrency` con `cancel-in-progress` canceló cada uno al llegar el siguiente, y `gh run list` todavía no los mostraba cuando lo consulté.

## 10. El LLVM `/MD` sale de conda-forge (02/12)

**Por qué.** Para la GUI con C++ en el modo prebuilt hacía falta un LLVM `/MD`, que el proyecto LLVM no publica. La idea era publicar como Release del fork el paquete del overlay port. Al auditar esa opción apareció una mejor: conda-forge compila los mismos fuentes 22.1.8 con MSVC y `/MD` (feedstocks `llvmdev` y `clangdev`).

**Verificación.**

- `LLVMConfig.cmake` declara `CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL`. Las `.lib` son estáticas y traen RTTI.
- El plugin resultante importa `MSVCP140`/`VCRUNTIME140`, más `zlib.dll` y `zstd.dll`.
- Los MD5 de los paquetes coinciden con los que publica anaconda.org. El manifiesto guarda el SHA-256 de cada uno.

**Qué paquetes hacen falta.** Para elegirlos se cruzaron los archivos que exigen las exportaciones de CMake con los que trae cada paquete. Quedaron 13:

- `clangdev`, `llvmdev` y `clang-22` (headers builtin): lo que Sourcetrail usa;
- `libllvm-c22` y `libclang`/`libclang13`: bibliotecas importadas que también exigen las exportaciones;
- `llvm-tools`, `clang`, `clang-tools` y `clang-format`: ejecutables que Sourcetrail no corre, pero sin ellos el `find_package` de LLVM y Clang se niega a cargar;
- `zlib`, `libzlib` y `zstd`.

En total son 1,15 GB de descarga y 5,8 GB desempaquetado, contra 11,8 GB del paquete de vcpkg, que encima hay que compilar durante 3 horas.

**Integración** (rama `feat/llvm-conda-forge`):

- `deps/prebuilt.json`: entrada `llvm-md` (tipo `conda`, perfil `desktop`, con `runtime_dlls`) y un perfil nuevo, `cxx-mt`, al que pasa el LLVM oficial `/MT`.
- `fetch-prebuilt.ps1`: desempaqueta cada `.conda` (un zip con `pkg-*.tar.zst`) en un mismo prefijo y se queda con `Library`. `deps.cmake` apunta al LLVM del perfil pedido, así que los dos pueden convivir.
- `cmake/deps/llvm.cmake` copia las DLLs de `SOURCETRAIL_LLVM_RUNTIME_DLLS` junto a los ejecutables.

**Resultados**, desde directorios vacíos:

| | `prebuilt-desktop` (conda-forge 22.1.8 `/MD`) | `prebuilt-cxx-mt` (oficial 22.1.8 `/MT`) |
|---|---|---|
| Fetch | 150 s | todo al día |
| Configure | 65,9 s | 41,1 s |
| Build | 688,4 s | 479 s |
| Fixture de destructores | PASS (6/6, 5 errores, `Holder::~Holder -> Item::~Item`) | PASS |
| tictactoe | 381/819/0, con el proyecto idéntico al `/MT` (236/599/1435) | 381/819/0 |
| GUI | arranca y responde en 3 s | (no tiene GUI) |

**Corrección.** El 170,8 s de `prebuilt-cxx-mt` de §9 no salió de un directorio vacío: se reusaron objetos del build de LLVM 21. La medida desde cero da 41,1 s de configure y 479 s de build, y así quedó en `BUILD_WINDOWS.md`.

**Consecuencias:**

- **La Release del fork ya no hace falta.** El overlay port sigue sirviendo para el build completo con vcpkg y, vía `-LlvmDir`, como alternativa.
- **El plugin C++ pesaba 124 MB, contra 54 MB con el overlay port.** El LLVM de conda-forge trae los 20 targets, y `llvm.cmake` linkeaba todo `LLVM_TARGETS_TO_BUILD`. Resuelto en §11.
- **Pendiente:** un job de CI para `prebuilt-desktop` en Windows, que hoy no está en el CI.

## 11. Sólo el target del host de LLVM (03/12)

**Qué cambió.** `CxxParser::initializeLLVM()` llamaba a `InitializeAllTargets()`, `InitializeAllTargetMCs()`, `InitializeAllAsmPrinters()` e `InitializeAllAsmParsers()`. Esos macros referencian todos los targets con los que se compiló el LLVM, y `llvm.cmake` los linkeaba todos (`LLVM_TARGETS_TO_BUILD`). Ahora se inicializa y se linkea sólo el target nativo (`LLVM_NATIVE_ARCH`, X86). `llvm.cmake` corta con un error si el LLVM no lo trae.

El indexador corre sólo el front end de Clang. El `TargetInfo` de Clang está en `clangBasic` y no usa los backends de LLVM. Un target de LLVM sólo hace falta para parsear inline assembly estilo MS del target del triple. Por eso el comportamiento queda igual al del build con vcpkg, cuyo overlay port compila sólo `host`. La única diferencia la vería quien indexe código con `__asm { }` para otro target (`--target=...`) usando el LLVM oficial o el de conda-forge.

**Tamaños:**

| | Antes (todos los targets) | Ahora (host) |
|---|---|---|
| Plugin C++ (conda-forge `/MD`) | 124 MB | 51,6 MB |
| CLI `/MT` (oficial) | 83 MB | 57,0 MB |
| Indexador `/MT` (oficial) | 81 MB | 55,2 MB |
| `app/` de `prebuilt-desktop` | 381 MB | 236 MB |
| `app/` de `prebuilt-cxx-mt` | 217 MB | 165 MB |

Builds desde directorios vacíos: `prebuilt-desktop` tarda 28,7 s + 440,4 s y `prebuilt-cxx-mt` 25,6 s + 172,3 s.

**Gates en los dos perfiles:**

- Fixture de destructores: PASS (6/6, 5 errores).
- tictactoe: 381/819/0, con el proyecto idéntico a la referencia `/MT` de §9 (236/599/1435).
- sqlite: 22.802/103.938/311, igual que la referencia, que tenía todos los targets. Mismos nodos, aristas y ubicaciones, salvo un nombre `unnamed at <ruta>` que contiene la carpeta del proyecto.
- La GUI responde en 2 s.

## 12. Inline assembly en hosts que no son x86 (issue #2, 03/12)

**El problema.** El linkeo sólo del host (§11) dejaba a una máquina ARM64 sin el parser de assembly de X86. Clang necesita un target de LLVM sólo para los bloques `__asm { }` estilo MS, y esos bloques existen sólo para x86. El GNU `asm` no lo necesita: Clang valida las restricciones con `clang::TargetInfo` y no parsea el texto.

**La prueba.** Se agregó el fixture `src/lib_cxx/tests/inline_asm`: siete proyectos, cada uno con su `--target`, que `run.py` indexa y verifica. También un job de CI, `cxx-inline-asm`, en `ubuntu-24.04-arm` y `ubuntu-24.04`, con LLVM 22 de apt.llvm.org. Sin el arreglo, en ARM64 fallaron exactamente los tres casos x86 estilo MS, con "MS-style inline assembly is not available: No available targets are compatible with triple x86_64-pc-windows-msvc19.33.0". Los cuatro restantes pasaron. En x86 pasan los siete.

**El arreglo** (`267c814e`). En un host que no es x86, `llvm.cmake` linkea también X86 si el LLVM lo trae; si no lo trae, avisa. `CxxParser` inicializa X86 bajo `SOURCETRAIL_LLVM_X86_TARGET`. En x86 no cambia nada: el plugin sigue en 51,6 MB, y en Windows pasan el fixture nuevo (7/7) y el de destructores.

**Dos problemas viejos que salieron al compilar el plugin C++ en Linux por primera vez en CI:**

- `utilityPathDetection.cpp` tenía un `make_shared` sin calificar, que en el build unity de GCC era ambiguo con `boost::make_shared` (`0cd5534e`).
- `setTargetOutputDirectory` fijaba sólo `RUNTIME_OUTPUT_DIRECTORY`. Los `.so` de los plugins quedaban en su carpeta de build, `app/plugins` no existía, y en Linux la CLI corría sin C++ ni Java (`eb422626`). Ya pasaba antes de la etapa 2: las rutas fijas `Release/app` que se reemplazaron también eran sólo `RUNTIME`.

**Hallazgo sin resolver.** El LLVM oficial 22.1.8 de Linux exporta `zstd::libzstd_static`. En una distro que no instala el `libzstd.a` (Arch, en WSL), el configure de `prebuilt-desktop` falla. El CI de Linux sólo corre `prebuilt-embedded`, así que no lo detecta.
