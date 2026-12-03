#!/usr/bin/env python3
"""Arma un compile_commands.json para indexar con Sourcetrail código sin un build que lo exporte.

Subcomandos (todos escriben -o <salida.json>; el informe va a la salida de error y, con
--report, a un JSON):

  tree <raíz>            Infiere los flags del árbol: una entrada por fuente, con los -I que
                         resuelven sus #include (ver resolve_includes) y un preset de target.
  vcxproj <.vcxproj|.sln> Lee los proyectos de Visual Studio sin MSBuild: fuentes ClCompile,
                         AdditionalIncludeDirectories, PreprocessorDefinitions, estándar.
  keil <.uvprojx>        Proyecto de Keil MDK: fuentes, IncludePath, Define, CPU.
  iar <.ewp>             Proyecto de IAR Embedded Workbench: fuentes, CCIncludePath2, CCDefines.
  log <archivo> --dir D  Un log de build con las líneas de compilación (make V=1, ninja -v, ...).
  make <carpeta>         Corre "make -nwk" (no compila; sí evalúa $(shell ...)) y lee su salida.
  ninja <carpeta>        "ninja -t compdb", filtrado a C y C++.
  refine <json> --db <base.srctrldb> --root <raíz>
                         Lee los "'x.h' file not found" de una base ya indexada, busca esos
                         encabezados en el árbol y agrega sus carpetas como -I.

Uso típico, con la skill: synth_cdb.py tree <src> -o <out>/compile_commands.json y después
srctrl-index cdb <out>/compile_commands.json <out> <nombre> --headers <src>.
"""

import argparse
import fnmatch
import json
import os
import re
import shlex
import sqlite3
import subprocess
import sys
import xml.etree.ElementTree as ET

C_EXTENSIONS = {".c"}
CXX_EXTENSIONS = {".cc", ".cpp", ".cxx", ".c++", ".cp"}
HEADER_EXTENSIONS = {".h", ".hh", ".hpp", ".hxx", ".h++", ".inl", ".ipp", ".tpp", ".inc"}
DEFAULT_EXCLUDES = [".git", ".svn", ".hg", "build", "out", "node_modules", ".vs", "CMakeFiles"]
INCLUDE_RE = re.compile(r'^\s*#\s*(?:include|import|include_next)\s*([<"])([^>"]+)[>"]', re.M)

# Presets de target: flags que se agregan a cada entrada. Los de Keil e IAR anulan o traducen
# las palabras clave propias de esos compiladores para que Clang pueda parsear el código.
PRESETS = {
    "clang": [],
    "gcc-linux": ["--target=x86_64-pc-linux-gnu"],
    "msvc": ["--target=x86_64-pc-windows-msvc", "-fms-extensions", "-fms-compatibility",
             "-fms-compatibility-version=19.40"],
    "msvc-x86": ["--target=i686-pc-windows-msvc", "-fms-extensions", "-fms-compatibility",
                 "-fms-compatibility-version=19.40"],
    "arm-none-eabi": ["--target=arm-none-eabi", "-ffreestanding", "-mthumb"],
    "keil-armcc": ["--target=arm-none-eabi", "-ffreestanding", "-mthumb",
                   "-D__CC_ARM=1", "-D__ARMCC_VERSION=5060750",
                   "-D__irq=", "-D__packed=__attribute__((packed))", "-D__weak=__attribute__((weak))",
                   "-D__align(x)=__attribute__((aligned(x)))", "-D__value_in_regs=",
                   "-D__svc(x)=", "-D__forceinline=inline", "-D__asm=__asm__", "-D__INLINE=inline"],
    "keil-armclang": ["--target=arm-arm-none-eabi", "-ffreestanding", "-mthumb",
                      "-D__ARMCC_VERSION=6190004"],
    "iar-arm": ["--target=arm-none-eabi", "-ffreestanding", "-mthumb",
                "-D__ICCARM__=1", "-D__IAR_SYSTEMS_ICC__=9", "-D__no_init=", "-D__root=",
                "-D__ramfunc=", "-D__packed=__attribute__((packed))", "-D__weak=__attribute__((weak))",
                "-D__interrupt=", "-D__task=", "-D__intrinsic=", "-D__nounwind=",
                "-D__noreturn=__attribute__((noreturn))", "-D__stackless="],
}


