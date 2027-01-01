"""Building single units in a private directory (used by asmdiff.py and check_unit.py, so that
several people or agents can check their work at the same time without touching build/), and
generating asm/ from the ROM (used by configure.py)."""
import hashlib
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from symbols import binutil, data_label, load_programs  # noqa: E402

# asm/ is written from these and baserom.gba; asm/.stamp holds their hash
ASM_INPUTS = ["config/symbols.txt", "config/units.txt", "config/mario_bros/symbols.txt",
              "config/mario_bros/units.txt", "config/pool_numbers.txt", "config/rom.sha1", "tools/disasm.py", "tools/symbols.py"]
ASM_STAMP = os.path.join(ROOT, "asm/.stamp")


def asm_key():
    h = hashlib.sha1()
    for p in ASM_INPUTS:
        h.update(open(os.path.join(ROOT, p), "rb").read())
    return h.hexdigest()


def asm_is_current():
    return os.path.exists(ASM_STAMP) and open(ASM_STAMP).read().strip() == asm_key()


def mark_asm_current():
    with open(ASM_STAMP, "w") as f:
        f.write(asm_key() + "\n")


def generate_asm():
    """asm/UNIT/FUNC.s, the original assembly of every function, disassembled from baserom.gba.
    The game's code is not in the repository; this runs when config/ changed (up to a minute)."""
    if asm_is_current():
        return
    rom = os.path.join(ROOT, "baserom.gba")
    if not os.path.exists(rom):
        sys.exit("baserom.gba is missing: asm/ (the original assembly) is generated from your copy of "
                 "the game, see README.md")
    want = open(os.path.join(ROOT, "config/rom.sha1")).read().split()[0]
    if hashlib.sha1(open(rom, "rb").read()).hexdigest() != want:
        sys.exit(f"baserom.gba is not the expected ROM (SHA-1 {want}), see README.md")
    print("generating asm/ from baserom.gba", file=sys.stderr)
    subprocess.run([sys.executable, os.path.join(ROOT, "tools/disasm.py"), "--write"], cwd=ROOT, check=True)
    mark_asm_current()


def unit_source(name):
    """Source of a unit relative to the root: src/UNIT.cpp, src/UNIT.c or src/UNIT.s (code that was
    hand-written assembly in the original, assembled like the expected objects)."""
    found = [p for p in (f"src/{name}.cpp", f"src/{name}.c", f"src/{name}.s") if os.path.exists(os.path.join(ROOT, p))]
    if len(found) != 1:
        sys.exit(f"{name}: {' and '.join(found)}: a unit has one source file" if found else
                 f"config/units.txt: src/{name}.cpp does not exist")
    return found[0]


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
        lines += [f"\t.section {section}", "\t.align 2, 0", f"{data_label((start, end, name, section))}:",
                  f'\t.incbin "baserom.gba", 0x{start - 0x08000000:X}, 0x{end - start:X}']
    return "\n".join(lines) + "\n"


class Project:
    def __init__(self):
        self.programs = load_programs()
        self.units = [u for p in self.programs for u in p.units]

    def program_of(self, unit):
        return next(p for p in self.programs if unit in p.units)

    def unit(self, name):
        for u in self.units:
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
