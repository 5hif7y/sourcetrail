# 49 — Etapa 3: núcleo mínimo y servicios como plugins (08/12)

Rama `feat/plugin-services`, salida de `master` `3e64f1f8`. Este doc es la auditoría de
arranque y el diseño por subetapas. Se actualiza a medida que cada subetapa entra.

## 1. Auditoría del estado (08/12)

Contra lo que decía el plan del 02/12, verificado en el código de hoy:

| Punto del plan | Estado real |
|---|---|
| Arranque triplicado | Sí. `cli/main.cpp:160-183`, `app/main.cpp:130-142` y `lib_api/libsourcetrail.cpp:56-83` repiten la misma secuencia: `loadPlugins`, módulos Custom y Python a mano, `ensureOdinPluginLoaded`, `ensureScipPluginLoaded` y (app, API) Proxy. |
| "A la CLI le falta el Proxy" | **Es intencional, no un defecto.** `SourceGroupProxy` indexa C/C++ y Java delegando en `sourcetrail_cli` (`SourceGroupProxy.cpp:30-40`). Si la CLI lo cargara y no tuviera el plugin `cxx`, se llamaría a sí misma en bucle. La CLI no lo carga y el Bootstrap lo mantiene así. |
| `ensure*` con `static bool` | `CorePlugin`, `CliPlugin`, `OdinPlugin`, `ScipPlugin`. Python y Custom ni siquiera son manifiestos: son `addModule` directos. |
| `SourceGroupType` enum cerrado | Sí, 16 valores (`SourceGroupType.h:10-29`), usado en 54 archivos. `ProjectSettings::getAllSourceGroupSettings` (`ProjectSettings.cpp:152-214`) es un `switch` con Java detrás de `#if BUILD_JAVA_LANGUAGE_PACKAGE`: los settings de Java viven en el core. |
| `SourceGroupFactoryModuleProxy` | Su `supports` es otro `switch` con los tipos de C/C++ y Java escritos a mano. |
| `LanguageRegistry` | Singleton `instance()` con los lenguajes cargados en el constructor (`LanguageRegistry.cpp:13`). Ya tiene `registerLanguage`/`registerSourceGroupType`, que sólo usan los tests. |
| `ApplicationSettings::getInstance` | 63 usos en `lib_gui`, 23 en el core (`component` 11, `project`/`data`/`app` 4 cada uno) y 12 en los plugins `cxx`/`java`. |
| `hasGUI` | Quedan sólo en `Application` y `Project` (`Project.cpp`). |
| Perfiles | `PluginProfileRegistry` existe, pero sólo con la lista negra de `SOURCETRAIL_DISABLE_PLUGINS`. No hay perfiles con nombre. |
| JSON en el core | El core no incluye nlohmann (`cmake/deps/json.cmake:3`). Los perfiles declarativos van en C++ para no sumar una dependencia al core; un archivo JSON opcional queda para cuando entre la CLI de la etapa 4, que sí usa JSON. |

## 2. Subetapas

Cada una es una serie de commits chicos. Después de cada subetapa corren los gates
(§3).

- **3a. Bootstrap único.** `st::plugin::bootstrap(BootstrapOptions)` en el core reemplaza las
  tres secuencias de arranque. Custom, Python y Proxy pasan a ser manifiestos como Odin y SCIP.
  El host (CLI, desktop o API) decide si entra el Proxy. Se borran los `ensureOdin/Scip`.
- **3b. Tipos de source group registrables.** Un `SourceGroupTypeRegistry` con ids string
  (los mismos strings que ya se guardan en el `.srctrlprj`). Cada plugin registra su tipo
  con una fábrica de settings y otra de source group. El `switch` de `ProjectSettings` y el
  de `SourceGroupFactoryModuleProxy` pasan a consultar el registro. El enum queda como alias de
  migración mientras los 54 archivos se mudan.
- **3c. Servicios en el contexto.** `SettingsProvider`, `StorageProvider`, `QueryService`,
  `ProgressSink` y `IndexerTransport` se publican con `ctx.provide` y se piden con `inject`.
  Primero el core y los plugins `cxx`/`java`; la GUI sigue con `ApplicationSettings` hasta el
  final.
- **3d. Presentación fuera del core.** `component/`, `ColorScheme` y `GraphViewStyle` a
  `lib_presentation`; `hasGUI` reemplazado por un servicio de capacidades.