def log(*parts):
    print(*parts, file=sys.stderr)


def norm(path):
    return os.path.normpath(os.path.abspath(path)).replace("\\", "/")


def language_of(path):
    ext = os.path.splitext(path)[1].lower()
    if ext in C_EXTENSIONS:
        return "c"
    if ext in CXX_EXTENSIONS:
        return "c++"
    return None


def entry(directory, source, flags, language=None, std=None):
    """Una entrada de compile_commands.json con 'arguments' (sin problemas de comillas)."""
    language = language or language_of(source) or "c++"
    compiler = "clang" if language == "c" else "clang++"
    args = [compiler]
    if std:
        args.append(f"-std={std}")
    args += flags
    args += ["-c", source]
    return {"directory": norm(directory), "file": norm(source), "arguments": args}


# ---------------------------------------------------------------- inferencia desde el árbol

class Tree:
    """Los archivos del árbol, indexados por nombre para resolver #include por sufijo."""

    def __init__(self, root, excludes, ignore_case):
        self.root = norm(root)
        self.ignore_case = ignore_case
        self.files = []
        self.by_name = {}
        for dirpath, dirnames, filenames in os.walk(self.root):
            dirnames[:] = [d for d in dirnames if not any(fnmatch.fnmatch(d, x) for x in excludes)]
            rel_dir = os.path.relpath(dirpath, self.root).replace("\\", "/")
            if rel_dir != "." and any(fnmatch.fnmatch(rel_dir, x) for x in excludes):
                dirnames[:] = []
                continue
            for name in filenames:
                path = norm(os.path.join(dirpath, name))
                rel = os.path.relpath(path, self.root).replace("\\", "/")
                if any(fnmatch.fnmatch(rel, x) or fnmatch.fnmatch(name, x) for x in excludes):
                    continue
                self.files.append(path)
                self.by_name.setdefault(self.key(name), []).append(path)

    def key(self, text):
        return text.lower() if self.ignore_case else text

    def sources(self, extensions):
        return [f for f in self.files if os.path.splitext(f)[1].lower() in extensions]

    def candidates(self, spec):
        """Archivos cuyo camino termina en spec (a/b.h): su prefijo es la carpeta a agregar."""
        spec = spec.replace("\\", "/").lstrip("./")
        parts = [p for p in spec.split("/") if p not in ("", ".")]
        if not parts or ".." in parts:
            return []
        tail = self.key("/" + "/".join(parts))
        found = []
        for path in self.by_name.get(self.key(parts[-1]), []):
            if self.key(path).endswith(tail):
                found.append((path[: len(path) - len(tail)] or "/", path))
        return found


def read_includes(path):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            text = f.read()
    except OSError:
        return []
    return [(kind, spec.strip()) for kind, spec in INCLUDE_RE.findall(text)]


def common_prefix_len(a, b):
    n = 0
    for x, y in zip(a.split("/"), b.split("/")):
        if x != y:
            break
        n += 1
    return n


