# Armar la base

El lenguaje lo resuelve el indexador de Sourcetrail. `srctrl-index` solo escribe el `.srctrlprj`
y corre el CLI (`sourcetrail_cli --refresh=all`); lo mismo se puede hacer desde la interfaz de
Sourcetrail, que además arma proyectos Java (Maven, Gradle). La base sale con el mismo esquema
para cualquier lenguaje.

| Lenguaje | Qué necesita el indexador | Comando |
| --- | --- | --- |
| C y C++ | un `compile_commands.json` (los flags de cada archivo) | `srctrl-index cdb <json> <carpeta> <nombre> --headers <src>` |
| C y C++ sin build que lo exporte | la carpeta de fuentes; el JSON lo arma `synth_cdb.py` | `srctrl-index synth <fuentes> <carpeta> <nombre> [-- <opciones>]` |
| Python | la carpeta de fuentes y los paquetes de `requirements.txt` del indexador (numbat 0.1.x) | `srctrl-index src python <fuentes> <carpeta> <nombre>` |
| Odin | la carpeta de fuentes | `srctrl-index src odin <fuentes> <carpeta> <nombre>` |
| Rust | la carpeta de `Cargo.toml`, `rust-analyzer` y `scip2sourcetrail` | `srctrl-index src rust <crate> <carpeta> <nombre>` |
| C# | la carpeta de la `.sln`/`.csproj`, `scip-dotnet` y `scip2sourcetrail` | `srctrl-index src csharp <proyecto> <carpeta> <nombre>` |
| Java | un proyecto Maven o Gradle | desde la interfaz de Sourcetrail |

Probado con el CLI de este repo: `cdb`, `src python` y `src odin` el 2026-10-21, con `callers`
correctos sobre un proyecto chico de cada lenguaje; `synth` el 2026-12-04 sobre las fuentes de
tictactoe, con la misma base que el proyecto configurado a mano (381 nodos, 0 errores).

- La base queda en `<carpeta>/<nombre>.srctrldb`. Agregar la carpeta al `.gitignore`.
- `--threads N`: hilos del indexador (4 por defecto).
- Reindexar solo lo cambiado: `sourcetrail_cli --refresh=updated --threads=4 <carpeta>/<nombre>.srctrlprj`.

## C y C++: el `compile_commands.json`

Sourcetrail indexa C y C++ con Clang, con los mismos flags con los que se compila cada archivo:

| Build | Cómo |
| --- | --- |
| CMake (Ninja o Makefiles) | `cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`; queda en `build/` |
| CMake con Visual Studio | el generador VS no lo exporta: configurar aparte con `-G Ninja` desde un "Developer Command Prompt" |
| Meson | `build/compile_commands.json`, siempre |
| Make u otro | `bear -- make` (Linux/MSYS2), `compiledb make`, o sin compilar: `synth_cdb.py make` |
| MSBuild (`.vcxproj`, `.sln`, `.slnx`) | `synth_cdb.py vcxproj`, sin MSBuild; o la extensión "Clang Power Tools" |
| Keil MDK (`.uvprojx`), IAR (`.ewp`) | `synth_cdb.py keil` / `synth_cdb.py iar` |
| Un log de build (`make V=1`, `ninja -v`) | `synth_cdb.py log <archivo> --dir <carpeta>` |
| Nada de lo anterior (código que no compila, árbol suelto) | `srctrl-index synth` (abajo) |
| Unreal Engine | `scripts/unreal_cdb.py` ([unreal](unreal.md)) |

- No hace falta compilar: alcanza con el JSON y los encabezados generados (protobuf, Qt `moc`,
  `config.h`) en su lugar. Correr antes el paso de generación del build si lo hay.
- `--headers <ruta>` (obligatorio, repetible): las carpetas de encabezados cuyos símbolos se
  guardan. Poner solo el código propio; los de terceros se parsean igual. No hay valor por
  defecto: la carpeta del JSON suele ser `build/`, y la base saldría sin los símbolos de los `.h`.
