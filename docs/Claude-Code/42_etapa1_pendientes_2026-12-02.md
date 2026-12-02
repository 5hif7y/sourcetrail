# Etapa 1: pendientes cortos de noviembre

**Fecha:** 2026-12-02
**Plan:** etapa 1 del plan "Sourcetrail como CLI para agentes, todo como plugin, build dual
y pendientes de noviembre".
**Ramas:** una por tema, todas pusheadas a `origin` y **sin mergear** (mergear a `master`
requiere permiso). Están rebasadas sobre `modernized` `8e551dd3` (con el merge de
`feat/petermost-sync`) sin conflictos. Después del rebase se repitieron `cargo test` y
`clippy`.

| Rama | Commits | Qué |
|---|---|---|
| `fix/odin-end-col` | `7f1fefa5`, `aececcb9`, `96542b66`, `df5a0c34`, `c2679493` | Columna final inclusiva y scopes hasta la `}` en el indexador de Odin, test de rangos exactos, job de CI |
| `audit/cxx-dtor-cfg` | `9ea8c749` | Fixtures de regresión de `68a38eca` y su verificación con y sin la guarda |
| `fix/scip-writer-dll` | `d7bc65f2` | El CI de Windows de `scip2sourcetrail` volvía a encontrar la DLL del writer (estaba roto desde hoy en `modernized`) |
| `fix/scip-test-crates` | `24c37a61` | Tests de integración, examples y benches de Rust como crates propios |
| `fix/scip-trait-symbol` | `6dd81d17` | Trait de un `impl` resuelto desde la línea del `impl` |
| `fix/scip-csharp-text` | `ac36d2a0` | C#: interpolaciones con comillas en `{}` y ramas de `#if` |
| `fix/scip-position-encoding` | `7afaab66` | Columnas convertidas desde el `position_encoding` del índice |
| `docs/etapa1-pendientes` | este doc y el reporte externo | — |

Las cinco ramas `fix/scip-*` están **apiladas** en ese orden (cada una sale de la anterior)
porque tocan los mismos archivos (`lib.rs`, `text.rs`, `tests/convert.rs`); se mergean en
orden, o directamente la última.

**Herramientas:**

- rust-analyzer y rustc **1.99.1** (`stable`, ya instalados; 1.97.1 sigue como toolchain
  aparte);
- scip-dotnet 0.2.16 sobre .NET SDK 10.0.403;
- Odin `dev-2026-10-nightly:84bc3fc`;
- LLVM `/MD` de `D:\RE-estudiar\llvm-md` con Visual Studio 18 2026;
- Catch2 3.16.0 instalado en el vcpkg compartido (`x64-windows-release`), aunque al final no
  se usó (§2.3).

---

## 1. Columna final de Odin (`fix/odin-end-col`)

### 1.1 Auditoría

`src/odin_indexer/main.odin`:

- **`emit`** (l.287) guardaba `end_col = col`, y `col` apunta *después* del token. Todas
  las ubicaciones tenían un carácter de más: `main ` con el espacio, `Red,` con la coma.
  Sourcetrail, el indexador C++, el de Java y `to_range` de `scip2sourcetrail`
  (`lib.rs:124-148`) usan fin **inclusivo**.
- **Scopes** (no estaba en el pendiente): `scope_tok` era el token `{` y el scope se
  guardaba con el fin de ese token. Los cuerpos iban del nombre a la llave que **abre**,
  no a la que cierra. El "termina uno después de la `}`" del RESUMEN-1 era el mismo
  defecto visto en otro caso.
- **`Eof`** (l.410) es un token vacío y nunca se guarda como ubicación; queda como punto
  (inicio = fin) y con un comentario.
- **Ubicaciones de referencias:** se ven bien después del arreglo, pero una referencia
  calificada (`m.add`, `Color.Red`) se marca sobre el calificador (`m`, `Color`) y no
  sobre el miembro. Es otro defecto y queda como pendiente (§7).

### 1.2 Arreglo

- `emit` guarda la posición del último byte; un token que termina en `\n` termina en la
  línea anterior (`7f1fefa5`).
- El scope toma el fin del último token que consumió `skip_balanced`, la `}` (`aececcb9`).

### 1.3 Test (`96542b66`)