- **3e. Código de lenguaje fuera del core.** Settings, módulos y detectores de cada lenguaje a
  su plugin. Odin, SCIP y Python a repos propios como submódulos.
- **3f. Perfiles con nombre y writer.** Perfiles `embedded`, `desktop` y `agent`; renombre a
  `sourcetrail_writer` con alias.
- **3g. Bugs de indexado externo.** Aristas perdidas en Python paralelo y ocurrencias perdidas
  en `Storage::inject` (doc 42 §7).

## 3. Gates

- `ctest` del build `tests-desktop` (784 tests) en verde.
- Conteos: tictactoe 381/819/0, odin-sample 32/42/0, tutorial-py 103/394/0 con `--threads=1`.
- CI completo en verde antes de pedir el merge a `master`.

## 4. Bitácora

### 3a. Bootstrap único

- `src/lib/project/Bootstrap.{h,cpp}`: `st::plugin::bootstrap(BootstrapOptions)` con el host
  (`Indexer`, `Cli`, `Desktop`, `Api`), el directorio de plugins y un gancho para los plugins
  que el programa linkea estáticos (el `cxx` de la CLI embebida).
- La secuencia es la de antes, en un solo lugar: plugins dinámicos, estáticos, y después los
  manifiestos `custom-command`, `python`, `odin` y `scip`. `cli-proxy` va último y sólo en
  `Desktop` y `Api`. `Indexer` carga sólo los plugins de lenguaje.
- `makeSourceGroupModuleManifest` reemplaza el código repetido de `OdinPlugin` y `ScipPlugin`.
  Se borraron `ensureOdinPluginLoaded` y `ensureScipPluginLoaded`.
- El proceso indexador (`src/indexer/main.cpp`) era un cuarto arranque que el plan no
  contaba; también pasa por `bootstrap`.
- **Riesgo anotado, y resuelto en la 3c.** `globalHost()` y `PluginProfileRegistry::instance()`
  eran `inline` con un `static` adentro: en Windows cada módulo (exe, DLL del core, plugin) tenía
  su propia copia. Ver "Un solo host por proceso" abajo.

### 3b. Registro de tipos de source group

- `SourceGroupTypeRegistry` (`settings/source_group/`): un descriptor por tipo con id, nombre,
  nombre del asistente, lenguaje, si el proxy lo puede delegar a la CLI y la fábrica de
  settings. `allocateType()` da valores fuera del enum para tipos que agregue un plugin.
- Los metadatos de los 13 tipos del core están en `SourceGroupTypeBuiltins.cpp`; las fábricas,
  en `SourceGroupTypeSettingsFactories.cpp`, separadas para que el test independiente del
  registro no necesite las clases de settings.
- Pasan a consultar el registro: las cuatro funciones de strings de `SourceGroupType.cpp`
  (eran 4 `switch` y una cadena de `if`), el `switch` de `ProjectSettings::getAllSourceGroupSettings`,
  el de `SourceGroupFactoryModuleProxy::supports` y el mapeo tipo → lenguaje, que estaba
  duplicado en `LanguageRegistry` y ahora sale del descriptor.
- Comportamiento conservado: `CXX_VS` y Java sin el paquete Java cargan como unloadable; Java
  conserva sus nombres sin el paquete.
- Sin tocar todavía: el `switch` del asistente de proyecto (`QtProjectWizard.cpp`, 14 casos) y
  los `supports` de cada módulo de fábrica, que son de un solo tipo.
- Test: `language_registry` (independiente, también en CI) suma el registro: 13 tipos, el
  flag del proxy, nombres legados y un tipo dinámico que se registra y se quita.
- Verificado: 774 de 784 unit tests pasan; 5 se saltean por diseño y 5 de Gradle fallan sólo
  acá, por el JDK 25 local, igual que en el doc 48. Gates con `--threads=1`: tictactoe
  381/819/0, odin-sample 32/42/0 y tutorial-py 103/177/0, idénticos a las bases de referencia.
  tutorial-py necesita un Python con `jedi`; para el gate se usó un venv aparte
  (`build/pyidx-venv`) con el `requirements.txt` del indexador, sin tocar el Python del sistema.

### 3c. Servicios: primero la configuración de indexado

- **Cómo llegan los servicios a los plugins.** Los plugins `cxx` y `java` son DLLs que linkean
  el core por la ABI de C++, así que llaman funciones exportadas del core. Un servicio es,
  entonces, una función exportada del core que lo resuelve en el contexto de `globalHost()`
  (el del core). La C ABI v1 no necesita cambiar.
