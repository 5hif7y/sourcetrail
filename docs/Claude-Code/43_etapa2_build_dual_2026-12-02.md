# 43 · Etapa 2: build dual (completo con vcpkg, modular con releases oficiales)

Fecha: 02/12/2026. Rama `feat/build-prebuilt`, que sale de `modernized` en `8f9c0bbb`. Worktree `D:\RE-estudiar\Sourcetrail\_wt\etapa2`.

## Resumen

- **`SOURCETRAIL_DEPS=vcpkg|prebuilt`**, con `vcpkg` por defecto. La búsqueda de dependencias pasó a `cmake/deps/*.cmake`, y los dos caminos terminan en los mismos targets.
- **`deps/prebuilt.json`** lleva versión, URL oficial, SHA-256, plataforma, CRT y licencia de cada dependencia.
- **`scripts/deps/fetch-prebuilt.ps1` y `.sh`** bajan, verifican, desempaquetan en `.deps/` y escriben `.deps/deps.cmake`.
- **Presets nuevos:** `prebuilt-embedded`, `prebuilt-desktop` y `prebuilt-cxx-mt` (Windows), cada uno con su build preset. También `vcpkg-external-release-desktop`.
- **Plugins de Qt:** la copia ya no depende de vcpkg. Con el Qt oficial se usa `windeployqt`; en los demás casos, la DLL de `Qt6::QWindowsIntegrationPlugin`.
- **S1 pasó el gate.** La CLI y el indexador se compilan `/MT` con el LLVM oficial 21.1.8.
  - tictactoe da 384/822/0 y sqlite da 22.808/103.944.
  - En los dos casos la base tiene **el mismo contenido** que la del build `/MD` de vcpkg: nodos, aristas y ubicaciones.
  - El 383/819 del plan es de octubre. Hoy el build de vcpkg también da 384/822 (ver §4).
- **GUI con Qt oficial:** compila y arranca. El binario quedó listo para el recorrido manual del doc 37 §1.3 (§6).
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

Windows: 16 hilos, VS 2026 (MSVC 14.51), Ninja, Release, cada medida desde un directorio de build vacío. Las primeras medidas de `prebuilt-embedded` (325 s de build) y de `prebuilt-cxx-mt` se tomaron con carga concurrente en la máquina, así que se repitieron con la máquina tranquila; las tablas muestran las repetidas.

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