def resolve_includes(tree, sources):
    """Recorre los #include desde cada fuente (y los encabezados que alcanza) y devuelve:

    - global_dirs: carpetas -I que resuelven includes con un único candidato, por cantidad de usos;
    - per_file: carpetas extra por fuente, para los includes con varios candidatos (gana el más
      cercano al archivo que incluye);
    - external: includes que no están en el árbol (sistema, SDK, generados);
    - ambiguous: los que tuvieron más de un candidato.
    Un #include "x.h" que existe junto al archivo que lo incluye no necesita -I.
    """
    uses = {}
    per_file = {}
    external = {}
    ambiguous = {}
    cache = {}
    for source in sources:
        seen = set()
        stack = [source]
        while stack:
            current = stack.pop()
            if current in seen:
                continue
            seen.add(current)
            if current not in cache:
                cache[current] = read_includes(current)
            for kind, spec in cache[current]:
                if kind == '"':
                    local = os.path.join(os.path.dirname(current), spec)
                    if os.path.isfile(local):
                        stack.append(norm(local))
                        continue
                found = tree.candidates(spec)
                if not found:
                    external.setdefault(spec, set()).add(os.path.relpath(current, tree.root).replace("\\", "/"))
                    continue
                if len({d for d, _ in found}) == 1:
                    directory, path = found[0]
                    uses[directory] = uses.get(directory, 0) + 1
                else:
                    ambiguous.setdefault(spec, sorted({d for d, _ in found}))
                    directory, path = max(found, key=lambda c: common_prefix_len(c[1], current))
                    per_file.setdefault(source, [])
                    if directory not in per_file[source]:
                        per_file[source].append(directory)
                stack.append(path)
    global_dirs = [d for d, _ in sorted(uses.items(), key=lambda item: (-item[1], item[0]))]
    return global_dirs, per_file, external, ambiguous


def cmd_tree(args):
    excludes = DEFAULT_EXCLUDES + (args.exclude or [])
    tree = Tree(args.root, excludes, ignore_case=args.ignore_case)
    extensions = set(C_EXTENSIONS) | set(CXX_EXTENSIONS)
    if args.ext:
        extensions = {e if e.startswith(".") else "." + e for e in args.ext.split(",")}
    sources = tree.sources(extensions)
    if args.index_headers:
        included = set()
        for f in tree.files:
            if os.path.splitext(f)[1].lower() in HEADER_EXTENSIONS:
                included.add(f)
        sources += sorted(included)
    global_dirs, per_file, external, ambiguous = resolve_includes(tree, sources)
    base = list(PRESETS[args.preset])
    base += [f"--target={args.target}"] if args.target else []
    base += [f"-D{d}" for d in args.define or []]
    base += [f"-I{norm(i)}" for i in args.include or []]
    base += [f"-I{d}" for d in global_dirs]
    entries = []
    for source in sorted(sources):
        language = language_of(source)
        flags = [f"-I{d}" for d in per_file.get(source, [])] + base
        if language is None:  # un encabezado indexado como unidad propia
            language = "c++"
            flags = ["-x", "c++-header"] + flags
        std = args.std_c if language == "c" else args.std_cxx
        entries.append(entry(os.path.dirname(source), source, flags, language, std))
    report = {
        "root": tree.root,
        "preset": args.preset,
        "sources": len(entries),
        "include_dirs": global_dirs,
        "ambiguous": {k: v for k, v in sorted(ambiguous.items())},
        "external": {k: sorted(v)[:5] for k, v in sorted(external.items())},
    }
    return entries, report


# ---------------------------------------------------------------- Visual Studio

MSB = "{http://schemas.microsoft.com/developer/msbuild/2003}"
PLATFORM_TARGETS = {"x64": "x86_64-pc-windows-msvc", "win32": "i686-pc-windows-msvc",
                    "arm64": "aarch64-pc-windows-msvc", "arm": "thumbv7-pc-windows-msvc"}
STANDARDS = {"stdcpp14": "c++14", "stdcpp17": "c++17", "stdcpp20": "c++20", "stdcpp23": "c++23",
             "stdcpplatest": "c++2c", "stdc11": "c11", "stdc17": "c17", "stdclatest": "c2x"}


