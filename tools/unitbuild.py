"""Building single units in a private directory (used by asmdiff.py and check_unit.py, so that
several people or agents can check their work at the same time without touching build/), and
generating asm/ from the ROM (used by configure.py)."""
import hashlib
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import constants  # noqa: E402
import gfx  # noqa: E402
import pack  # noqa: E402
import palettes  # noqa: E402
import parts  # noqa: E402
import samples  # noqa: E402
import songs  # noqa: E402
import sprites  # noqa: E402
from datatypes import included_tables  # noqa: E402
from scripts import LANGUAGES  # noqa: E402
from symbols import binutil, data_label, load_programs  # noqa: E402

# asm/ and data/ are written from these and baserom.gba; asm/.stamp and data/.stamp hold their hash
CONFIG = [f"config/{folder}{name}.txt" for folder in ("", "mario_bros/", "mario_bros_boot/", "mario_bros_battle/")
          for name in ("symbols", "units")] + ["config/rom.sha1"]
ASM_INPUTS = [*CONFIG, "config/pool_numbers.txt", "tools/disasm.py", "tools/symbols.py"]
DATA_INPUTS = [*CONFIG, "tools/constants.py", "tools/datatypes.py", "tools/extract.py", "tools/gfx.py", "tools/initializers.py",
               "tools/lz77.py", "tools/m4a_songs.py", "tools/pack.py", "tools/palettes.py", "tools/parts.py", "tools/samples.py",
               "tools/scripts.py", "tools/sensor_records.py", "tools/songs.py", "tools/sprites.py", "tools/stabs.py", "tools/symbols.py",
               "tools/texts.py", "tools/tile_colors.py"]


STRUCTURE = re.compile(r"(?ms)^(?:struct|union|enum|class) \w*[^;{}()]*\{.*?^\}[^;]*;")
# What sounds, pictures, colors and sprites are in the ROM -> in data/, and the tool that turns them back. Behind it can stand
# how it is packed (pack.FORMATS).
ASSETS = {".sample": (".wav", samples), ".song": (".song.txt", songs), ".palette": (".pal", palettes), ".4bpp": (".png", gfx),
          ".8bpp": (".png", gfx), ".tilemap": (".tilemap", pack), ".cells": (".sprite.json", sprites), ".anims": (".sprite.json", sprites)}
ASSET = re.compile(r'"(build/assets/[^"]+)"')
DATA_KINDS = (".s", ".txt", *(f".{name}.script" for name in LANGUAGES))


def structures():
    """The structures of the game as they are written in the headers and sources, without comments."""
    for top in "include", "src":
        for folder, folders, files in os.walk(os.path.join(ROOT, top)):
            folders.sort()
            for name in sorted(files):
                with open(os.path.join(folder, name), encoding="utf-8") as f:
                    text = f.read()
                yield from ("".join(re.sub(r"(?s)/\*.*?\*/", "", m[0]).split()) for m in STRUCTURE.finditer(text))


def key_of(folder, inputs):
    h = hashlib.sha1()
    if folder == "data":  # the sources say which tables they want, the structures what they look like, the constants their names
        h.update(repr(([sorted(included_tables(p).items()) for p in load_programs()], *structures(), constants.constants())).encode())
    for p in inputs:
        h.update(open(os.path.join(ROOT, p), "rb").read())
    return h.hexdigest()


def asm_is_current():
    return is_current("asm", ASM_INPUTS)


def is_current(folder, inputs):
    stamp = os.path.join(ROOT, folder, ".stamp")
    return os.path.exists(stamp) and open(stamp).read().strip() == key_of(folder, inputs)


def mark_current(folder, inputs):
    with open(os.path.join(ROOT, folder, ".stamp"), "w") as f:
        f.write(key_of(folder, inputs) + "\n")


def mark_asm_current():
    mark_current("asm", ASM_INPUTS)


def changed_files(folder):
    """The generated files that somebody changed since."""
    stamp = os.path.join(ROOT, folder, ".stamp")
    if not os.path.exists(stamp):
        return []
    files = (os.path.join(path, f) for path, _, names in os.walk(os.path.join(ROOT, folder)) for f in names)
    return sorted(os.path.relpath(f, ROOT) for f in files if os.path.getmtime(f) > os.path.getmtime(stamp) + 1)


