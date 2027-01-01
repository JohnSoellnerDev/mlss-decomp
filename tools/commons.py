#!/usr/bin/env python3
"""The order of the C variables without a value (COMMON) in RAM: a piece of linker script.

    tools/commons.py -o OUT SYMBOLS.txt OBJECT...

The compiler leaves it to the linker to place such variables, and the linker takes them in the order of a hash
of their names. The original names are not known, so the order comes from the addresses in SYMBOLS.txt here.
Variables that are not in there follow after the last one. Sizes and alignments are those in the objects.
"""
import argparse
import re
import subprocess

from symbols import binutil, load_symbols

COMMON = re.compile(r"^([0-9a-f]{8}) .* \*COM\*\t([0-9a-f]{8}) (\S+)$", re.M)  # size, alignment, name


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("-o", required=True)
    parser.add_argument("symbols")
    parser.add_argument("objects", nargs="+")
    args = parser.parse_args()

    address = {s.name: a for a, s in load_symbols(args.symbols).items() if s.kind == "ram"}
    table = subprocess.run([binutil("objdump"), "-t", *args.objects], capture_output=True, text=True, check=True).stdout
    commons = {}
    for size, align, name in COMMON.findall(table):
        old = commons.get(name, (0, 1))
        commons[name] = max(old[0], int(size, 16)), max(old[1], int(align, 16))

    with open(args.o, "w") as f:
        f.write(f". = ALIGN({max(align for _, align in commons.values())});\n")  # of the section they are in together
        for name in sorted(commons, key=lambda name: (address.get(name, 1 << 32), name)):
            size, align = commons[name]
            f.write(f". = ALIGN({align});\n{name} = .;\n. += 0x{size:X};\n")


if __name__ == "__main__":
    main()