def condition_matches(condition, config, platform):
    if not condition:
        return True
    m = re.search(r"'\$\(Configuration\)\|\$\(Platform\)'\s*==\s*'([^|']*)\|([^']*)'", condition)
    if m:
        return m.group(1).lower() == config.lower() and m.group(2).lower() == platform.lower()
    m = re.search(r"'\$\(Configuration\)'\s*==\s*'([^']*)'", condition)
    if m:
        return m.group(1).lower() == config.lower()
    m = re.search(r"'\$\(Platform\)'\s*==\s*'([^']*)'", condition)
    if m:
        return m.group(1).lower() == platform.lower()
    return True  # otras condiciones (Exists, etc.): se aceptan


def expand(value, macros, unknown):
    def repl(m):
        name = m.group(1)
        if name.lower() in macros:
            return macros[name.lower()]
        unknown.add(name)
        return "\0"
    return re.sub(r"\$\(([^)]+)\)", repl, value)


def split_list(value):
    return [v.strip() for v in re.split(r"[;\n]", value or "") if v.strip() and not v.strip().startswith("%(")]


def read_vcxproj(path, config, platform, solution_dir):
    project_dir = os.path.dirname(norm(path))
    macros = {
        "projectdir": project_dir + "/", "msbuildprojectdirectory": project_dir,
        "msbuildthisfiledirectory": project_dir + "/", "solutiondir": (solution_dir or project_dir) + "/",
        "configuration": config, "platform": platform, "projectname": os.path.splitext(os.path.basename(path))[0],
    }
    unknown = set()
    settings = {"AdditionalIncludeDirectories": [], "PreprocessorDefinitions": [], "ForcedIncludeFiles": [],
                "LanguageStandard": None, "LanguageStandard_C": None, "IncludePath": []}
    sources = []

    def visit(file, here):
        try:
            root = ET.parse(file).getroot()
        except (ET.ParseError, OSError) as e:
            log(f"vcxproj: no se pudo leer {file}: {e}")
            return
        for element in root:
            tag = element.tag.replace(MSB, "")
            if not condition_matches(element.get("Condition"), config, platform):
                continue
            if tag == "Import":
                target = expand(element.get("Project", ""), macros, set())
                if "\0" not in target and target.lower().endswith(".props"):
                    target = os.path.join(here, target.replace("\\", "/"))
                    if os.path.isfile(target):
                        visit(target, os.path.dirname(norm(target)))
            elif tag == "ImportGroup":
                for imp in element:
                    if imp.tag.replace(MSB, "") == "Import" and condition_matches(imp.get("Condition"), config, platform):
                        target = expand(imp.get("Project", ""), macros, set())
                        if "\0" not in target and target.lower().endswith(".props"):
                            target = os.path.join(here, target.replace("\\", "/"))
                            if os.path.isfile(target):
                                visit(target, os.path.dirname(norm(target)))
            elif tag == "PropertyGroup":
                for prop in element:
                    if prop.tag.replace(MSB, "") == "IncludePath" and condition_matches(prop.get("Condition"), config, platform):
                        settings["IncludePath"] += [(here, v) for v in split_list(prop.text)]
            elif tag == "ItemDefinitionGroup":
                for group in element:
                    if group.tag.replace(MSB, "") != "ClCompile":
                        continue
                    for prop in group:
                        name = prop.tag.replace(MSB, "")
                        if not condition_matches(prop.get("Condition"), config, platform):
                            continue
                        if name in ("AdditionalIncludeDirectories", "ForcedIncludeFiles"):
                            settings[name] += [(here, v) for v in split_list(prop.text)]
                        elif name == "PreprocessorDefinitions":
                            settings[name] += split_list(prop.text)
                        elif name in ("LanguageStandard", "LanguageStandard_C"):
                            settings[name] = (prop.text or "").strip().lower()
            elif tag == "ItemGroup" and file == path:
                for item in element:
                    if item.tag.replace(MSB, "") != "ClCompile" or not item.get("Include"):
                        continue
                    if not condition_matches(item.get("Condition"), config, platform):
                        continue
                    excluded = False
                    extra_inc, extra_def = [], []
                    for meta in item:
                        name = meta.tag.replace(MSB, "")
                        if not condition_matches(meta.get("Condition"), config, platform):
                            continue
                        if name == "ExcludedFromBuild" and (meta.text or "").strip().lower() == "true":
                            excluded = True
                        elif name == "AdditionalIncludeDirectories":
                            extra_inc += [(here, v) for v in split_list(meta.text)]
                        elif name == "PreprocessorDefinitions":
                            extra_def += split_list(meta.text)
                    if not excluded:
                        sources.append((item.get("Include"), extra_inc, extra_def))

    visit(path, project_dir)

    def paths(pairs):
        result = []
        for here, value in pairs:
            value = expand(value, macros, unknown)
            if "\0" in value:
                continue  # $(VC_IncludePath), $(WindowsSDK_IncludePath), ...: los pone Clang o no están
            value = norm(os.path.join(here, value.replace("\\", "/")))
            if value not in result:
                result.append(value)
        return result

    target = PLATFORM_TARGETS.get(platform.lower(), "x86_64-pc-windows-msvc")
    base = [f"--target={target}"] + PRESETS["msvc"][1:]
    base += [f"-I{p}" for p in paths(settings["IncludePath"] + settings["AdditionalIncludeDirectories"])]
    base += [f"-D{d}" for d in settings["PreprocessorDefinitions"] if "$(" not in d]
    base += [x for p in paths(settings["ForcedIncludeFiles"]) for x in ("-include", p)]
    entries = []
    for include, extra_inc, extra_def in sources:
        # Los proyectos usan "\" como separador: en Linux no lo es.
        source = norm(os.path.join(project_dir, expand(include, macros, unknown).replace("\0", "").replace("\\", "/")))
        language = language_of(source)
        if language is None:
            continue
        std = STANDARDS.get(settings["LanguageStandard_C" if language == "c" else "LanguageStandard"] or "")
        flags = [f"-I{p}" for p in paths(extra_inc)] + [f"-D{d}" for d in extra_def] + base
        entries.append(entry(project_dir, source, flags, language, std))
    return entries, sorted(unknown)