def generate(folder, what, inputs, tool):
    """Runs a tool that writes asm/ or data/ from baserom.gba, if that has not been done since config/ changed. The game's
    code and data are not in the repository."""
    if is_current(folder, inputs):
        return
    rom = os.path.join(ROOT, "baserom.gba")
    if not os.path.exists(rom):
        sys.exit(f"baserom.gba is missing: {folder}/ ({what}) is generated from your copy of the game, see README.md")
    want = open(os.path.join(ROOT, "config/rom.sha1")).read().split()[0]
    if hashlib.sha1(open(rom, "rb").read()).hexdigest() != want:
        sys.exit(f"baserom.gba is not the expected ROM (SHA-1 {want}), see README.md")
    print(f"generating {folder}/ from baserom.gba", file=sys.stderr)
    subprocess.run([sys.executable, *tool], cwd=ROOT, check=True)
    mark_current(folder, inputs)


def generate_asm():
    """asm/UNIT/FUNC.s, the original assembly of every function (up to a minute)."""
    generate("asm", "the original assembly", ASM_INPUTS, ["tools/disasm.py", "--write"])


def generate_data():
    """data/, the tables, scripts, texts, graphics, maps and sounds of the game."""
    changed = [] if is_current("data", DATA_INPUTS) else changed_files("data")
    if changed:
        sys.exit(f"config/ or the tools have changed, so data/ has to be written again, but you changed {', '.join(changed[:5])}"
                 f"{' ...' if len(changed) > 5 else ''}: move data/ away and bring your changes into the new files")
    generate("data", "the game's data", DATA_INPUTS, ["tools/extract.py"])


def unit_source(name, program=None):
    """Source of a unit relative to the root: src/UNIT.cpp, src/UNIT.c or src/UNIT.s (code that was
    hand-written assembly in the original, assembled like the expected objects), or what tools/extract.py wrote to data/.
    A program that shares sources with another one has the file in that one's folder, if not in its own."""
    path = name if name.startswith("data/") else f"src/{name}"
    kinds = DATA_KINDS if name.startswith("data/") else (".cpp", ".c", ".s")
    found = [path + k for k in kinds if os.path.exists(os.path.join(ROOT, path + k))]
    if not found and program and program.shared and name.startswith(program.name + "/"):
        return unit_source(program.shared + name[len(program.name):])
    if len(found) != 1:
        sys.exit(f"{name}: {' and '.join(found)}: a unit has one source file" if found else
                 f"config/units.txt: {path}{kinds[0]} does not exist")
    return found[0]


def data_tool(source):
    """The tool that makes assembly of the texts (NAME.txt) or scripts (NAME.LANGUAGE.script) in data/, or None."""
    return {".txt": "texts", ".script": "scripts"}.get(os.path.splitext(source)[1])


def text_parts(source):
    """The files that a list of scripts or texts takes in (tools/parts.py), none for another source."""
    path = os.path.join(ROOT, source)
    found = parts.included(path) if data_tool(source) else [path]
    return [os.path.relpath(p, ROOT) for p in found] if found != [path] else []


def assets(source):
    """The files that an assembly file in data/ includes from build/assets/: (file, what it is made from, tool)."""
    if not (source.startswith("data/") and source.endswith(".s")):
        return []
    with open(os.path.join(ROOT, source), encoding="latin-1") as f:
        found = dict.fromkeys(ASSET.findall(f.read()))
    plain = {file: os.path.splitext(file)[0] if os.path.splitext(file)[1] in pack.FORMATS else file for file in found}
    pieces = [(file, *os.path.splitext(name)) for file, name in plain.items()]
    return [(file, stem.replace("build/assets", "data", 1) + ASSETS[kind][0], ASSETS[kind][1]) for file, stem, kind in pieces]


