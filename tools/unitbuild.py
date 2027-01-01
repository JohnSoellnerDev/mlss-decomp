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
from datatypes import included_tables  # noqa: E402
from scripts import LANGUAGES  # noqa: E402
from symbols import binutil, data_label, load_programs  # noqa: E402

# asm/ and data/ are written from these and baserom.gba; asm/.stamp and data/.stamp hold their hash
ASM_INPUTS = ["config/symbols.txt", "config/units.txt", "config/mario_bros/symbols.txt",
              "config/mario_bros/units.txt", "config/pool_numbers.txt", "config/rom.sha1", "tools/disasm.py", "tools/symbols.py"]
DATA_INPUTS = ["config/symbols.txt", "config/units.txt", "config/mario_bros/symbols.txt",
               "config/mario_bros/units.txt", "config/rom.sha1", "tools/datatypes.py", "tools/extract.py",
               "tools/initializers.py", "tools/scripts.py", "tools/stabs.py", "tools/symbols.py", "tools/texts.py"]


STRUCTURE = re.compile(r"(?ms)^(?:struct|union|enum|class) \w*[^;{}()]*\{.*?^\}[^;]*;")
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
    if folder == "data":  # the sources say which tables they want, and the structures what the tables look like
        h.update(repr(([sorted(included_tables(p).items()) for p in load_programs()], *structures())).encode())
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


def unit_source(name):
    """Source of a unit relative to the root: src/UNIT.cpp, src/UNIT.c or src/UNIT.s (code that was
    hand-written assembly in the original, assembled like the expected objects), or what tools/extract.py wrote to data/."""
    path = name if name.startswith("data/") else f"src/{name}"
    kinds = DATA_KINDS if name.startswith("data/") else (".cpp", ".c", ".s")
    found = [path + k for k in kinds if os.path.exists(os.path.join(ROOT, path + k))]
    if len(found) != 1:
        sys.exit(f"{name}: {' and '.join(found)}: a unit has one source file" if found else
                 f"config/units.txt: {path}{kinds[0]} does not exist")
    return found[0]


def data_tool(source):
    """The tool that makes assembly of the texts (NAME.txt) or scripts (NAME.LANGUAGE.script) in data/, or None."""
    return {".txt": "texts", ".script": "scripts"}.get(os.path.splitext(source)[1])


def expected_source(name, funcs, data=()):
    """Assembly source of a unit's original code: every function from asm/UNIT/FUNC.s, and its data (Program.data_of)."""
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
                  f'\t.incbin "baserom.gba", 0x{start - 0x08000000:X}, 0x{end - start:X}']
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

    def unit_of(self, addr):
        return next((u for u in self.units if u[0] <= addr < u[1]), None)

    def func(self, name):
        s = next((s for p in self.programs for s in p.syms.values() if s.name == name and s.is_func), None)
        if s is None:
            sys.exit(f"{name} is not a function in config/")
        return s

    def funcs(self, unit):
        return self.program_of(unit).funcs(unit)

    def build_expected(self, unit, tmp):
        generate_asm()  # only does something when config/ has changed
        src = os.path.join(tmp, unit[2].replace("/", "_") + ".expected.s")
        obj = src[:-2] + ".o"
        with open(src, "w") as f:
            f.write(expected_source(unit[2], self.funcs(unit), self.program_of(unit).data_of(unit[2])))
        run([binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "-o", obj, src])
        return obj

    def build_src(self, unit, tmp):
        """The unit's source compiled or assembled into tmp."""
        src = unit_source(unit[2])
        obj = os.path.join(tmp, unit[2].replace("/", "_") + ".o")
        tool = data_tool(src)
        if tool:
            section = self.program_of(unit).data_of(unit[2])[0][3]
            run([sys.executable, f"tools/{tool}.py", *src.split(".")[1:-1], section, src, obj[:-2] + ".s"])
            src = obj[:-2] + ".s"
        if src.endswith(".s"):
            run([binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "-o", obj, src])
        else:
            run([sys.executable, os.path.join(ROOT, "tools/agbcc.py"), "-o", obj, src])
        return obj


def run(cmd):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    out = "\n".join(l for l in (r.stdout + r.stderr).split("\n")
                    if l.strip() and "use of r13 is deprecated" not in l and l.strip() != "Assembler messages:"
                    and not l.endswith("Assembler messages:"))
    if r.returncode != 0:
        print(out)
        sys.exit(r.returncode)
    return r