def solution_projects(sln):
    """Los .vcxproj de una solución: .sln (texto) o .slnx (XML, el formato de Visual Studio 2026)."""
    here = os.path.dirname(norm(sln))
    if sln.lower().endswith(".slnx"):
        for project in ET.parse(sln).getroot().iter("Project"):
            if project.get("Path", "").lower().endswith(".vcxproj"):
                yield norm(os.path.join(here, project.get("Path").replace("\\", "/")))
        return
    with open(sln, encoding="utf-8-sig", errors="replace") as f:
        for m in re.finditer(r'^Project\("[^"]*"\)\s*=\s*"[^"]*",\s*"([^"]+\.vcxproj)"', f.read(), re.M):
            yield norm(os.path.join(here, m.group(1).replace("\\", "/")))


def cmd_vcxproj(args):
    path = norm(args.project)
    is_solution = path.lower().endswith((".sln", ".slnx"))
    projects = list(solution_projects(path)) if is_solution else [path]
    solution_dir = os.path.dirname(path) if is_solution else None
    entries, unknown = [], set()
    for project in projects:
        found, missing = read_vcxproj(project, args.config, args.platform, solution_dir)
        entries += found
        unknown.update(missing)
    report = {"projects": projects, "configuration": f"{args.config}|{args.platform}",
              "sources": len(entries), "unexpanded_macros": sorted(unknown)}
    return entries, report


# ---------------------------------------------------------------- Keil e IAR

def cpu_flag(text):
    m = re.search(r'CPUTYPE\("?([^")]+)"?\)', text or "")
    return [f"-mcpu={m.group(1).lower()}"] if m else []


