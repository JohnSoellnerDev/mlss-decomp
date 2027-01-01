"""Data as C++: the initializers of tables that a source defines itself, for the extractor (tools/extract.py)."""

import itertools

WIDTH = 118
INT_NAMES = {(1, False): "u8", (1, True): "s8", (2, False): "u16", (2, True): "s16", (4, False): "u32", (4, True): "s32",
             (8, False): "u64", (8, True): "s64"}
C_NAMES = {"int", "short int", "long int", "unsigned char", "signed char", "unsigned int", "short unsigned int", "long unsigned int",
           "long long int", "long long unsigned int"}


def type_text(t, inner="", tags=False):
    """A type as C++ writes it, around `inner`: `u8 *name[3]`. tags: as C does, `struct Actor *name[3]`."""
    u = t
    while u.kind == "same" and not u.name:
        u = u.of
    kind = "int" if u.kind == "hexadecimal" else u.kind
    name = (u.name if kind != "int" or u.name not in C_NAMES else None) or {"void": "void", "char": "char", "forward": getattr(u, "tag", None),
                      "int": INT_NAMES.get((getattr(u, "bytes", 0), getattr(u, "signed", False)))}.get(kind)
    if name:
        tag = f"{u.kind} " if tags and u.kind in ("struct", "union", "enum") else "struct " if tags and kind == "forward" else ""
        return f"{tag}{name} {inner}".rstrip()
    if u.kind == "pointer":
        behind = u.to
        while behind.kind == "same" and not behind.name:
            behind = behind.of
        pointer = f"*{inner}"
        return type_text(u.to, f"({pointer})" if behind.kind in ("array", "function") and not behind.name else pointer, tags)
    if u.kind == "array":
        return type_text(u.of, f"{inner}[{u.count}]", tags)
    if u.kind == "function":
        return type_text(u.result, f"{inner}()", tags)
    raise ValueError(f"a type without a name: {u.kind}")


class Initializer:
    """Writes what lies at an address as the initializer of a type. address_of(value, type) gives the text of a pointer."""

    def __init__(self, data, address_of):
        self.data, self.number, self.address_of = data, int.from_bytes(data, "little"), address_of

    def bits(self, offset, size, signed=False):
        n = self.number >> offset & (1 << size) - 1
        return n - (1 << size) if signed and n >> size - 1 else n

    def value(self, t, offset, size=None):
        """A tree of the texts of the values: a text, or a list of trees. offset and size are bits."""
        if t.name == "ScriptAddr":
            return self.address_of(self.bits(offset, 32), t)
        u = t.target
        size = size or u.size * 8
        if u.kind == "array":
            part = self.data[offset // 8:(offset + size) // 8]
            if u.of.size == 1 and len(part) > 3 and is_text(part):
                return '"%s"' % escape(part.rstrip(b"\0"))
            return [self.value(u.of, offset + i * u.of.size * 8) for i in range(u.count)]
        if u.kind in ("struct", "union"):
            return self.structure(u, offset)
        if u.kind == "pointer":
            return self.address_of(self.bits(offset, 32), t)
        n = self.bits(offset, size, u.kind == "char" or u.kind == "int" and u.signed)
        if u.kind == "enum":
            return u.names.get(n) or f"({u.name}){n}"
        return str(n) if n < 1 << 31 else f"0x{n:X}"  # C warns of a decimal number that is no int

    def structure(self, u, offset):
        if u.bases:
            raise ValueError(f"{u.name} has a base class: C++ cannot initialize it with a list")
        fields = [f for f in u.fields if f[0]]
        fields = fields[:1] if u.kind == "union" else fields
        covered, out = 0, []
        for _, t, at, size in fields:
            out.append(self.value(t, offset + at, size))
            covered |= (1 << size) - 1 << at
        rest = self.bits(offset, u.size * 8) & ~covered
        if rest:
            raise ValueError(f"{u.name}: what has no name is not zero")
        return out

    def rows(self, t, count=None):
        """The lines of an initializer without its braces: that of an array with count entries, or of one value."""
        entries = [self.value(t, i * t.size * 8) for i in range(count or 1)]
        u = t.target
        while u.kind == "array":
            u = u.of.target
        names = ", ".join(f[0] for f in u.fields if f[0]) if u.kind == "struct" else ""
        if count is None and isinstance(entries[0], list):
            entries = entries[0]
        if any(isinstance(e, list) for e in entries):
            return [f"    /* {names} */\n"] * bool(names) + [line for e in entries for line in layout(e, "    ")]
        return fill(entries, "    ")


def is_text(data):
    text = data.rstrip(b"\0")
    return len(text) > 2 and len(text) < len(data) and all(0x20 <= c < 0x7F for c in text)


def escape(data):
    return "".join(chr(c) if 0x20 <= c < 0x7F and c not in b'"\\' else f"\\{c:03o}" for c in data)


def one_line(tree):
    return tree if isinstance(tree, str) else "{ " + ", ".join(map(one_line, tree)) + " }"


def layout(tree, indent):
    """The lines of a value: one line if it fits, otherwise one per part."""
    line = one_line(tree) + ","
    if isinstance(tree, str) or len(indent) + len(line) <= WIDTH:
        return [indent + line + "\n"]
    inside = indent + "    "
    lines = []
    for is_list, parts in itertools.groupby(tree, lambda part: isinstance(part, list)):
        lines += [x for part in parts for x in layout(part, inside)] if is_list else fill(list(parts), inside)
    return [indent + "{\n", *lines, indent + "},\n"]


def fill(values, indent):
    """Lines of values, as many as fit but in round numbers if they are all short."""
    longest = max(map(len, values), default=0)
    per_line = next((n for n in (16, 8, 4, 2) if n * (longest + 2) + len(indent) <= WIDTH), 1)
    return [indent + ", ".join(values[i:i + per_line]) + ",\n" for i in range(0, len(values), per_line)]