`check_db.py check` suma tres chequeos:

- `--range name|token|scope|sl:sc-el:ec`: un rango exacto;
- `--tokens-match-names`: cada ubicación de token cubre exactamente el nombre del símbolo;
- `--scopes-close-braces`: cada scope termina en `}`.

Además, `run_tests.ps1` agrega "locations use inclusive end columns" sobre odin-sample,
con `main` en `6:1-6:4`, `main.main` con scope `6:1-11:1` y `main.greet` con `43:1-45:1`.

### 1.4 Medido

| | Antes | Después |
|---|---:|---:|
| odin-sample nodos/aristas/errores | 32/42/0 | **32/42/0** (mismos conjuntos) |
| odin-sample, ubicaciones de token mal | 26 de 26 | 0 |
| odin-sample, scopes mal | 4 de 4 | 0 |
| `core` de Odin local (1.288 archivos), nodos/aristas | 115.710/314.565/0 | **115.710/314.565/0** (`compare`: conjuntos idénticos) |
| `core`, ubicaciones de token mal | 112.961 | **0** |
| `core`, scopes mal | 39.898 de 39.900 | **0** |
| `run_tests.ps1` | 10/10 | **11/11**; el test nuevo falla con el indexador viejo |

El `core` de octubre (1.366 archivos, 133.440/356.768) es de otro checkout. Acá se usó el
`core` del Odin instalado, indexado en lotes de 128 con el ejecutable solo.

### 1.5 CI (`df5a0c34`, `c2679493`)

Hay un job nuevo, `odin-indexer` (Windows), que:

1. instala Odin `dev-2026-10` del release oficial;
2. compila el writer y el indexador con `build.ps1`;
3. corre `run_tests.ps1`.

**El primer intento falló:** `windows-latest` ya no trae Visual Studio 2022. Por eso
`build.ps1` acepta `-Generator ""` para que CMake elija el Visual Studio del runner. Con
eso el job pasó (run `46847579333`).

---

## 2. Auditoría de `68a38eca` (`audit/cxx-dtor-cfg`)

### 2.1 Qué hace el commit

`recordNonTrivialDestructorCalls` arma el CFG de Clang de cada función. Para un
destructor, `CFGBuilder::addImplicitDtorsForDestructor` llama a `hasTrivialDestructor()`
sobre cada base, base virtual y miembro de tipo clase (quitando los arrays de tamaño fijo),
y eso lee `DefinitionData`, que es nulo en una clase solo declarada. El commit:

- saltea las funciones inválidas;
- saltea los destructores cuya clase tiene una base, una base virtual o un miembro
  (también dentro de un array) de una clase sin definición.

### 2.2 Análisis

- **Plantillas sin instanciar y tipos dependientes:** `T value`, `std::vector<T>` o una
  base `Base<T>` no tienen `CXXRecordDecl` (`getAsCXXRecordDecl()` devuelve nulo para
  tipos dependientes), así que la guarda los da por definidos y el CFG tampoco los
  desreferencia. En una clase dependiente `vbases()` está vacío.
- **Plantillas instanciadas con un tipo incompleto** (`Box<Missing>`): el campo
  instanciado es de tipo `Missing`. La guarda lo ve sin definición y saltea el CFG.
- **Punteros y referencias** a clases incompletas no se destruyen. La guarda no los mira
  (`getAsCXXRecordDecl()` es nulo) y no saltea de más.
- **Diferencias menores:**
  - La guarda quita todos los niveles de array (`getBaseElementTypeUnsafe`) y el CFG solo
    los de tamaño fijo. Con un array flexible de un tipo incompleto la guarda saltea de
    más, pero ese código ya es inválido.
  - La guarda revisa los campos de una `union`, que el CFG no destruye. También es
    inofensivo.
- **Funciones que no son destructores:** los locales y temporales pasan por
  `needsDestruction` / `isDestructedType`, que ya chequean `hasDefinition()`. No hace
  falta guarda.
- **Costo:** solo para destructores, una pasada por las bases y los campos.

**Conclusión:** el arreglo es correcto y no pierde llamadas en código válido. Que sea
"conservador" solo se nota en código que ya es inválido.

### 2.3 Fixtures (`src/lib_cxx/tests/dtor_cfg/`)

