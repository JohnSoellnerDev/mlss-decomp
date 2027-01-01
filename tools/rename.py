#!/usr/bin/env python3
"""Rename a function, table or variable everywhere: config/, asm/ (file name too), src/, include/.

    tools/rename.py OLD NEW

A name that both programs have changes in both. data/ is written again with the new name.

Not for methods: their symbols are made of the names of the class and the types of the arguments
(`clear__15MiniObjListBase`). Change those in the source and in config/symbols.txt.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from symbols import load_programs, write_symbols  # noqa: E402
from unitbuild import asm_is_current, mark_asm_current  # noqa: E402


def main(old, new):
    if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", new):
        sys.exit(f"not a C identifier: {new}")
    programs = load_programs()
    found = {name: [(s, p) for p in programs for s in p.syms.values() if s.name == name] for name in (old, new)}
    if not found[old]:
        sys.exit(f"{old} is not in config/")
    if found[new]:
        sys.exit(f"{new} exists already (0x{found[new][0][0].addr:08X})")
    asm_current = asm_is_current()
    for sym, program in found[old]:
        sym.name = new
        write_symbols(program.symbols_path, program.syms)
        unit = next((u[2] for u in program.units if u[0] <= sym.addr < u[1]), None)
        if sym.is_func and unit and os.path.exists(os.path.join(ROOT, "asm", unit, old + ".s")):
            os.rename(os.path.join(ROOT, "asm", unit, old + ".s"), os.path.join(ROOT, "asm", unit, new + ".s"))
    word = re.compile(r"(?<![A-Za-z0-9_])" + re.escape(old) + r"(?=_refs\.inc|(?![A-Za-z0-9_]))")
    changed = 0
    for top in ("asm", "src", "include"):
        for dp, _, files in os.walk(os.path.join(ROOT, top)):
            for fn in files:
                if not fn.endswith((".s", ".c", ".cpp", ".h", ".inc")):
                    continue
                p = os.path.join(dp, fn)
                text = open(p).read()
                if old not in text:
                    continue
                text2 = word.sub(new, text)
                if text2 != text:
                    open(p, "w").write(text2)
                    changed += 1
    if asm_current:
        mark_asm_current()  # asm/ is renamed in place: what configure.py would generate now
    subprocess.run([sys.executable, os.path.join(ROOT, "configure.py")], check=True)
    print(f"{old} -> {new} ({', '.join(f'0x{s.addr:08X}' for s, _ in found[old])}), {changed} files changed")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