- `Context::find<T>(key)` (nuevo): como `require`, pero devuelve `nullptr` en vez de lanzar, y
  comparte la propiedad con quien lo provee.
- `IndexingSettings`: la interfaz con lo que el indexado lee (encoding, tab, logging, hilos,
  multiproceso, rutas de headers y frameworks, Java, JRE y Maven). `ApplicationSettings` la
  implementa. `st::services::indexingSettings()` devuelve la que un programa haya provisto con
  la clave `indexing-settings`, o `ApplicationSettings` si nadie la proveyó (GUI y tests).
- Pasan al servicio: `PersistentStorage` (4 usos), `Project` (4), y en los plugins
  `SourceGroupCxxCdb`, `SourceGroupCxxEmpty`, `SourceGroupCxxCodeblocks`, `CodeblocksProject`,
  `ASTConsumer`, `CxxParser`, `IncludeProcessing`, `JavaEnvironmentFactory`, `JavaParser`,
  `SourceGroupJavaMaven` y `utilityJava`. Los plugins de lenguaje ya no nombran
  `ApplicationSettings`.
- Para qué sirve ya: la CLI de la etapa 4 podrá indexar con la configuración de sus opciones,
  sin leer ni escribir el `ApplicationSettings.xml` del usuario. Eso también permite que los
  tests dejen de escribir la ruta de Java en ese archivo (efecto lateral del doc 48).

### 3c, segunda parte: progreso del indexado y un solo host por proceso

- **Un solo host por proceso.** `globalHost()` y `PluginProfileRegistry::instance()` pasaron a
  `PluginHost.cpp`, exportadas del core (`SOURCETRAIL_PLUGIN_HOST_API`, en `PluginExport.h`
  para que los tests independientes de plugins no necesiten el resto del core). Antes, con la
  definición `inline`, había un defecto que ya existía: `UiPlugin` (`lib_gui`, linkeado en
  el exe) cargaba su plugin en el host del exe y no en el del core, donde están los demás. Y
  un servicio que proveyera un programa no le llegaba al core. El test `ServicesTestSuite`
  lo comprueba: provee desde el exe de test y lo lee la DLL del core.