def cmd_keil(args):
    path = norm(args.project)
    here = os.path.dirname(path)
    root = ET.parse(path).getroot()
    targets = root.findall("./Targets/Target")
    target = next((t for t in targets if not args.target or t.findtext("TargetName") == args.target), None)
    if target is None:
        raise SystemExit(f"keil: no hay target {args.target!r} (hay: {[t.findtext('TargetName') for t in targets]})")
    armclang = (target.findtext("./uAC6") or "0").strip() == "1"
    preset = "keil-armclang" if armclang else "keil-armcc"
    controls = target.find("./TargetOption/TargetArmAds/Cads/VariousControls")
    includes = split_list((controls.findtext("IncludePath") if controls is not None else "") or "")
    defines = [d for d in re.split(r"[,\s]+", (controls.findtext("Define") if controls is not None else "") or "") if d]
    misc = shlex.split((controls.findtext("MiscControls") if controls is not None else "") or "")
    cpu = cpu_flag(target.findtext("./TargetOption/TargetCommonOption/Cpu"))
    include_dirs = [norm(os.path.join(here, i.replace("\\", "/"))) for i in includes]
    base = PRESETS[preset] + cpu + [f"-I{i}" for i in include_dirs] + [f"-D{d}" for d in defines]
    base += [m for m in misc if m.startswith(("-D", "-I", "-std", "--c99", "-x"))]
    entries = []
    for f in target.findall("./Groups/Group/Files/File"):
        file_type = (f.findtext("FileType") or "").strip()
        source = norm(os.path.join(here, (f.findtext("FilePath") or "").replace("\\", "/")))
        if file_type not in ("1", "8") or language_of(source) is None:
            continue  # 2: ensamblador, 4: biblioteca, 5: texto
        entries.append(entry(here, source, base, language_of(source)))
    return entries, {"project": path, "target": target.findtext("TargetName"), "preset": preset,
                     "sources": len(entries)}


def cmd_iar(args):
    path = norm(args.project)
    here = os.path.dirname(path)
    root = ET.parse(path).getroot()
    configs = root.findall("./configuration")
    config = next((c for c in configs if not args.config or c.findtext("name") == args.config), None)
    if config is None:
        raise SystemExit(f"iar: no hay configuración {args.config!r} (hay: {[c.findtext('name') for c in configs]})")

    def option(name):
        for settings in config.findall("./settings"):
            if settings.findtext("name") == "ICCARM":
                for opt in settings.findall("./data/option"):
                    if opt.findtext("name") == name:
                        return [s.text.strip() for s in opt.findall("state") if s.text and s.text.strip()]
        return []

    def iar_path(value):
        value = value.replace("$PROJ_DIR$", here).replace("$TOOLKIT_DIR$", "\0")
        return None if "\0" in value else norm(value.replace("\\", "/"))

    includes = [p for p in (iar_path(v) for v in option("CCIncludePath2")) if p]
    base = PRESETS["iar-arm"] + [f"-I{p}" for p in includes] + [f"-D{d}" for d in option("CCDefines")]
    entries = []
    for name in root.iter("name"):
        if name.text and "$PROJ_DIR$" in name.text:
            source = iar_path(name.text.strip())
            if source and language_of(source):
                entries.append(entry(here, source, base, language_of(source)))
    return entries, {"project": path, "configuration": config.findtext("name"), "sources": len(entries)}


# ---------------------------------------------------------------- logs de build, make y ninja

COMPILER_RE = re.compile(r"(^|[-/\\])(cc|c\+\+|gcc|g\+\+|clang|clang\+\+|clang-cl|cl|armcc|armclang|iccarm|xcc)(\.exe)?$", re.I)