**Qué hay:**

- seis `.cpp`: el repro del commit, una base incompleta, una base virtual con miembro
  incompleto, un array, `Box<Missing>` y un control válido;
- un `.srctrlprj`;
- `run.ps1`, que indexa con `sourcetrail_cli`;
- `check.py`.

**Dónde se compiló:** el CI no tiene LLVM, así que los fixtures se corren a mano. Se
compilaron `Sourcetrail_lib`, el plugin C++, el indexador y la CLI desde el worktree, con
el LLVM `/MD` (41 min).

**Por qué no hay tests Catch2:** se descartó agregar `TEST_CASE`s a `CxxParserTestSuite`.
La suite pide GTest, Catch2 < 3.16 (vcpkg trae 3.16.0 y `checkVersionRange` lo rechaza) y
symlinks de Windows con privilegios, y no se habría podido compilar ni correr.

| | Con la guarda (`68a38eca`) | Sin la guarda (revertida) |
|---|---|---|
| Archivos indexados | **6/6** | 3/6 |
| Errores | 5 de compilación, uno por fixture inválido, 0 fatales | 4, **2 fatales** ("The translation unit threw an exception") en `holder` y `array`; `virtual_base` no llega a la base |
| `Holder::~Holder -> Item::~Item`, `Box<Item>::~Box -> Item::~Item` | presentes | presentes |
| `check.py` | **PASS** | FAIL |

`derived_missing_base.cpp` y `template_instantiated_missing.cpp` no caen ni sin la guarda:

- Clang descarta la base incompleta de `bases()`.
- La instancia inválida no llega al CFG.

Quedan igual como regresión.

### 2.4 Choque con `50ae8027` de petermost (LLVM/Clang 22)

La etapa 2 va a portar `50ae8027` encima de esta rama, y estos fixtures son su gate. En
`CxxAstVisitorComponentIndexer.cpp`, los dos commits tocan zonas distintas:

| Zona del archivo | `50ae8027` (Clang 22) | `68a38eca` |
|---|---|---|
| `beginTraverseNestedNameSpecifierLoc` (l.40-95) | reescrita: `NestedNameSpecifier` por valor, `Kind::`, `getAsNamespaceAndPrefix()`, `utility::getTypeNameLoc` | — |
| `visitVarDecl` y `visitFunctionDecl` (`auto` con concepto, l.391 y l.592) | `ConceptDecl` → `TemplateDecl` | — (la llamada a `recordNonTrivialDestructorCalls` en l.614 queda igual) |
| `visitTypeLoc` (l.883) | `DependentNameTypeLoc` → `utility::getTypeNameLoc` | — |
| `recordConceptReference` (l.1219) | `ConceptDecl` → `TemplateDecl` | — |
| `hasDefinedBasesAndMembers` y el inicio de `recordNonTrivialDestructorCalls` (l.1249-1300) | — | agregado |

No hay hunks superpuestos, así que el rebase debería ser limpio. Puntos a revisar al compilar
con Clang 22, sin comprobar acá:

- La guarda usa `getBaseElementTypeUnsafe`, `getAsCXXRecordDecl`, `hasDefinition`,
  `bases`, `vbases` y `fields`.
- El código **previo** a `68a38eca` que sigue al CFG usa
  `dyn_cast<RecordType>(…getDesugaredType…)` y `recordType->getDecl()` para
  `CFGBaseDtor`. Clang 22 cambió el modelo de `TagType`/`RecordType`, y `50ae8027` no toca
  esas líneas. Si compila, el gate es que `check.py` siga en PASS, con
  `Holder::~Holder -> Item::~Item` presente.
- **Referencia para comparar el C++:** tictactoe 384/822/0 en `_build-md` (LLVM 21; es
  383/819 más un header de MSVC 14.51).

**No verificado:**

- Linux y macOS: no hay build C++ de esos sistemas acá.
- `-fdelayed-template-parsing`: con esa opción el cuerpo de una plantilla puede estar
  ausente. `buildCFG` con cuerpo nulo no arma nada, pero no se probó.

---

## 3. `scip2sourcetrail`

Cada arreglo tiene su test en `tests/convert.rs`, y cada test se comprobó por mutación:
falla con el código anterior.

