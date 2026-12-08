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
- **Riesgo anotado.** `globalHost()` y `PluginProfileRegistry::instance()` son `inline` con un
  `static` adentro: en Windows cada módulo (exe, DLL del core, plugin) tiene su propia copia.
  Hoy todo el que los usa vive en el core, así que hay una sola. El Bootstrap vive en el core
  por eso mismo.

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
