# Compilar el fork

Repo: `5hif7y/sourcetrail`, rama `master`. Lo que necesita la skill es `sourcetrail_cli` con el
plugin C++ (y el Java si se indexa Java); la GUI es opcional.

## El camino rápido: releases oficiales (`prebuilt`)

Desde una *Developer PowerShell for VS* (los presets usan Ninja), en la raíz del repo:

```powershell
.\scripts\deps\fetch-prebuilt.ps1 -Profile desktop   # Boost, ICU, SQLite, Qt, LLVM 22 /MD de conda-forge y Odin
cmake --preset prebuilt-desktop
cmake --build --preset prebuilt-desktop
```

El build queda en `..\build\prebuilt-desktop\app\` (fuera del repo): `sourcetrail_cli.exe`,
`sourcetrail_indexer.exe`, los plugins y `Sourcetrail.exe`. Para la skill:
`export SOURCETRAIL_CLI=<build>/app/sourcetrail_cli.exe`.

Medido el 2026-12-03 desde un clone nuevo (i5-7400 de 4 hilos, VS 2026, Release). Boost y Odin, con un `.deps` vacío
(b2 con 4 hilos), después de cambiar el instalador de Boost (37 min) por el source:

| Paso | Tiempo |
| --- | --- |
| `git clone` (sin symlinks) | 31 s |
| Boost: bajar el source oficial (52 MB, GitHub) y compilarlo con b2 | 8,5 min (27-31 con la máquina cargada; 19 en el runner de Windows del CI) |
| Compilador de Odin (149 MB) | 22 s |
| Qt (aqtinstall) y LLVM de conda-forge (13 paquetes, 1,15 GB) | 55 s y 117 s |
| Configurar | 31 s |
| Compilar | 8,6 min |

Ocupa `.deps` unos 7 GB (LLVM 5,9 GB, Odin 0,4 GB, Boost 0,2 GB) y el build 1,4 GB. Ya bajadas las dependencias,
otro build es configurar y compilar (~9 min).

Sin la GUI ni C++ (Python, Odin, Rust y C# por indexadores externos): `-Profile embedded` y el
preset `prebuilt-embedded`, unos 2 minutos de compilación. Detalle de los dos caminos y de por qué
el LLVM de Windows tiene que ser `/MD`: `BUILD_PREBUILT.md` y `BUILD_WINDOWS.md` del repo.

## Problemas conocidos en Windows

- `git clone --config core.symlinks=true` aborta el checkout sin el Modo Desarrollador: los
  symlinks son sólo datos de test, así que se puede omitir esa opción.
- El build prebuilt de Windows compila el indexador nativo de Odin: `fetch-prebuilt.ps1` baja el
  compilador oficial de Odin y el build deja `app/data/odin/SourcetrailOdinIndexer.exe`. En otro
  build: `-DSOURCETRAIL_ODIN_COMPILER=<odin.exe>`. Sin él el CLI usa el indexador de Odin en
  Python; en odin-sample los dos dan 32 nodos y 42 aristas.
- Los indexadores de Python y de Odin en Python necesitan los paquetes de
  `bin/app/data/python/SourcetrailPythonIndexer/requirements.txt` (numbat 0.1.x). Sin ellos cada
  archivo queda con un error fatal que lo dice.
- Sin `sourcetrail_indexer.exe` junto al CLI, éste termina con `0/N source files indexed` y
  `Cannot start indexer process because executable is missing` en el log.

## Comprobar el build

```sh
pwsh src/lib_cxx/tests/dtor_cfg/run.ps1 -Cli <build>/app/sourcetrail_cli.exe   # PASS
```

Los proyectos de ejemplo están en `<build>/app/user/projects/`. Con Clang 22: `tictactoe_cpp`
381 nodos / 819 aristas / 0 errores, `tutorial-py` 103/177/0 y `odin-sample` 32/42/0, con
cualquier cantidad de hilos.