- `cargo test`: 24 de la lib, 11 de `convert` y 2 de `real_indexers`, que corren
  rust-analyzer 1.99.1 y scip-dotnet 0.2.16 reales.
- `cargo clippy --all-targets -D warnings` y `cargo fmt --check` limpios en cada commit.

### 3.0 CI roto en `modernized` desde hoy (`fix/scip-writer-dll`)

**El síntoma:** el job `scip2sourcetrail (windows-latest)` fallaba con
`STATUS_DLL_NOT_FOUND`.

**La causa:** el Cargo de los runners deja los ejecutables de test en
`target/debug/build/<crate>/<hash>/`, y `build.rs` copiaba la DLL a `target/debug/deps`.

**El arreglo:** la DLL se copia a `OUT_DIR` y `OUT_DIR` se agrega como ruta de búsqueda.
`cargo test` y `cargo run` la ponen en el `PATH` con cualquier layout.

**Verificado:**

- en local, borrando las otras copias: pasa, y sin la copia de `OUT_DIR` falla;
- en el CI: `scip2sourcetrail (windows-latest)` pasa (run `46848402340`, donde el job de
  macOS quedó cancelado), y en `fix/scip-test-crates` pasa en los tres sistemas (run
  `46852254828`).

### 3.1 Tests de integración de Rust como crates (`fix/scip-test-crates`)

**Medido con rust-analyzer 1.99.1:** `tests/a.rs` y `tests/b.rs` definen ambos
`demo 0.1.0 check().`, que es el mismo símbolo que un `check()` de la biblioteca.

**El arreglo** está en `names::cargo_target` y en `Global::target`:

- un archivo de `tests/`, `examples/` o `benches/`, o `tests/x/main.rs`, es el crate
  `tests/x`;
- los símbolos que ese crate define, vistos desde sus documentos, se llaman
  `demo::tests/a::check()`;
- los módulos compartidos (`tests/common/mod.rs`) cuelgan de `demo::tests`;
- `src/tests/` y `crates/x/src/.../tests.rs` son módulos y quedan como estaban;
- un paquete de un workspace dentro de `examples/` también queda como estaba.

**Limitación:** en `tests/a.rs`, el `demo` de `demo::helper()` es la ocurrencia del
símbolo `crate/`. Ese símbolo es el mismo que la raíz del test, así que esa ocurrencia
apunta al crate del test.

### 3.2 Herencia por el símbolo completo (`fix/scip-trait-symbol`)

**Medido:** `impl a::Area for Square` e `impl b::Area for Square` dan **el mismo**
miembro, `impl#[Square][Area]area()`. El trait solo aparece como nombre simple. Antes la
herencia solo se deducía si había un único trait con ese nombre.

**El arreglo:** el trait sale de la línea del `impl`. Es la última referencia a un tipo
con ese nombre que está fuera de un cuerpo y antes del miembro. El nombre único queda como
respaldo. De paso se resuelven los traits externos sin `SymbolInformation`, como
`core::convert::From`.

### 3.3 C# en `text.rs` (`fix/scip-csharp-text`)

- **Interpolaciones:** los literales abiertos forman una pila. Los huecos de `$"…"`,
  `$@"…"` y `$$"""…"""` se leen como código, con sus propias cadenas, comentarios y
  llaves, y no se registran.
- **`#if`:** las líneas de directivas se omiten, y de cada grupo `#if/#elif/#else` queda
  **una** rama: la que tiene más líneas con ocurrencias en el índice (scip-dotnet solo
  indexa la rama compilada) o, si no hay datos, la primera.

### 3.4 `position_encoding` (`fix/scip-position-encoding`)

**La convención de Sourcetrail:** la base guarda columnas en **caracteres**. La vista de
código suma por su cuenta las mitades de los pares sustitutos
(`QtCodeField::getColumnCorrectedForSurrogateCharacters`).

**Medido:**

| Indexador | `position_encoding` | Unidades reales | Ejemplo |
|---|---|---|---|
| rust-analyzer 1.99.1 | 1 (UTF-8) | bytes UTF-8 | `name` después de `"ñ😀"`: bytes 44-48, caracteres 41-44 |
| scip-dotnet 0.2.16 | 0 (sin especificar) | **UTF-16** | `Name` después de `"😀😀"`: unidades 60-64, caracteres 59-62 |

