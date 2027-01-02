#!/usr/bin/env python3
"""The texts of the game as files to read and change (data/**/*.txt), and back.

    python3 tools/texts.py data/text/NAME.txt build/data/text/NAME.s

A line `@NAME` starts a text, `@NAME 23 5` a message, which begins with the size of its box. A new line is a new line in
the game, {...} a control code (include/struct/text_obj.h and text_printer.h). {page} ends a page, the new line behind it
is only for reading. Hexadecimal digits in {} are bytes that are no letter of the font, {1:0A} is one of another set of the
font, {00} is the end of the first of two texts in one. A message ends with {end}.

A long file is a list of shorter ones, `include field_messages/en/stardust_fields.txt` (tools/parts.py)."""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import parts  # noqa: E402

COMMAND = 0xFF
LAST_GLYPH_SET = 5
NEW_PAGE, RETURN = 1, 0x0A
CODES = {0x03: "fast", 0x04: "choice", 0x05: "pause"}
CODES_WITH_ARGUMENT = {0x0B: "place", 0x0C: "wait", 0x0D: "mark", 0x0E: "item", 0x0F: "number", 0x10: "digits", 0x11: "key"}
# first and last code of the printer's own commands, their names, and what is added to the number
COMMANDS = [(0x20, 0x2F, "color", 0), (0x30, 0x33, "size", 0), (0x34, 0x36, "align", 0), (0x37, 0x38, "width", 0),
            (0x40, 0x4F, "font", 0), (0x50, 0x5F, "space", 0), (0x60, 0x7F, "right", 1), (0x80, 0x9F, "left", 1),
            (0xA0, 0xBF, "down", 1), (0xC0, 0xDF, "up", 1)]


def printable(byte):
    return 0x20 <= byte < 0x7F and byte not in b"{}" or byte >= 0xA1 and byte < 0xFA


def decode(data, pos, end, message):
    """The text at data[pos:] and the position after its zero byte. What is not zero up to `end` belongs to a message. Of
    other texts two can be in one (the plural and the singular of an item): the next one begins at an aligned address."""
    out = f"{data[pos]} {data[pos + 1]}\n" if message else "\n"
    pos += 2 if message else 0
    while True:
        byte = data[pos]
        pos += 1
        if byte == 0:
            if not any(data[pos:end if message else pos + (-pos & 3)]):
                return out, pos
            out += "{00}"
            continue
        if byte != COMMAND:
            glyph_set = COMMAND - byte
            if glyph_set <= LAST_GLYPH_SET:
                out += "{%d:%02X}" % (glyph_set, data[pos])
                pos += 1
            elif printable(byte) and not (byte == ord("@") and out[-1] == "\n"):
                out += chr(byte)
            else:
                out += "{%02X}" % byte
            continue
        code = data[pos]
        pos += 1
        if code == 0:
            out += "\n"
        elif code == NEW_PAGE and data[pos] == 0:
            out += "{page}\n"
            pos += 1
        elif code == RETURN:
            out += "{end}"
        elif code in CODES:
            out += "{%s}" % CODES[code]
        elif code in CODES_WITH_ARGUMENT:
            out += "{%s %d}" % (CODES_WITH_ARGUMENT[code], data[pos])
            pos += 1
        else:
            out += next(("{%s %d}" % (n, code - first + add) for first, last, n, add in COMMANDS if first <= code <= last),
                        "{FF %02X}" % code)


def encode_code(text):
    """The bytes of what stands in {}."""
    if re.fullmatch("[0-9A-F]{2}( [0-9A-F]{2})?", text):
        return bytes.fromhex(text)
    m = re.fullmatch(r"(\d):([0-9A-F]{2})", text)
    if m:
        return bytes([COMMAND - int(m[1]), int(m[2], 16)])
    name, _, number = text.partition(" ")
    for code, n in CODES.items():
        if n == name:
            return bytes([COMMAND, code])
    for code, n in CODES_WITH_ARGUMENT.items():
        if n == name:
            return bytes([COMMAND, code, int(number)])
    for first, last, n, add in COMMANDS:
        if n == name and first <= first + int(number) - add <= last:
            return bytes([COMMAND, first + int(number) - add])
    return {"page": bytes([COMMAND, NEW_PAGE, 0]), "end": bytes([COMMAND, RETURN])}[name]


def encode(text):
    """The bytes of a text without the zero byte at its end."""
    out = b""
    for part in re.findall(r"\{[^}]*\}\n?|[^{]+", text):
        code, text = re.fullmatch(r"(?:\{([^}]*)\})?((?s:.*))", part).groups()
        if code:
            out += encode_code(code)
            text = "" if code == "page" else text
        out += text.encode("latin-1").replace(b"\n", bytes([COMMAND, 0]))
    return out


def assemble(section, source, out):
    with open(out, "w") as f:
        f.write(f"\t.section {section}\n")
        for part in parts.included(source):
            f.writelines(assembly(part))
        f.write("\t.align 2, 0\n")


def assembly(source):
    """The lines for each text of a file."""
    with open(source, encoding="utf-8") as f:
        found = re.split(r"(?m)^@", f.read())
    line = 1 + found[0].count("\n")
    for text in found[1:]:
        head, _, body = text.partition("\n")
        *names, width, height = head.split() if re.search(r"\d+ \d+$", head) else (*head.split(), None, None)
        try:
            data = encode(body.removesuffix("\n"))
        except (KeyError, ValueError) as e:
            sys.exit(f"{source}:{line}: {head}: {e}")
        if width:
            data = bytes([int(width), int(height)]) + data
        yield "\t.align 2, 0\n" + "".join(f"\t.global {n}\n{n}:\n" for n in names)
        yield "\t.byte " + ",".join(map(str, data + b"\0")) + "\n"
        line += text.count("\n")


if __name__ == "__main__":
    assemble(*sys.argv[1:])