- Para un subconjunto, filtrar el JSON (una lista de `{directory, command|arguments, file}`):
  indexar todo un motor puede tardar horas. Medida: 66 unidades del renderer de Unreal en 14 min
  con 4 hilos, base de 82 MB.

## Rust y C#: por SCIP

Los indexa el compilador de cada lenguaje: `rust-analyzer scip` en Rust, y `scip-dotnet` (Roslyn)
en C#. Los dos escriben un índice SCIP, y `scip2sourcetrail` lo convierte a la base.

- **Instalar:**
  - `rustup component add rust-analyzer`;
  - un .NET SDK y `dotnet tool install -g scip-dotnet`;
  - `plugins/scip/converter/build.ps1 -AppDir <carpeta del CLI>`, que copia `scip2sourcetrail` a
    `<app>/data/scip`.
- **El índice se genera una vez por refresco**, junto al `.srctrlprj`, como `<nombre>_1.scip`, y se
  regenera cuando cambia una fuente. Tarda unos segundos en un crate chico y bastante más en un
  workspace grande. Los lotes siguientes lo reutilizan.
- **Lo que no indexan:** `target/`, `bin/` y `obj/`. Un `.rs` que ningún crate incluye queda con un
  error no fatal ("not in the SCIP index").
- **Nombres:**
  - Rust: `crate::módulo::Tipo::método()`. Un método de `impl Trait for T` es
    `T::método() (Trait)`.
  - C#: `Namespace.Clase.Método()`. Las sobrecargas llevan `(+1)`, `(+2)`, etc.
- **La biblioteca estándar, los crates de terceros y NuGet** quedan como no indexados: aparecen
  como destino, pero sin cuerpo.
- **En C#, `scip-dotnet` no da el cuerpo de cada definición.** `scip2sourcetrail` lo saca del texto
  (llaves, `=>`, `;`). Las referencias de `using` y de `namespace` cuelgan del archivo.

## WSL

Los scripts aceptan rutas de WSL y de Windows: `/mnt/c/...` se traduce a `C:/...` cuando el
programa es un `.exe`, y una base pedida como `C:/...` se busca en `/mnt/c/...`. No hace falta
`cygpath` (no viene en WSL); sí hace falta un `sqlite3` (el de la distribución sirve) o
`SRCTRL_SQLITE` apuntando a un `sqlite3.exe`. Si la copia de la skill no trae el `.exe` al lado de
`scripts/` (no se versiona), apuntarlo a mano.

- **El CLI puede no salir.** A veces queda vivo después de escribir la base. La base está completa
  cuando `srctrl <base> stats` responde con archivos indexados; ahí se puede terminar el proceso.
- **`rust-toolchain.toml` con un canal que no está instalado.** El indexador corre el
  `rust-analyzer` de rustup, que intenta descargar ese canal. Antes de indexar:
  `rustup override set stable --path <proyecto>` y después `rustup override unset --path <proyecto>`.
- **Workspaces con dependencias git y submódulos.** `cargo fetch` puede quedarse horas en un
  submódulo (por ejemplo el repo de JS de un bundler). El indexador espera ese fetch. Para medir
  una parte del workspace, reemplazar esas dependencias por stubs locales, o indexar un workspace
  que no incluya esos miembros, y restaurar `Cargo.toml`, `Cargo.lock` y los `Cargo.toml` tocados
  al terminar.
- **Memoria.** Un workspace grande se lleva varios GB: `rust-analyzer` sobre 1.600 archivos y
  400.000 líneas tardó unos 7 minutos y dejó una base de 136 MB.

## Comprobar

```sh
<skill>/scripts/srctrl <carpeta>/<nombre>.srctrldb stats
<skill>/scripts/srctrl <carpeta>/<nombre>.srctrldb sql "SELECT message, translation_unit FROM error WHERE fatal = 1 LIMIT 20"
```

