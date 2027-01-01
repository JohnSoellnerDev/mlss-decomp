#!/usr/bin/env python3
"""Compare a function with the original: what the compiler makes of your source against the original
assembly, line by line.

    tools/asmdiff.py FUNC
    tools/asmdiff.py CLASS::METHOD     # CLASS::CLASS and CLASS::~CLASS as well

Prints MATCH when code and relocations are identical, otherwise a unified diff (- original,
+ yours), for every program the function is built into (Mario Bros. and its battle share
sources). Offsets are relative to the function start. Builds in a private temporary
directory, so it can run while others build.
"""
import difflib
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from symbols import binutil  # noqa: E402
from unitbuild import Project  # noqa: E402


def disasm(obj, func, symbols={}, sections={}):
    """The lines of a function. symbols: {name: address}, to give a place inside a table the name it has in config/.
    sections: {name: address} of the data of the unit."""
    names = {a: n for n, a in symbols.items()}
    table = subprocess.run([binutil("objdump"), "-t", obj], cwd=ROOT, capture_output=True, text=True).stdout
    local = [(section, int(value, 16), name) for value, section, name in
             re.findall(r"^([0-9a-f]{8}) l .{5} (\.\w+)\t[0-9a-f]{8} (\w+)$", table, re.M) if name in symbols]
    out = subprocess.run([binutil("objdump"), "-d", "-r", "-z", "--disassemble=" + func, obj],
                         cwd=ROOT, capture_output=True, text=True).stdout
    lines, start = [], None
    # a call of a static function is resolved already: written like one with a relocation
    out = re.sub(r"^(\s*[0-9a-f]+:\s+)[0-9a-f]{4} [0-9a-f]{4}\s+bl\s+[0-9a-f]+ <([\w.$]+)>\n(?!.*R_ARM_)",
                 r"\1f7ff fffe bl\n\1R_ARM_THM_CALL\t\2\n", out, flags=re.M)
    for line in out.split("\n"):
        m = re.match(r"^\s*([0-9a-f]+):\s+(.*)$", line)
        if not m:
            continue
        off = int(m.group(1), 16)
        start = off if start is None else start
        body = re.sub(r"\s+", " ", m.group(2)).strip()
        body = re.sub(r"<[^>]*>", "", body)  # objdump's symbol+offset hints differ between objects
        body = re.sub(r"\s*@ \(.*$", "", body)  # literal address comments
        # branch targets relative to the function start
        body = re.sub(r"^(\S+ (?:\S+ )?b[a-z.]*) ([0-9a-f]+)\s*$",
                      lambda b: f"{b.group(1)} +0x{int(b.group(2), 16) - start:x}", body)
        # relocations against the section (local labels, jump tables): relative to the function
        body = re.sub(r"(\.text)\+0x([0-9a-f]+)", lambda r: f"{r.group(1)}+<func+0x{int(r.group(2), 16) - start:x}>", body)
        lines.append(f"{off - start:5x}: {body}")
    # a call with a relocation: the encoded offset is a placeholder, the relocation says where
    for i in range(len(lines) - 1):
        if lines[i] and "R_ARM_" in lines[i + 1] and lines[i + 1].split(":")[0] == lines[i].split(":")[0]:
            lines[i] = re.sub(r" \+0x-?[0-9a-f]+$", "", lines[i])
            # a word relative to the section (local label, jump table): the addend sits in the
            # word itself and depends on where the function is in the object
            if re.search(r"R_ARM_ABS32\s+\.text$", lines[i + 1]):
                lines[i] = re.sub(r"[0-9a-f]{8} \.word 0x([0-9a-f]+)$",
                                  lambda w: f".word <func+0x{int(w.group(1), 16) - start:x}>", lines[i])
            # the address of a symbol, with or without an offset
            m = re.search(r"R_ARM_ABS32\s+(\.?\w+)$", lines[i + 1])
            w = re.match(r"(.*): [0-9a-f]{8} \.word 0x([0-9a-f]+)$", lines[i])
            # a static variable or table: given as its place in the section
            before = [(value, name) for section, value, name in local if m and w and section == m.group(1) and value <= int(w.group(2), 16)]
            if before:
                value, name = max(before)
                addr = symbols[name] + int(w.group(2), 16) - value
                lines[i] = f"{w.group(1)}: .word"
                lines[i + 1] = f"{w.group(1)}: R_ARM_ABS32 " + names.get(addr, f"0x{addr:08X}")
            elif m and w and m.group(1) in sections:  # a string or a table of a function
                addr = sections[m.group(1)] + int(w.group(2), 16)
                lines[i], lines[i + 1] = f"{w.group(1)}: {addr:08x} .word 0x{addr:08x}", None
            if m and w and m.group(1) in symbols:
                addr = symbols[m.group(1)] + int(w.group(2), 16)
                lines[i] = f"{w.group(1)}: .word"
                lines[i + 1] = f"{w.group(1)}: R_ARM_ABS32 " + names.get(addr, f"0x{addr:08X}")
    return [line for line in lines if line]


def method_symbol(p, name):
    """The symbol of a method given as CLASS::METHOD."""
    cls, method = name.split("::")
    start = {cls: "__", "~" + cls: "_._"}.get(method, method + "__") + f"{len(cls)}{cls}"
    found = [s.name for q in p.programs for s in q.syms.values() if s.is_func and s.name.startswith(start)]
    if len(found) != 1:
        sys.exit(f"{name}: " + (" or ".join(found) if found else "not in config/symbols.txt"))
    return found[0]


def main(func):
    p = Project()
    if "::" in func:
        func = method_symbol(p, func)
    units = p.units_of_func(func)
    return max([compare(p, unit, func, f" in {unit[2]}" if len(units) > 1 else "") for unit in units])


def compare(p, unit, func, where):
    """Prints how the function of one unit compares; 0 when it is identical."""
    with tempfile.TemporaryDirectory(prefix="asmdiff-") as tmp:
        exp = p.build_expected(unit, tmp)
        mine = p.build_src(unit, tmp)
        syms = p.program_of(unit).syms.values()
        symbols = {name: s.addr for s in syms for name in s.names("dup") + s.names("end")} | {s.name: s.addr for s in syms}
        sections = {section: start for start, _, _, section in reversed(p.program_of(unit).data_of(unit[2]))}
        a, b = disasm(exp, func, symbols, sections), disasm(mine, func, symbols, sections)
    if not b:
        sys.exit(f"{func} is not in src/{unit[2]}")
    if a == b:
        print(f"MATCH {func}{where} ({len(a)} lines)")
        return 0
    sys.stdout.writelines(l + "\n" for l in difflib.unified_diff(a, b, "original", "yours" + where, lineterm="", n=3))
    return 1


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
