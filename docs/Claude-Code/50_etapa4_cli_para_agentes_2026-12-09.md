# 50 — Etapa 4: la CLI para agentes (09/12)

Rama `feat/agent-cli`, salida de `master` `4299ab14` (la etapa 3 completa). El objetivo es que
un agente use Sourcetrail sin la GUI: indexar, escribir proyectos y consultar relaciones con
filas que un programa lee, y códigos de salida reales.

## 1. Auditoría del estado (09/12)

| Punto | Estado antes de la etapa |
|---|---|
| `sourcetrail_cli` | Sólo indexa: `sourcetrail_cli [opciones] <proyecto>`. Sale con 0 siempre, también si el proyecto no existe o el indexado falló (`main.cpp:207`). |
| Consultas | No hay en el CLI. La skill `srctrl` las hace en bash con `sqlite3`: decodifica `NameHierarchy` en SQL (unas 40 líneas de `CASE` y un CTE recursivo) y repite a mano los números de `NodeType` y `EdgeType`. Necesita `sqlite3` en el PATH o `SRCTRL_SQLITE`. |
| Proyectos | `srctrl-index` escribe el `.srctrlprj` con un heredoc de XML y comprueba el resultado contando archivos con `srctrl`, porque el CLI no avisa si falló. |
| Servicios de la etapa 3 | `IndexingProgress` (el resumen del indexado) existe pero nadie lo provee en la CLI. `QueryService` y `CommandRegistry` quedaron para esta etapa (doc 49, 3c). |
| Opciones | `CliOptionRegistry` (plugin `cli-options`): `--refresh`, `--threads`, `--java-heap`, `--python-shallow`, `--help`. Sigue igual. |
| Code-indexer de Mirai | Verbos `index`, `find`, `show`, `members`, `refs`, `callers`, `callees` (con `depth` hasta 5), `outline`, `stats`, `sql`. Filas de uso: `symbol`, `kind`, `file`, `line`, `depth`. Ambigüedad de nombre corto: error con candidatos. |

## 2. Diseño

- **`CommandRegistry`** (`utility/commandline/CommandRegistry.h`, core): un comando es
  `{nombre, resumen, run(CommandContext)}`. Los registra un plugin como efecto reversible; el
  último registrado con un nombre gana, así que otro plugin puede reemplazar uno. El
  `CommandContext` trae los argumentos, la salida y `bootstrap()`: los comandos que sólo leen una
  base no cargan los plugins de lenguaje (ni Application), y los que los necesitan lo piden.
- **Plugin `cli-commands`** (`project/CliCommands.cpp`): `index`, `query`, `project`, `languages` y
  `plugins`. Lo carga `src/cli/main.cpp` al lado de `cli-options`; no está en `CliPlugin.cpp` para
  que el test independiente de opciones (`cli_options_test`, que no linkea el core) siga igual.
- **`RowWriter`**: una fila es una lista ordenada de campos `{clave, valor, número}`. En texto,
  los valores van separados por ` | ` y un `file` seguido de `line` se escribe `archivo:línea`
  (vacío si no hay archivo), que es exactamente la salida de `srctrl`. Con `--json`, un objeto por
  línea (JSON Lines), con los números sin comillas. El core no suma nlohmann: el JSON de salida
  es plano y lo escribe `RowWriter`.
- **`QueryService`** (`data/query/QueryService.h`, core): abre la base en sólo lectura
  (`SQLITE_OPEN_READONLY`; una ruta inexistente falla en vez de crear el archivo), arma la tabla
  temporal `sym(id, kind, qname, sig)` decodificando cada nombre una vez con `NameHierarchy`, y
  corre las mismas consultas SQL que `srctrl`, con los parámetros ligados en vez de pegados en el
  texto. Así la salida es la misma, y el SQL sigue sirviendo a `sql`.
- **Fin de línea LF también en Windows**: `main` pone `stdout` en modo binario. En modo texto el
  CLI escribía `
`, y un script que compara filas (`test "$(srctrl ...)" = ...`) fallaba por
  el `
`, cosa que la prueba del CI detectó.
- **Códigos de salida** (`commandline::ExitCode`), iguales en todos los comandos: 0 ok, 1 falló o
  no hubo filas, 2 uso, 3 indexado con errores del indexador.
- **`index`**: el flujo de antes, con un `IndexingProgress` provisto que guarda el resumen. Sin
  resumen (el proyecto no se pudo cargar), con `Failed`, `NoSourceGroups` o interrumpido: 1. Con
  errores del indexador: 3. Un proyecto inexistente sale con 1 antes de arrancar el core. La forma
  vieja (`sourcetrail_cli [opciones] <proyecto>`) sigue siendo `index`.

- **El Proxy de la GUI** (`SourceGroupProxy`, C/C++ y Java a través del CLI cuando la GUI no
  tiene esos plugins) corre `sourcetrail_cli index --exit-zero-on-errors <proyecto>`. Lo corre
  como comando externo, y `TaskExecuteCustomCommands` toma un código distinto de 0 como un error
  fatal "the indexer command failed": con el 3, un proyecto con errores comunes de C++ sumaba ese
  error falso. Los errores ya están en la base. Una falla real (1) sí cuenta como error, cosa que
  antes no pasaba porque el CLI salía siempre con 0.
- **Quien esperaba 0 siempre**: el CI de `cxx-inline-asm` (`plugins/cxx/lib/tests/inline_asm/run.py`)
  indexa fixtures con un error esperado; ahora espera 3 en esos y 0 en los demás (commit en
  `sourcetrail-plugin-cxx`). `dtor_cfg/run.ps1` sólo muestra el código.