- `srctrl-index` falla con "la base no tiene archivos indexados" si el CLI dejó una base vacía
  (necesita `sqlite3` para contarlos). Con `0/N source files indexed` y "Cannot start indexer
  process because executable is missing" en el log, falta `sourcetrail_indexer.exe` junto al CLI
  ([compilar](compilar.md)). Con `0/0`, el proyecto no tenía fuentes o no se pudo leer.
- Errores fatales de includes en C/C++: falta un `-I` o un encabezado generado. Las relaciones de
  las unidades que sí compilaron quedan igual.

## C y C++ sin `compile_commands.json`: `synth_cdb.py`

`scripts/synth_cdb.py` arma el JSON cuando no hay un build que lo exporte: código legado o
incompleto, toolchains de fabricante, proyectos de Visual Studio sin la extensión, carpetas sin
build. Sin JSON, el grupo "Empty C++ Source Group" le da los mismos flags a todos los archivos y
los `#include "a/b.h"` que dependen de un `-I` fallan.

- **`tree <raíz>`:** una entrada por fuente. Los `-I` salen de resolver cada `#include` contra el
  árbol: el que existe junto al archivo que lo incluye no necesita nada, y `a/b.h` agrega la carpeta
  de la que cuelga. Si hay varios candidatos, gana el más cercano al archivo, y queda en el informe.
  Lo que no está en el árbol (sistema, SDK, encabezados que genera el build) se lista como
  `external`.
  - `--preset`: `msvc` (por defecto en Windows), `msvc-x86`, `clang`, `gcc-linux`,
    `arm-none-eabi`, `keil-armcc`, `keil-armclang`, `iar-arm`. Los de Keil e IAR anulan o traducen
    sus palabras clave (`__irq`, `__packed`, `__no_init`, ...). La sintaxis `@ dirección` de IAR no
    tiene traducción: Clang da error en esas líneas.
  - Otras opciones: `--target`, `-D`, `-I` (SDK, generados), `--std-c`/`--std-cxx` (`c17`/`c++20`
    por defecto), `--exclude`, `--ext` e `--index-headers` (bibliotecas sólo de encabezados).
- **Importadores**, que toman los flags reales:
  - `vcxproj` (`.vcxproj`, `.sln`, `.slnx`, con `--config`/`--platform`): incluye las hojas `.props`
    locales y los ajustes por archivo. Las macros que no resuelve (`$(VC_IncludePath)`) se omiten y
    se listan.
  - `keil` y `iar`.
  - `make <carpeta>`: corre `make -nwk`, que no compila pero sí evalúa `$(shell ...)`.
  - `log`.
  - `ninja` (`ninja -t compdb`).
- **`refine <json> --db <base> --root <raíz>`:** lee los `'x.h' file not found` de una base ya
  indexada (por ejemplo, un `#include MACRO`), busca esos encabezados en el árbol y agrega sus
  carpetas. `srctrl-index synth` hace una vuelta sola y reindexa si agregó algo.

Ejemplo: `srctrl-index synth firmware/ idx fw -- --preset keil-armcc -D STM32F407xx`. Los informes
quedan en `idx/synth-report.json` y `idx/refine-report.json`.

Medido (2026-12-03):

- `tictactoe_cpp`: con `--std-cxx c++20`, el JSON sintetizado da la misma base que el proyecto de
  referencia (381/819/0, mismos nodos, aristas y ubicaciones).
- `sqlite` (árbol completo de fuentes): 260 errores contra 311 del grupo vacío. Los `file not
  found` que quedan son encabezados que genera el build (`sqlite3.h`, `opcodes.h`) o POSIX.
- `vcxproj` contra el JSON que exporta CMake para el mismo proyecto: mismos `-I` en los 4 archivos.
  Los `-D` difieren sólo en `CMAKE_INTDIR`, que CMake pone únicamente en la solución de Visual
  Studio.
- `make` (Makefiles de CMake, `VERBOSE=1`): mismos `-I` y `-D` en los 4 archivos.
- Keil e IAR sólo se probaron con muestras escritas a mano: falta un proyecto real.
