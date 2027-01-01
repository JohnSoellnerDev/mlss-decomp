#!/usr/bin/env python3
"""The scripts of the game as files to read and change (data/**/*.script), and back.

    python3 tools/scripts.py field data/scripts/NAME.script build/data/scripts/NAME.s

A script is a list of commands (include/script/script_commands.h has their names) with their arguments:

    gStardustFieldsScript:
        set_var $12, 1
        branch_if $12, 0, 5, gStardustFieldsScript_2

`$12` is variable 12: most arguments can be a number or a variable. A name is the address of another script or a text. In
the ROM the arguments have as many bits as the tables of the command set say (gScriptArgWidths ...), and what is left of the
last byte is skipped: where the original has something in these bits, `!` and their value follow."""
import functools
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROM_START = 0x08000000
LANGUAGES = {"field": ("FieldScriptCommand", "FIELD_CMD_"), "battle": ("BattleScriptCommand", "BATTLE_CMD_"),
             "menu": ("MenuScriptCommand", "MENU_CMD_")}
TABLES = "gScriptHasExtraArg", "gScriptArgCounts", "gScriptArgWidths", "gScriptArgSigned", "gScriptFirstArgs"
EXTRA_BITS = 13  # the number of the variable that a command with an extra argument sets
ADDRESS = 0x80   # the width of an argument that is an address


class Language:
    """A set of commands: their names and the widths of their arguments, as the game's tables have them."""

    def __init__(self, name, rom, symbols):
        self.index = list(LANGUAGES).index(name)
        enum, prefix = LANGUAGES[name]
        shared, own = command_names("ScriptCommand", "CMD_"), command_names(enum, prefix)
        self.names = shared | {number: f"{name}_{n}" if n in shared.values() else n for number, n in own.items()}
        self.numbers = {n: number for number, n in self.names.items()}
        address = {s.name: s.addr for s in symbols.values()}

        def table(name, form):
            start, = struct.unpack_from("<I", rom, address[name] - ROM_START + self.index * 4)
            return struct.unpack_from(form, rom, start - ROM_START)

        has_extra, counts, widths, signed, first = TABLES
        self.first = table(first, "<192H")
        self.count, self.has_extra = table(counts, "192B"), table(has_extra, "192B")
        self.widths, self.signed = table(widths, "1072B"), table(signed, "1072B")

    @functools.lru_cache(None)
    def arguments(self, command):
        """(width, signed) of each argument"""
        first = self.first[command]
        return [(self.widths[i], self.signed[i] == 1) for i in range(first, first + self.count[command])]


def command_names(enum, prefix):
    with open(os.path.join(ROOT, "include/script/script_commands.h")) as f:
        text = re.sub(r"/\*.*?\*/", "", f.read(), flags=re.S)
    names, number = {}, 0
    for name, value in re.findall(r"(\w+)(?:\s*=\s*(\w+))?", re.search(r"enum " + enum + r"\s*\{(.*?)\}", text, re.S)[1]):
        number = int(value, 0) if value else number
        names[number] = name.removeprefix(prefix).lower()
        number += 1
    return names


class Command:
    """One command at `start`: `arguments` has (kind, value) with the kinds number, variable and address."""
    __slots__ = ("start", "end", "number", "arguments", "unused")


def decode(language, data, start, base):
    """The command at the address start, or None if there is none. data begins at the address base."""
    pos, bits = start - base, 8

    def read(count):
        nonlocal pos, bits
        value = 0
        while count:
            part = min(count, bits)
            bits -= part
            value = value << part | data[pos] >> bits & (1 << part) - 1
            count -= part
            if not bits:
                pos, bits = pos + 1, 8
        return value

    def skip_rest():
        command.unused.append(read(bits) if bits != 8 else None)

    command = Command()
    command.start, command.number, command.arguments, command.unused = start, read(8), [], []
    if command.number not in language.names:
        return None
    widths = language.arguments(command.number)
    variables = read(len(widths))
    if language.has_extra[command.number]:
        command.arguments.append(("variable", read(EXTRA_BITS)))
    for i, (width, signed) in enumerate(widths):
        if width & ADDRESS:
            skip_rest()
            command.arguments.append(("address", int.from_bytes(data[pos:pos + 4], "little")))
            pos += 4
        else:
            value = read(width)
            if variables >> i & 1:
                command.arguments.append(("variable", value))
            else:
                command.arguments.append(("number", value - (1 << width) if signed and value >> width - 1 else value))
    skip_rest()
    command.end = pos + base
    return command


def write(language, command, name_of):
    """The line of a command; name_of(address) gives the name of an address."""
    words = [{"number": str, "variable": "${}".format, "address": name_of}[kind](value) for kind, value in command.arguments]
    unused = [u for u in command.unused if u is not None]
    return (f"\t{language.names[command.number]} {', '.join(words)}".rstrip()
            + (f" !{' '.join(map(str, unused))}" if any(unused) else ""))


def encode(language, line):
    """The assembly for the line of a command."""
    line, _, unused = line.partition("!")
    unused = [int(u) for u in unused.split()]
    name, _, words = line.strip().partition(" ")
    words = [w.strip() for w in words.split(",")] if words else []
    number = language.numbers[name]
    widths = language.arguments(number)
    extra = language.has_extra[number]
    if len(words) != len(widths) + (1 if extra else 0):
        raise ValueError(f"{len(widths)} arguments expected")
    out, bits = [str(number)], ""

    def put(value, width):
        nonlocal bits
        if not -(1 << width) <= value < 1 << width:
            raise ValueError(f"{value} has more than {width} bits")
        bits += format(value & (1 << width) - 1, f"0{width}b") if width else ""

    def fill():
        nonlocal bits
        if len(bits) % 8:
            put(unused.pop(0) if unused else 0, 8 - len(bits) % 8)
        out.extend(str(int(bits[i:i + 8], 2)) for i in range(0, len(bits), 8))
        bits = ""

    put(sum(1 << i for i, w in enumerate(words[1 if extra else 0:]) if w[0] == "$"), len(widths))
    if extra:
        put(int(words.pop(0)[1:]), EXTRA_BITS)
    lines = []
    for word, (width, _) in zip(words, widths):
        if width & ADDRESS:
            fill()
            lines += ["\t.byte " + ",".join(out)] if out else []
            lines.append(f"\t.4byte {word}")
            out = []
        else:
            put(int(word.lstrip("$"), 0), width)
    fill()
    return "\n".join(lines + (["\t.byte " + ",".join(out)] if out else [])) + "\n"


def assemble(name, section, source, out):
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    from symbols import load_symbols
    with open(os.path.join(ROOT, "baserom.gba"), "rb") as f:
        language = Language(name, f.read(), load_symbols(os.path.join(ROOT, "config/symbols.txt")))
    with open(source) as f, open(out, "w") as o:
        o.write(f"\t.section {section}\n")
        for number, line in enumerate(f, 1):
            line = line.split("#")[0].rstrip()
            try:
                if line.endswith(":"):
                    o.write(f"\t.global {line[:-1]}\n{line}\n")
                elif line:
                    o.write(encode(language, line))
            except (KeyError, ValueError) as e:
                sys.exit(f"{source}:{number}: {line.strip()}: {e}")


if __name__ == "__main__":
    assemble(*sys.argv[1:])