**El arreglo:** cada rango se convierte con el texto del documento. Sin especificar se
toma como UTF-16, y las líneas ASCII no se tocan.

### 3.5 Efecto sobre índices reales (los mismos `.scip`, convertidor viejo y nuevo)

| Índice | Viejo (`modernized`) | Nuevo | Diferencia |
|---|---|---|---|
| ripgrep (RA 1.99.1) | 7.060 / 40.456, herencia 130 | **7.081 / 40.618, herencia 233** | 1.200 ubicaciones de definición pasan a sus crates de test; 21 nodos que estaban fundidos se separan; 103 aristas de herencia más |
| FluentValidation (scip-dotnet) | 3.431 / 17.414 | 3.431 / 17.414 | ninguna (ver §5) |

---

## 4. Datos de prueba de Rust (`_study/rust-repos/_idx`)

**Qué se hizo:**

- Se borraron `vc_manual.log`, `vc_notest.log`, `vc_notest.scip` (157 MB),
  `ra-notest.json` y `vectorcraft_1.scip.without-tests`.
- Se borraron también los `*_1.scip` viejos (rust-analyzer 1.97.1), para que los índices
  salgan de 1.99.1.
- Se regeneró con `srctrl-index src rust … --threads 4` usando la CLI del build de esta
  etapa y el convertidor de `fix/scip-position-encoding`.

**rust-analyzer más nuevo que 1.97.1:** con **1.99.1**, vectorcraft se indexa **con los
tests** sin pánico. `rust-analyzer scip` terminó con código 0 en 2.812 s (con la CPU
compartida con dos builds) y dio un índice de 311 MB, contra 157 MB sin tests. El
reintento sin tests de `1e103d4e` ya no hace falta con esta versión, pero se deja.

Bases de la CLI (`nodos / aristas`; errores = ubicaciones de error; herencia y override =
aristas de tipo 16 y 32). Antes: las bases del 09/11 (rust-analyzer 1.97.1 y el convertidor
de noviembre). Después: rust-analyzer 1.99.1 y el convertidor de esta etapa.

| Repo | Archivos | Antes | Después | Herencia | Override | Errores | Tiempo de la CLI |
|---|---:|---|---|---|---|---|---:|
| ripgrep | 102 | 7.045 / 40.440 | **7.083 / 40.618** | 130 → **233** | 862 → 862 | ? → 2 | 59 s (con rust-analyzer) |
| texturecraft | 402 | 15.617 / 126.906 | **15.651 / 127.122** | 7 → **69** | 12 → 12 | ? → 5 | 536 s (con rust-analyzer) |
| cadcraft | 977 | 29.448 / 339.105 | **29.670 / 341.389** | 176 → **300** | 691 → 691 | ? → 5 | 545 s (con rust-analyzer) |
| vectorcraft | 2.135 | 61.176 / 644.317 (**sin tests**) | **88.054 / 1.266.089 (con tests)** | 96 → **479** | 632 → **730** | **680 → 15** | 321 s (índice de 1.99.1 ya generado) |

"?": las bases viejas tenían 1 mensaje de error distinto cada una, pero no se contaron sus
ubicaciones antes de sobrescribirlas. El 680 de vectorcraft es de las notas del 09/11.

**Lectura de la tabla:**

- Los errores que quedan son archivos que no están en el índice: otras plataformas y
  archivos sueltos.
- En vectorcraft desaparecen los 550 errores de "tests dejados afuera".
- Los cambios de nodos en los otros tres repos vienen de los crates de test separados y de
  la herencia resuelta por la línea del `impl`.
- Las columnas cambian donde hay caracteres no ASCII antes de un token. No se contó
  cuántas.

**Avisos del core:** la CLI dejó avisos `New occurrence location id could not be found`:
0 en ripgrep, 76 en texturecraft, 1.424 en cadcraft y 2.067 en vectorcraft. Es el defecto
previo de §7.

---

## 5. Repo C# real: FluentValidation

- **Elección:** `FluentValidation/FluentValidation` (9,8k estrellas), `--depth 1`,
  `5903fa6`, en `_study/csharp-repos/FluentValidation`.