def expected_source(program, name):
    """Assembly source of a unit's original code: every function from asm/UNIT/FUNC.s, and its data (Program.data_of)."""
    funcs, data = [s for unit in program.units if unit[2] == name for s in program.funcs(unit)], program.data_of(name)
    lines = ['\t.include "asm/macros.inc"', "\t.syntax unified", "\t.text"]
    for s in funcs:
        if s.kind == "arm":
            start = "arm_func_start"
        else:
            start = "thumb_func_start" if s.addr % 4 == 0 else "non_word_aligned_thumb_func_start"
        lines += [f"\t{start} {s.name}", f'\t.include "asm/{name}/{s.name}.s"', f"\tfunc_end {s.name}", ""]
    lines.append("\t.align 2, 0")
    for start, end, _, section in data:
        lines += [f"\t.section {section}", f"\t.balign {min(start & -start, 4)}", f"{data_label((start, end, name, section))}:",
                  f'\t.incbin "baserom.gba", 0x{start - program.base:X}, 0x{end - start:X}']
    return "\n".join(lines) + "\n"


class Project:
    def __init__(self):
        self.programs = load_programs()
        self.units = [u for p in self.programs for u in p.units]

    def program_of(self, unit):
        return next(p for p in self.programs if unit in p.units or unit[2] in p.data_units)

    def unit(self, name):
        """(start, end, name), for a file of nothing but data those of its first section."""
        for u in self.units + [d[:3] for p in self.programs for d in p.unit_data]:
            if u[2] == name:
                return u
        sys.exit(f"unknown unit {name} (see config/units.txt)")

    def units_of_func(self, name):
        """The units with a function of this name: one in every program it is built into."""
        found = [next(u for u in p.units if u[0] <= s.addr < u[1])
                 for p in self.programs for s in p.syms.values() if s.name == name and s.is_func]
        if not found:
            sys.exit(f"{name} is not a function in config/")
        return found

    def funcs(self, unit):
        return self.program_of(unit).funcs(unit)

    def build_expected(self, unit, tmp):
        generate_asm()  # only does something when config/ has changed
        src = os.path.join(tmp, unit[2].replace("/", "_") + ".expected.s")
        obj = src[:-2] + ".o"
        with open(src, "w") as f:
            f.write(expected_source(self.program_of(unit), unit[2]))
        run([binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "-o", obj, src])
        return obj

    def build_src(self, unit, tmp):
        """The unit's source compiled or assembled into tmp."""
        program = self.program_of(unit)
        src = unit_source(unit[2], program)
        obj = os.path.join(tmp, unit[2].replace("/", "_") + ".o")
        tool = data_tool(src)
        if tool:
            section = program.data_of(unit[2])[0][3]
            run([sys.executable, f"tools/{tool}.py", *src.split(".")[1:-1], section, src, obj[:-2] + ".s"])
            src = obj[:-2] + ".s"
        src = private_assets(src, obj[:-2] + ".s", tmp)
        if src.endswith(".s"):
            run([binutil("as"), "-mcpu=arm7tdmi", "-I", ".", *(["--defsym", program.define + "=1"] if program.define else []), "-o", obj, src])
        else:
            run([sys.executable, os.path.join(ROOT, "tools/agbcc.py"), *(["-D" + program.define] if program.define else []), "-o", obj, src])
        return obj


def private_assets(src, copy, tmp):
    """Makes what the source includes from build/assets/ in tmp, and a copy of the source that takes it from there."""
    needed = assets(src)
    if not needed:
        return src
    for file, source, tool in needed:
        out = file.replace("build/assets", os.path.join(tmp, "assets"), 1)
        os.makedirs(os.path.dirname(out), exist_ok=True)
        tool.encode_file(source, out)
    with open(os.path.join(ROOT, src), encoding="latin-1") as f, open(copy, "w", encoding="latin-1") as o:
        o.write(f.read().replace('"build/assets/', f'"{tmp}/assets/'))
    return copy


def run(cmd):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    out = "\n".join(l for l in (r.stdout + r.stderr).split("\n")
                    if l.strip() and "use of r13 is deprecated" not in l and l.strip() != "Assembler messages:"
                    and not l.endswith("Assembler messages:"))
    if r.returncode != 0:
        print(out)
        sys.exit(r.returncode)
    return r