## 3. Comandos

```
sourcetrail_cli index [--refresh=all|updated] [--threads=N] [--java-heap=MB] [--python-shallow]
                [--exit-zero-on-errors] <proyecto>
sourcetrail_cli query <base> stats|find|show|callers|callees|refs|members|outline|sql [nombre]
                [--limit N] [--depth N] [--in <ruta>] [--json]
sourcetrail_cli project new <proyecto> --lang python|odin|rust|csharp --source <dir>... [--ext .x...] [--name N]
sourcetrail_cli project new <proyecto> --cdb <compile_commands.json> --header <dir>... [--name N]
sourcetrail_cli project show <proyecto> [--json]
sourcetrail_cli project types [--json]
sourcetrail_cli languages [--json]
sourcetrail_cli plugins [--json]
```

- `find`, `callers`, `callees`, `refs`, `members` y `sql`: los de `srctrl`, con la misma
  coincidencia de nombres (entero, o final después de `::` o `.`, con mayúsculas).
- `show` (nuevo): los símbolos que coinciden y su definición.
- `outline` (nuevo): lo que un archivo define, por línea. El archivo es la ruta o su final con
  `/`; si más de uno termina igual, falla con la lista. Un símbolo es del archivo donde está su
  definición, con el mismo criterio que `find` y que la GUI (`getNodeIdToParentFileMap`): el
  scope si tiene, si no el token. Sólo definiciones explícitas.
- `--depth N` (1 a 5, `callers` y `callees`): cada símbolo una vez, en el primer nivel que lo
  alcanza (como Mirai); la fila suma `depth`. Con 1 la salida es la de `srctrl`.
- `sql`: una sola sentencia que lee (`sqlite3_stmt_readonly`); sin `--limit`, 100.000 filas.
- `stats`: etiquetas en inglés (`files`, `indexed files`, `nodes`, `edge <tipo>`, `errors`,
  `fatal errors`). Es la única salida que cambia respecto de `srctrl`, que las tenía en español y
  juntaba los fatales en `errores (fatales) | N (M)`.
- `project new` escribe el mismo XML que el heredoc de `srctrl-index` (versión 8, un source
  group) y valida el lenguaje; `project show` lo lee con los plugins cargados.

**Diferencias con el code-indexer de Mirai.** Mismos verbos y las mismas claves de fila
(`symbol`, `kind`, `file`, `line`, `depth`). Un nombre corto ambiguo no falla: trae todos los
homónimos, como `srctrl`, y la columna del nombre calificado los separa. Las rutas son las que
guardó el indexador (absolutas), no relativas a una raíz.

## 4. La skill

- `srctrl` es ahora `sourcetrail_cli query`: traduce la ruta de la base para un CLI de Windows
  (`cygpath`, o `/mnt/<unidad>` en WSL) y hace `exec`. No necesita `sqlite3`.
- `srctrl-index` escribe el proyecto con `project new`, indexa con `index` y usa su código de
  salida (3 avisa los errores del indexador sin fallar; 1 corta); cuenta los archivos indexados
  con `query ... sql`.
- `SKILL.md` y `references/indexar.md` describen el CLI como la única dependencia.

## 5. Verificación

- **Equivalencia con `srctrl`** (el script viejo, bash + `sqlite3`, contra `sourcetrail_cli
  query`), con la salida ordenada línea por línea en los dos lados: 1.077 casos sin ninguna
  diferencia sobre las bases de los gates (tictactoe 439, odin-sample 175, tutorial-py 463). Cada
  base aporta sus nombres con aristas (función, método, clase, struct, módulo, campo, global,
  enum), consultados enteros y por su final con `callers`, `callees`, `refs` y `members`, más
  `find` por subcadena. En Unreal (`ue-gi`, 82.722 nodos), `callers Update` da lo mismo en
  2,6 s contra 4,4 s de `srctrl` (decodificar los nombres en C++ es más rápido que en SQL).
  Una muestra de Unreal centrada en plantillas (nombres con `<`, el caso que en `srctrl` pasaba
  por el CTE recursivo) más uno de cada 997 nodos: 125 casos, sin diferencias.
- **Códigos de salida**, a mano y en el CI: indexar tutorial-py da 0; un proyecto inexistente, 1;
  una opción desconocida, 2; un `.py` con un error de sintaxis, 3 (la base tiene 1 error). La forma
  vieja sin subcomando sigue dando 0. `query`: 1 sin filas, con base inexistente, con una
  sentencia que escribe o con un `outline` sin archivo; 2 con uso incorrecto.
- **Tests** (`CliCommandsTestSuite`, en `Sourcetrail_test`): `RowWriter` en texto y JSON, el
  parser de argumentos, el registro de comandos y `QueryService` sobre una base armada con
  `SqliteIndexStorage` (callers, callees, members, show, find, outline, refs, `--depth`, `--limit`,
  `sql` de sólo lectura, archivo inexistente).
- **CI**: un paso nuevo en `prebuilt-embedded` (Windows), después de indexar odin-sample: compara
  `srctrl` con el CLI, revisa las filas JSON de `callers greet`, los códigos de salida, `project
  new/show`, `index` y `srctrl-index src odin`.

## 6. Pendiente

- Las opciones `--java-heap` y `--python-shallow` siguen en `cli-options` (el plan las movía a
  sus plugins en la etapa 3 y quedaron).
- `query` sobre la base de Unreal (`D:\RE-estudiar\ue-index`) y ripgrep, para medir el tiempo de
  armar `sym` en C++ contra el SQL de `srctrl`.
- Conectar el code-indexer de Mirai como plugin de Sourcetrail (verbos ya alineados).