- **Descartado:** Polly. Fija el SDK 11.0.100 en `global.json` y acá hay .NET 10.
  FluentValidation pide `10.0.0` con `rollForward: latestFeature`.
- **Tamaño:** 219 archivos `.cs` (140 de `src` sin tests). Tiene multi-target
  (`net8.0;net9.0;net10.0`), `#if NET7_0_OR_GREATER`/`SYNC_ONLY`, interpolaciones y 58
  archivos con caracteres no ASCII (traducciones).

**Línea de base para el indexador Roslyn** (`srctrl-index src csharp`, CLI de esta etapa,
convertidor nuevo):

| Archivos | Nodos | Aristas | Errores | Tiempo |
|---:|---:|---:|---:|---:|
| 219/219 | **3.399** | **17.317** | **0** | 177 s (scip-dotnet + conversión, 4 hilos) |

Aristas por tipo: miembro 3.136, uso de tipo 3.053, uso 5.247, llamada 5.153,
herencia 576, override 152.

**Observaciones:**

- El convertidor viejo y el nuevo dan lo mismo sobre este índice. Los `#if` no envuelven
  llaves, los caracteres no ASCII no tienen tokens indexados detrás en la misma línea, y
  la interpolación con comillas (`MessageFormatterTests.cs:90`) no cambia ningún cuerpo.
- 1.624 referencias quedan sin contexto (cuelgan del archivo), con los dos convertidores.
  Es lo que el indexador Roslyn tiene que mejorar, junto con la distinción llamada/uso y
  los calificadores.

---

## 6. Reporte externo

Está fuera del repositorio, en el workspace
(`D:\RE-estudiar\Sourcetrail\reportes-externos\odin-matrix_inverse_generic.md`), porque los
reportes sobre proyectos externos quedan locales. **No se envió.**

- `matrix_pseudo_inverse` llama a `matrix_inverse_generic`, que no existe. Sigue así en
  `dev-2026-12`, y no hay issues ni PRs al respecto.
- Usarla da `Undeclared name`.
- El reemplazo `matrix_inverse_lu_decomposition` compila y cumple `A·A⁺·A ≈ A`.
- Tiene un borrador en inglés listo para mandar si el usuario lo decide.

---

## 7. No verificado y pendientes nuevos

- **CI:** `root-ctest (macos-latest)` está en rojo en `modernized` desde hoy y en todas
  estas ramas. El motivo es que vcpkg no compila `boost-locale:arm64-osx` (error del
  linker). No es de esta etapa y no se tocó.
- **C++:** no se verificó en Linux ni en macOS, ni con `-fdelayed-template-parsing`. Los
  fixtures no corren en CI porque no hay LLVM.
- **Odin:**
  - el job nuevo usa Odin `dev-2026-10` y no el nightly exacto del desarrollo;
  - las referencias calificadas se marcan sobre el calificador (§1.1).
- **SCIP:**
  - el `crate/` de `demo::` dentro de un test (§3.1);
  - la conversión de columnas lee el texto de cada documento (otra lectura por archivo).
- **GUI:** no se miró el resaltado en la GUI. Sigue sin Qt (etapa 2).
- **Defecto previo del core al fusionar lotes** de un comando externo
  (`TaskExecuteCustomCommands` → `Storage::inject`): algunas ocurrencias se pierden con
  el aviso `New occurrence location id could not be found`.

  En texturecraft, con el mismo `.scip`:

  | Convertidor | Herencia con ubicación en la base de la CLI | Avisos | Ocurrencias perdidas frente a la conversión directa |
  |---|---|---:|---:|
  | Viejo | 3 de 7 | 12 | 7 |
  | Nuevo | 27 de 69 | 76 | 71 |

  La proporción es la misma (~60 %): el convertidor nuevo no la empeora, solo produce más
  aristas de herencia. En ripgrep no se pierde nada.

  **Lo que se descartó:** se probó ubicar la herencia en la referencia al trait de la
  línea del `impl` en vez del nombre del miembro, y el resultado fue idéntico. No es la
  colisión de ubicaciones con la definición, que fue la primera hipótesis
  (`PersistentStorage::getStorageSourceLocations` hace `toSet` por coordenadas).

  **Falta:** encontrar la causa en el core. Afecta a todo indexador externo; Odin habría
  que medirlo.