def parse_build_log(text, directory):
    """Líneas de compilación de un log (make, ninja -v, ...): compilador, -c y una fuente C o C++.
    "make: Entering directory" cambia la carpeta de las líneas siguientes."""
    entries = []
    dirs = [norm(directory)]
    for line in text.splitlines():
        m = re.search(r"Entering directory [`'\"]([^'\"`]+)['\"`]", line)
        if m:
            dirs.append(norm(m.group(1)))
            continue
        if re.search(r"Leaving directory", line):
            if len(dirs) > 1:
                dirs.pop()
            continue
        try:
            # Rutas de Windows: barras normales, así el modo POSIX no las toma como escapes.
            words = shlex.split(line.strip().replace("\\", "/"))
        except ValueError:
            continue
        # Prefijos como "ccache gcc ..." o "libtool --mode=compile gcc ...": buscar el compilador.
        start = next((i for i, w in enumerate(words[:4]) if COMPILER_RE.search(w)), None)
        if start is None or "-c" not in words and "/c" not in words:
            continue
        words = words[start:]
        files = [w for w in words[1:] if language_of(w) and not w.startswith("-")]
        if not files:
            continue
        cwd = dirs[-1]
        for source in files:
            args = [w for w in words if w != source]
            entries.append({"directory": cwd, "file": norm(os.path.join(cwd, source)), "arguments": args + [source]})
    return entries


def cmd_log(args):
    with open(args.logfile, encoding="utf-8", errors="replace") as f:
        entries = parse_build_log(f.read(), args.dir)
    return entries, {"log": norm(args.logfile), "sources": len(entries)}


def cmd_make(args):
    command = shlex.split(args.command) if args.command else ["make", "-nwk"]
    out = subprocess.run(command, cwd=args.dir, capture_output=True, text=True, errors="replace")
    entries = parse_build_log(out.stdout + "\n" + out.stderr, args.dir)
    return entries, {"command": command, "exit_code": out.returncode, "sources": len(entries)}


def cmd_ninja(args):
    out = subprocess.run(["ninja", "-C", args.dir, "-t", "compdb"], capture_output=True, text=True)
    if out.returncode != 0:
        raise SystemExit(f"ninja -t compdb falló: {out.stderr.strip()}")
    entries = [e for e in json.loads(out.stdout) if language_of(e.get("file", ""))]
    return entries, {"build_dir": norm(args.dir), "sources": len(entries)}


# ---------------------------------------------------------------- refinamiento con la base

NOT_FOUND_RE = re.compile(r"^'+([^']+)'+ file not found")


def cmd_refine(args):
    with open(args.cdb, encoding="utf-8") as f:
        entries = json.load(f)
    tree = Tree(args.root, DEFAULT_EXCLUDES + (args.exclude or []), ignore_case=args.ignore_case)
    missing = {}
    db = sqlite3.connect(f"file:{norm(args.db)}?mode=ro", uri=True)
    try:
        for message, path in db.execute(
                "SELECT error.message, file.path FROM error JOIN occurrence ON occurrence.element_id = error.id "
                "JOIN source_location ON source_location.id = occurrence.source_location_id "
                "JOIN file ON file.id = source_location.file_node_id"):
            m = NOT_FOUND_RE.match(message)
            if m:
                missing.setdefault(m.group(1), set()).add(norm(path))
    finally:
        db.close()
    added, still_missing = [], []
    for spec, includers in sorted(missing.items()):
        found = tree.candidates(spec)
        if not found:
            still_missing.append(spec)
            continue
        includer = sorted(includers)[0]
        directory = max(found, key=lambda c: common_prefix_len(c[1], includer))[0]
        if directory not in added:
            added.append(directory)
    for e in entries:
        args_list = e.get("arguments") or shlex.split(e.get("command", ""))
        present = {a[2:] for a in args_list if a.startswith("-I")}
        new = [f"-I{d}" for d in added if d not in present]
        if new:
            e["arguments"] = args_list[:1] + new + args_list[1:]
            e.pop("command", None)
    return entries, {"missing_in_db": len(missing), "include_dirs_added": added, "not_in_tree": still_missing}


# ---------------------------------------------------------------- main

