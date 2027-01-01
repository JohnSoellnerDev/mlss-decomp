"""Reading and writing the symbol and unit lists in config/ (standard library only)."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM_START = 0x08000000


class Sym:
    __slots__ = ("addr", "name", "kind", "size", "flags", "form")

    def __init__(self, addr, name, kind, size=None, flags=(), form=None):
        self.addr, self.name, self.kind, self.size, self.flags, self.form = addr, name, kind, size, set(flags), form

    @property
    def is_func(self):
        return self.kind in ("thumb", "arm")

    def names(self, flag):
        """The names this address has as a flag: names("dup"), names("end")."""
        return sorted(x.split("=", 1)[1] for x in self.flags if x.startswith(flag + "="))


def load_symbols(path):
    """config/symbols.txt: `ADDR NAME KIND [size=N] [flag...] [as=FORM]`; KIND thumb, arm, data, ram, label, number.

    Flags give an address a second name: `dup=NAME` for the routine a block of routines starts with,
    `end=NAME` for the end of the code in front of it (which name a pool word gets: tools/disasm.py,
    pool_word). `fixed` is a variable whose address the source gives as a number."""
    syms = {}
    for n, line in enumerate(open(path), 1):
        line = line.split("#")[0].split()
        if not line:
            continue
        addr, name, kind = int(line[0], 16), line[1], line[2]
        size, flags, form = None, [], None
        for extra in line[3:]:
            if extra.startswith("size="):
                size = int(extra[5:], 16)
            elif extra.startswith("as="):
                form = extra[3:]
            else:
                flags.append(extra)
        if addr in syms:
            sys.exit(f"{path}:{n}: address {addr:08X} defined twice")
        syms[addr] = Sym(addr, name, kind, size, flags, form)
    return syms


class Program:
    """One linked program: where it runs, its symbols and its code units. One that runs in RAM lies somewhere else in the
    ROM (rom). One that is built from sources of another program (shared) has these units under its own name, and the
    sources are compiled with its `define`."""

    def __init__(self, name, start, end, config, rom=None, shared=None, define=None):
        self.name, self.start, self.end, self.shared, self.define = name, start, end, shared, define
        self.rom = start if rom is None else rom
        self.base = start - self.rom + ROM_START  # the place of an address in baserom.gba: address - base
        self.symbols_path = os.path.join(ROOT, config, "symbols.txt")
        self.units_path = os.path.join(ROOT, config, "units.txt")
        self.syms = load_symbols(self.symbols_path)
        self.units = load_units(self.units_path)
        data = load_unit_data(self.units_path)
        self.unit_data = [d for d in data if start <= d[0] < end]
        self.unit_ram = [d for d in data if not start <= d[0] < end]
        names = {u[2] for u in self.units}
        self.data_units = list(dict.fromkeys(d[2] for d in self.unit_data if d[2] not in names))  # without functions

    def rom_range(self, start=None, end=None):
        """Where the program, or a part of it, lies in baserom.gba."""
        return (self.start if start is None else start) - self.base, (self.end if end is None else end) - self.base

    def funcs(self, unit):
        """The functions of a unit in ROM order."""
        start, end, _ = unit
        return [s for a, s in sorted(self.syms.items()) if start <= a < end and s.is_func]

    def data_of(self, unit_name):
        """The data that a unit's source gives itself: (start, end, name, section)."""
        return [d for d in self.unit_data if d[2] == unit_name]

    def all_syms(self):
        """The symbols, with a name for the data of each unit: what it holds (strings, tables of a function) has none."""
        return self.syms | {d[0]: Sym(d[0], data_label(d), "data", d[1] - d[0]) for d in self.unit_data if d[0] not in self.syms}

    def owns(self, unit_name):
        """Whether the unit is this program's own (Mario Bros. shares the library units of the game)."""
        return self.name == "mlss" or unit_name.startswith(self.name + "/")

    def parts(self, programs):
        """The programs that lie in this one."""
        inside = [p for p in programs if p is not self and self.rom <= p.rom < self.rom + self.end - self.start]
        return [p for p in inside if not any(p in q.parts(inside) for q in inside)]


def load_programs():
    """The game, and Mario Bros., which lies in its ROM as a program linked on its own: same RAM, other
    variables. Its units are called mario_bros/..., apart from the libraries both use. Two more lie in Mario Bros.: what
    it sends over the link cable to consoles without a cartridge. They run in EWRAM: first a program that receives the
    other one, then the battle, which is built from the sources of Mario Bros."""
    return [Program("mlss", 0x08000000, 0x09000000, "config"),
            Program("mario_bros", 0x08F50000, 0x08FDF73C, "config/mario_bros"),
            Program("mario_bros_boot", 0x02000000, 0x020051A0, "config/mario_bros_boot", rom=0x08F6F5C8),
            Program("mario_bros_battle", 0x02005800, 0x02025404, "config/mario_bros_battle", rom=0x08F7E268,
                    shared="mario_bros", define="BATTLE_PROGRAM")]


TITLES = {"config": "Mario & Luigi: Superstar Saga (EU, A88P)", "mario_bros": "Mario Bros., the program at 08F50000",
          "mario_bros_boot": "the program that receives the battle of Mario Bros. over the link cable",
          "mario_bros_battle": "the battle of Mario Bros. for consoles without a cartridge"}


def write_symbols(path, syms):
    with open(path, "w") as f:
        title = TITLES[os.path.basename(os.path.dirname(path))]
        f.write(f"# Symbols of {title}: ADDR NAME KIND [size=N] [as=FORM]\n"
                "# KIND: thumb/arm = function, data = ROM data, ram = EWRAM/IWRAM variable,\n"
                "# label = a place inside a function that other code refers to,\n"
                "# number = not an address: a number the linker gives (the C takes the address of the symbol)\n"
                "# The flag fixed: the source gives the address as a number\n"
                "# as=: what the data is that no source declares (tools/extract.py)\n")
        for s in sorted(syms.values(), key=lambda s: s.addr):
            extra = (f" size={s.size:X}" if s.size else "") + "".join(" " + x for x in sorted(s.flags))
            extra += f" as={s.form}" if s.form else ""
            f.write(f"{s.addr:08X} {s.name} {s.kind}{extra}\n")


def load_units(path):
    """config/units.txt: `START END NAME` per code unit, in ROM order."""
    return [line[:3] for line in _unit_lines(path) if len(line) == 3]


def load_unit_data(path):
    """config/units.txt: `START END NAME SECTION` for the strings and tables of a source file, its variables in RAM (.bss)
    and the files in data/."""
    return [line for line in _unit_lines(path) if len(line) == 4]


def _unit_lines(path):
    lines = [line.split("#")[0].split() for line in open(path)]
    return [(int(x[0], 16), int(x[1], 16), *x[2:]) for x in lines if x]


def data_label(data):
    start, _, _, section = data
    return f"{section[1:]}_{start:08X}"


def binutil(name, root=None):
    """Path of arm-none-eabi-NAME: tools/binutils (tools/setup.sh) or the one on PATH."""
    local = os.path.join(root or ROOT, "tools/binutils/bin", "arm-none-eabi-" + name)
    return local if os.path.exists(local) else "arm-none-eabi-" + name