- **`IndexingProgress`** (`data/indexer/`): `started`, `progress(percent)` y
  `finished(IndexingSummary)`. El resumen trae el resultado (`Indexed`, `NothingToRefresh`,
  `NoSourceGroups`, `Failed`), archivos indexados y totales, errores (total y fatales), si se
  interrumpió, el tiempo y el texto de estado. Lo reportan `Project` (inicio, y "nada que
  refrescar" o "ningún source group cargó"), `TaskBuildIndex` y `TaskExecuteCustomCommands`
  (progreso) y `TaskFinishParsing` (fin, o falla por excepción). Sin un receptor provisto, no
  hace nada. La CLI lo va a usar en la etapa 4 para sus códigos de salida; hoy sigue
  devolviendo 0.
- **Queda para después:** `StorageProvider` (el esquema v25 en un solo lugar) va con el writer
  en la 3f; `QueryService` y `CommandRegistry` se diseñan con la CLI de la etapa 4, que es quien
  los usa.
- Verificado: los tests nuevos pasan, los gates no cambian y la GUI arranca en offscreen
  (`QT_QPA_PLATFORM=offscreen`, sin ventana) y sigue viva a los 12 s.

### 3g. Bugs de indexado externo: ya estaban cerrados

El plan los listaba como pendientes, pero los dos se arreglaron el 03/12 (doc 46):

- **Aristas perdidas en Python paralelo.** tutorial-py da hoy 103/177/0 y 276 ocurrencias con 1,
  2 y 4 hilos, idéntico en los tres casos. La pérdida venía de fallas silenciosas del indexador
  (jedi o numbat ausentes) que el doc 46 hizo visibles y corrigió.
- **Ocurrencias perdidas en `Storage::inject`** ("New occurrence location id could not be
  found"). Lo arregló `e499576a`: `inject` comparaba filas por contenido y no mapeaba los ids de
  las repetidas. Tiene test de regresión en `SqliteIndexStorageTestSuite`
  ("storage inject keeps the occurrences of rows an external writer repeats").

### 3f. Perfiles con nombre y el writer

- **Perfiles.** El Bootstrap define `desktop` (todo), `embedded` (sin `cxx`, `java` ni `ui`, la
  composición del build embebido) y `agent` (sin `ui` ni `cli-proxy`, con todos los lenguajes).
  Se eligen con `BootstrapOptions::profile` o `SOURCETRAIL_PROFILE`; `SOURCETRAIL_DISABLE_PLUGINS`
  sigue mandando sobre los dos. **Defecto previo:** `SOURCETRAIL_DISABLE_PLUGINS` estaba
  documentada pero no hacía nada, porque nadie llamaba a `loadFromEnvironment()`. Un plugin
  que el perfil deja afuera ahora se registra como "Skipped", no como ERROR. Un plugin linkeado
  estático (el `cxx` de la CLI embebida) no pasa por el host y ningún perfil lo bloquea.
  Verificado: con `SOURCETRAIL_PROFILE=embedded`, la CLI de escritorio salta `cxx` y `java`, y
  tictactoe da 0 nodos, como corresponde a esa composición.
- **Los perfiles quedan en C++, no en JSON.** El core no incluye nlohmann (§1); un archivo de
  perfiles tiene sentido cuando la CLI de la etapa 4, que sí usa JSON, permita elegirlos.
- **Writer renombrado.** `src/odin_writer` → `src/writer`, `sourcetrail_odin_writer` →
  `sourcetrail_writer` (DLL, `.lib`, header, target y directorio de build `build/writer`).
  Lo usan Odin, Rust (`scip2sourcetrail`) y C# (`Sodb.cs`). Actualizados: CMake
  (`cmake/odin_indexer.cmake`), `build.ps1` y `run_tests.ps1` de Odin, `main.odin`, `build.rs`,
  `writer.rs`, `build.ps1` de SCIP, `Sodb.cs`, el `.csproj` de prueba, el CI, `README.md`,
  `BUILD_PREBUILT.md` y `.gitignore`. Compatibilidad por un release: el header
  `sourcetrail_odin_writer.h` incluye el nuevo, y el target de CMake `sourcetrail_odin_writer`
  es un alias. Los docs históricos conservan el nombre viejo.
- **El esquema, comparado.** `scripts/check_writer_schema.py` compara tablas, columnas (nombre,
  tipo, NOT NULL, clave primaria) y `storage_version` de una base del core con una del writer.
  **Encontró una diferencia real:** el writer creaba `filecontent` con `id INTERGER` (errata de
  SourcetrailDB) y sin `PRIMARY KEY`; el core usa `id INTEGER` con `PRIMARY KEY(id)`. El writer
  vendorizado ahora la crea igual que el core (anotado en `README-VENDOR.md`); como inserta el
  contenido de cada archivo una sola vez, la clave no choca. Un paso nuevo del CI
  (`prebuilt-embedded`, Windows) corre el indexador Odin directo sobre odin-sample y compara su
  base con la del core.
- **Defecto previo en los scripts de Odin.** `build.ps1` no copiaba la DLL del writer junto al
  exe de `build/odin_indexer`, y `run_tests.ps1` sólo la copiaba si faltaba: después de cambiar
  el writer, los tests locales corrían con la DLL vieja (así pasaron, en falso, con la errata
  todavía en la DLL). Ahora `build.ps1` la copia siempre y `run_tests.ps1` la refresca si el
  writer es más nuevo.
- **No unificado:** el esquema sigue escrito en dos lugares (`SqliteIndexStorage` y el
  `DatabaseStorage` vendorizado). Unificarlo exige que los dos usen el mismo DDL; queda como
  pendiente, con el chequeo del CI como red mientras tanto.
- Verificado: ABI del writer 1/1, Odin 11/11, `scip2sourcetrail` 37/37 (24 + 11 + 2), gates
  381/819/0, 32/42/0 (1 y 4 hilos) y 103/177/0.

### 3d. La presentación sale del core

- **Inventario.** Fuera de `component/`, el core sólo usaba: `TabIds` (en 40 mensajes y en el
  scheduler), `DialogView` (el puerto de diálogos del indexado), `CodeScrollParams` y
  `CodeSnippetParams` (dos structs de un mensaje), y en `Application.cpp` la fábrica de
  vistas, `MainView`, el estilo (`GraphViewStyle`, `ColorScheme`) y el controlador del IDE.
- **Se quedan en el core**, movidos con `git mv`: `TabIds` a `utility/messaging`,
  `DialogView` a `app/` (su implementación base es la de los programas sin GUI) y los dos
  structs a `utility/messaging/type/code`.
- **`ApplicationView`** (`app/ApplicationView.h`): la interfaz con los 13 métodos que
  `Application` usaba de `MainView`, más `initialize` y `loadStyle` (estilo) y `setup` (vista
  principal y comunicación con el IDE). `Application::createInstance(view)` recibe una o
  ninguna; reemplaza a `createInstance(ViewFactory*, NetworkFactory*)`. Los llamados a la
  vista se protegen con `if (m_view)`; antes, `MessageCloseProject` sin GUI desreferenciaba un
  puntero nulo.
- **`src/lib_presentation`** (target `Sourcetrail_presentation`, estático, sin Qt): todo
  `component/` (controladores, interfaces de vistas, `ComponentManager`, fábricas),
  `ColorScheme`, `GraphViewStyle` y `PresentationApplicationView`, que implementa
  `ApplicationView` con `ViewFactory` y `NetworkFactory`. Lo linkean `lib_gui` y los recursos
  Qt; sólo se compila con `BUILD_GUI`. La CLI, la API y el indexador ya no lo compilan ni lo
  linkean.
- `Application::loadSettings()` sigue pública (la usa la ventana de preferencias) y aplica el
  estilo a la vista de la instancia, si hay.

### 3e. Los lenguajes a repos propios, como submódulos (Odin, SCIP y Python)

Decisión del usuario (08/12): la configuración de cada lenguaje se va al repo de su plugin, y
Sourcetrail incluye esos repos como submódulos. La GUI la sigue compilando desde el submódulo,
así que puede abrir cualquier proyecto aunque el plugin pesado no esté cargado.

- **Repos** (públicos, como el fork), con la historia rescatada de sus rutas viejas
  (`git filter-repo`):
  - [`5hif7y/sourcetrail-plugin-odin`](https://github.com/5hif7y/sourcetrail-plugin-odin):
    `src/` (configuración, módulo de fábrica, manifiesto), `indexer/` (el indexador nativo,
    antes `src/odin_indexer`), `cmake/indexer.cmake` y `fallback/` (el indexador Python de
    respaldo, antes `bin/app/data/python/SourcetrailOdinIndexer`).
  - [`5hif7y/sourcetrail-plugin-scip`](https://github.com/5hif7y/sourcetrail-plugin-scip):
    `src/` y `converter/` (`scip2sourcetrail`, antes `src/scip2sourcetrail`).
  - [`5hif7y/sourcetrail-plugin-python`](https://github.com/5hif7y/sourcetrail-plugin-python):
    `src/` (con un manifiesto nuevo; antes era parte del Bootstrap) e `indexer/`
    (SourcetrailPythonIndexer, antes `bin/app/data/python/SourcetrailPythonIndexer`).
- **Submódulos** en `plugins/<id>`, con URL https en `.gitmodules` (para clonar sin claves; por
  SSH se usa `insteadOf` en el comando, como vcpkg, doc 48). CMake corta con un mensaje claro si
  falta alguno. El CI inicializa los tres en cada job.
- **El core ya no los nombra.** Cada plugin aporta la fábrica de configuración de sus tipos al
  registro (`replaceSettingsFactory`, que se deshace al descargarse) y el asistente de la GUI la
  usa en vez de un `switch`. `src/builtin_plugins` linkea las bibliotecas de los plugins y lista
  sus manifiestos; la CLI, la app y la API se los pasan al Bootstrap
  (`BootstrapOptions::builtinPlugins`).
- **El SDK queda en el repo principal**: el core (`Sourcetrail_lib`) y el writer (`src/writer`).
  Los scripts de los plugins y el `build.rs` encuentran el checkout de Sourcetrail subiendo de
  carpeta, o con `-Sourcetrail` / `SOURCETRAIL_ROOT` cuando el plugin está suelto. Los tests de
  cada plugin corren en el CI de Sourcetrail, con el core al que pertenecen.
- **El deploy no cambia**: los indexadores Python siguen en `app/data/python/...` (el fallback de
  Odin importa el `sourcetraildb.py` del plugin de Python desde ahí).
- Verificado: el contenido de cada submódulo es idéntico al de la carpeta que reemplaza (salvo
  README, licencia y `.gitignore`); gates iguales (tictactoe 381/819/0, odin-sample 32/42/0,
  tutorial-py 103/177/0, ripgrep por SCIP 7.083/40.618/1); con Odin desactivado odin-sample da
  0; Odin 11/11 y `scip2sourcetrail` 37/37 desde sus rutas nuevas; unit tests sin cambios.
- C/C++ y Java siguieron en la segunda parte (abajo). Con ellos, el repo principal no tiene
  código de ningún lenguaje.

### 3e, segunda parte: C/C++ y Java

Mismo patrón, con tres diferencias que obligaron a cambiar el core primero:

- **Un registro de prefillers.** `ApplicationSettingsPrefiller` ya no nombra a Java ni a C/C++:
  tiene `addPrefiller(id, función)` (devuelve el deshacer) y `prefillPaths` corre los
  registrados. Los detectores de Java, JRE, Maven y headers/frameworks de C/C++ se van con sus
  plugins, junto con `utilityPathDetection`, partido en `utilityCxxPathDetection` y
  `utilityJavaPathDetection`. Por eso la CLI y `lib_api` llaman a `prefillPaths` **después** del
  Bootstrap (la app ya lo hacía). Los campos de `ApplicationSettings` (ruta de Java, Maven,
  headers) quedan en el core: son claves del archivo de configuración del usuario, y moverlas
  cambiaría su formato.
- **Una sola copia de la configuración.** La usan tres consumidores: el core al leer proyectos,
  los plugins DLL (`sourcetrail_cxx_plugin`, `sourcetrail_java_plugin`) y las páginas del
  asistente de la GUI. Con el core compartido (desktop), `sourcetrail_plugin_cxx` y
  `sourcetrail_plugin_java` son DLLs propias (`sourcetrail_cxx_settings`,
  `sourcetrail_java_settings`) en `app/`, al lado del core; con el core estático (embebido,
  `cxx-mt`) son estáticas. Así un `dynamic_cast` entre módulos ve una sola clase.
- **Configuración e indexador separados.** Cada plugin tiene dos partes:
  - `settings/`: la configuración, los detectores y el manifiesto `cxx-settings` /
    `java-settings`, que registra fábricas y prefillers con efectos reversibles. Lo cargan todos
    los programas, también el perfil embebido, que desactiva los indexadores `cxx` y `java` pero
    tiene que poder leer esos proyectos. Sin el paquete de Java, los tipos Java quedan sin
    fábrica (descargables), igual que antes.
  - `lib/`: el indexador de siempre (`Sourcetrail_lib_cxx`, `Sourcetrail_lib_java`), que ahora
    linkea su `settings/`. Java trae además `java_indexer/` (el jar de Maven) y `data/` (el
    script de Gradle, antes `bin/app/data/java`).

Los tests (`Sourcetrail_test`) no tienen Bootstrap: `test_main` llama a `registerCxxSettings()` y
`registerJavaSettings()`. Las suites de C++ y Java siguen en `src/test` porque comparten el
`main` y los datos de `bin/test` con el resto.

- **Repos y submódulos:**
  - [`5hif7y/sourcetrail-plugin-cxx`](https://github.com/5hif7y/sourcetrail-plugin-cxx) (293
    commits rescatados): `settings/`, `lib/` (antes `src/lib_cxx`).
  - [`5hif7y/sourcetrail-plugin-java`](https://github.com/5hif7y/sourcetrail-plugin-java) (195
    commits): `settings/`, `lib/` (antes `src/lib_java`), `java_indexer/` y `data/gradle`.
  - Entran como `plugins/cxx` y `plugins/java`, con el mismo `.gitmodules` https que los otros
    tres; el CI los inicializa en cada job. Esto contradice el plan original, que dejaba `cxx` y
    `java` en el repo principal porque dependen de la ABI C++ del core. Siguen dependiendo de
    ella: el submódulo fija el commit, y un cambio del core que los rompa se ve en el CI de
    Sourcetrail, que los compila juntos.
- **Verificado:**
  - El contenido de cada submódulo es idéntico al de la carpeta que reemplaza (salvo README,
    licencia y `.gitignore`).
  - El build `tests-desktop` compila, y `app/` trae `sourcetrail_cxx_settings.dll` y
    `sourcetrail_java_settings.dll`.
  - Los gates no cambian: tictactoe 381/819/0, odin-sample 32/42/0 y tutorial-py 103/177/0.
  - `ctest`: 782/787. Las 5 fallas son las de Gradle con el JDK 25 local, que ya fallaban
    antes del cambio.