def main(argv=None):
    # The help and the reports are Spanish text. Git Bash and pipes on Windows read UTF-8,
    # but Python writes the ANSI code page there unless told otherwise.
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(encoding="utf-8", errors="replace")
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)

    def common(p):
        p.add_argument("-o", "--output", required=True, help="compile_commands.json a escribir")
        p.add_argument("--report", help="también escribir el informe en este JSON")

    p = sub.add_parser("tree", help="inferir los flags recorriendo el árbol")
    common(p)
    p.add_argument("root")
    p.add_argument("--preset", choices=sorted(PRESETS), default="msvc" if os.name == "nt" else "clang")
    p.add_argument("--target", help="triple de --target, además del preset")
    p.add_argument("--std-c", default="c17")
    p.add_argument("--std-cxx", default="c++20")
    p.add_argument("-D", "--define", action="append")
    p.add_argument("-I", "--include", action="append", help="carpeta de include extra (SDK, generados)")
    p.add_argument("--exclude", action="append", help="glob de carpetas o archivos a saltear")
    p.add_argument("--ext", help="extensiones de fuente, separadas por comas")
    p.add_argument("--index-headers", action="store_true", help="indexar también los encabezados como unidades")
    p.add_argument("--ignore-case", action=argparse.BooleanOptionalAction, default=os.name == "nt")
    p.set_defaults(func=cmd_tree)

    p = sub.add_parser("vcxproj", help="leer un .vcxproj o una .sln")
    common(p)
    p.add_argument("project")
    p.add_argument("--config", default="Release")
    p.add_argument("--platform", default="x64")
    p.set_defaults(func=cmd_vcxproj)

    p = sub.add_parser("keil", help="leer un proyecto de Keil MDK (.uvprojx)")
    common(p)
    p.add_argument("project")
    p.add_argument("--target", help="nombre del target (el primero por defecto)")
    p.set_defaults(func=cmd_keil)

    p = sub.add_parser("iar", help="leer un proyecto de IAR Embedded Workbench (.ewp)")
    common(p)
    p.add_argument("project")
    p.add_argument("--config", help="nombre de la configuración (la primera por defecto)")
    p.set_defaults(func=cmd_iar)

    p = sub.add_parser("log", help="leer las líneas de compilación de un log de build")
    common(p)
    p.add_argument("logfile")
    p.add_argument("--dir", required=True, help="carpeta desde la que corrió el build")
    p.set_defaults(func=cmd_log)

    p = sub.add_parser("make", help="correr make -nwk y leer su salida")
    common(p)
    p.add_argument("dir")
    p.add_argument("--command", help='otro comando de dry run (por defecto "make -nwk")')
    p.set_defaults(func=cmd_make)

    p = sub.add_parser("ninja", help="ninja -t compdb, filtrado a C y C++")
    common(p)
    p.add_argument("dir")
    p.set_defaults(func=cmd_ninja)

    p = sub.add_parser("refine", help="agregar -I según los 'file not found' de una base indexada")
    common(p)
    p.add_argument("cdb")
    p.add_argument("--db", required=True)
    p.add_argument("--root", required=True)
    p.add_argument("--exclude", action="append")
    p.add_argument("--ignore-case", action=argparse.BooleanOptionalAction, default=os.name == "nt")
    p.set_defaults(func=cmd_refine)

    args = parser.parse_args(argv)
    entries, report = args.func(args)
    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    with open(args.output, "w", encoding="utf-8") as f:
        json.dump(entries, f, indent=1)
    if args.report:
        with open(args.report, "w", encoding="utf-8") as f:
            json.dump(report, f, indent=1)
    summary = {k: (len(v) if isinstance(v, (list, dict)) and k not in ("include_dirs_added", "not_in_tree") else v)
               for k, v in report.items()}
    log(f"{args.output}: {len(entries)} entradas; " + json.dumps(summary, ensure_ascii=False))
    if not entries:
        log("ninguna entrada: revisar la carpeta, las extensiones o el proyecto")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
