#!/usr/bin/env python3
"""Split a unit into several units at function boundaries: config/units.txt gets the new
ranges and src/UNIT.c is cut into one file per new unit (each keeps the declarations at the top
of the old file and gets prototypes for the functions it calls in the other pieces).

    tools/split_unit.py UNIT ADDR...       # new units start at these function addresses
    tools/split_unit.py ... --dry-run      # only print the pieces

The new files are named code_ADDR, next to the old one. Rename them, move what belongs into their
headers, and check the result with tools/bin/ninja (and `ninja expected`).
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from symbols import load_symbols, load_units  # noqa: E402


def find_blocks(text, unit, funcs):
    """Start offset of each function's block in the C file (address order)."""
    starts = []
    for s in funcs:
        m = re.search(rf'^[A-Za-z_][\w \t\*]*?\b{re.escape(s.name)}\s*\([^;{{}}]*\)\s*\{{', text, re.M | re.S)
        if not m:
            sys.exit(f"{s.name}: not found in src/{unit}.c")
        pos = m.start()
        # comment lines directly above the function belong to it
        while True:
            prev = text.rfind("\n", 0, pos - 1) + 1
            line = text[prev:pos].strip()
            if pos > 0 and (line.startswith("//") or line.startswith("/*") or line.startswith("*")):
                pos = prev
            else:
                break
        starts.append(pos)
    if starts != sorted(starts):
        sys.exit(f"src/{unit}.c: functions are not in address order")
    return starts


def declaration(block):
    """Prototype of the function defined in a block."""
    body = re.sub(r"^\s*(//[^\n]*\n|/\*.*?\*/\s*)*", "", block, flags=re.S)
    return " ".join(body[:body.index("{")].split()) + ";"


def main(argv):
    dry = "--dry-run" in argv
    argv = [a for a in argv if a != "--dry-run"]
    if len(argv) < 2:
        sys.exit(__doc__)
    unit = argv[0]
    units = load_units(os.path.join(ROOT, "config/units.txt"))
    syms = load_symbols(os.path.join(ROOT, "config/symbols.txt"))
    try:
        ustart, uend, _ = next(u for u in units if u[2] == unit)
    except StopIteration:
        sys.exit(f"unknown unit {unit}")
    funcs = [s for a, s in sorted(syms.items()) if ustart <= a < uend and s.is_func]
    src = os.path.join(ROOT, "src", unit + ".c")
    text = open(src).read()
    starts = find_blocks(text, unit, funcs)

    cuts = sorted(int(a, 16) for a in argv[1:])
    by_addr = {f.addr: k for k, f in enumerate(funcs)}
    for c in cuts:
        if c not in by_addr or c == ustart:
            sys.exit(f"{c:08X} is not a function start inside {unit} (other than the first)")
        if c % 4:
            sys.exit(f"{c:08X} is not 4-byte aligned")

    bounds = [ustart] + cuts + [uend]
    pieces = []
    for a, b in zip(bounds, bounds[1:]):
        ks = [k for k, f in enumerate(funcs) if a <= f.addr < b]
        pieces.append((a, b, unit if a == ustart else os.path.join(os.path.dirname(unit), f"code_{a:08X}"), ks))

    pre = text[:starts[0]]
    blocks = [text[starts[k]:(starts[k + 1] if k + 1 < len(funcs) else len(text))] for k in range(len(funcs))]
    decl = {k: declaration(blocks[k]) for k in range(len(funcs))}

    out = {}
    for a, b, name, ks in pieces:
        body = "".join(blocks[k] for k in ks).rstrip("\n") + "\n"
        protos = []
        for k in range(len(funcs)):
            if k in ks:
                continue
            n = funcs[k].name
            if re.search(rf"\b{re.escape(n)}\b", body) and not re.search(rf"\b{re.escape(n)}\s*\(", pre):
                protos.append(decl[k])
        head = pre.rstrip("\n") + "\n"
        if protos:
            head += "\n" + "\n".join(protos) + "\n"
        out[name] = head + "\n" + body
        print(f"{a:08X} {b:08X} {name:16} {len(ks):3} functions")
    if dry:
        return

    for name, t in out.items():
        open(os.path.join(ROOT, "src", name + ".c"), "w").write(t)
    lines = open(os.path.join(ROOT, "config/units.txt")).read().split("\n")
    new = []
    for line in lines:
        f = line.split("#")[0].split()
        if len(f) == 3 and f[2] == unit:
            new += [f"{a:08X} {b:08X} {name}" for a, b, name, _ in pieces]
        else:
            new.append(line)
    open(os.path.join(ROOT, "config/units.txt"), "w").write("\n".join(new))
    subprocess.run([sys.executable, os.path.join(ROOT, "configure.py")], check=True)


if __name__ == "__main__":
    main(sys.argv[1:])
