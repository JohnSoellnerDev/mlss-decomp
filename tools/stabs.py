"""The types of variables as the compiler lays them out, read from its debug output (-gstabs+)."""
import re


class Type:
    """kind: int (size, signed), char, enum (names), pointer (to), function, array (of, count), struct and union
    (fields: name, type, bit offset, bit size), void."""

    def __init__(self, kind=None, **values):
        self.kind, self.name = kind, None
        self.__dict__.update(values)

    @property
    def target(self):
        """The type behind the typedefs."""
        t = self
        while t.kind == "same":
            t = t.of
        return t

    @property
    def size(self):
        t = self.target
        return {"array": lambda: t.of.size * t.count, "pointer": lambda: 4, "enum": lambda: 4}.get(t.kind, lambda: t.bytes)()


class Stabs:
    def __init__(self, assembly):
        self.types, self.variables, self.tags = {}, {}, {}
        text = ""
        for line in re.findall(r'^\s*\.stabs "((?:[^"\\]|\\.)*)"', assembly, re.M):
            text += line.replace('\\"', '"').removesuffix("\\\\")
            if line.endswith("\\\\"):
                continue
            self.text, self.pos, text = text, 0, ""
            self.entry()

    def entry(self):
        m = re.match(r"((?:[^:]|::)*):([A-Za-z]*)(?=[\d(])", self.text)
        if not m:
            return
        self.pos = m.end()
        t = self.type()
        if m[2] in ("G", "S", "V"):
            self.variables[m[1]] = t
        elif m[2] in ("t", "T", "Tt"):
            t.name = t.name or m[1]
            self.tags[m[1]] = t

    # a small parser for the type descriptions: NUMBER or NUMBER=DESCRIPTION
    def peek(self):
        return self.text[self.pos]

    def take(self, pattern):
        m = re.compile(pattern).match(self.text, self.pos)
        if not m:
            raise ValueError(f"{pattern} expected: {self.text[self.pos:self.pos + 60]}")
        self.pos = m.end()
        return m[0]

    def number(self):
        return int(self.take(r"-?\d+"))

    def type(self):
        number = self.take(r"\(\d+,\d+\)|\d+")
        t = self.types.setdefault(number, Type())
        if self.pos < len(self.text) and self.peek() == "=":
            self.pos += 1
            described = self.description()
            if getattr(described, "of", None) is t:  # how it writes void
                described = Type("void", bytes=0)
            name = t.name
            t.__dict__.update(described.__dict__)
            t.name = name or described.name
        return t

    def description(self):
        c = self.peek()
        if c.isdigit() or c == "(":
            return Type("same", of=self.type())
        self.pos += 1
        if c in "*&":
            return Type("pointer", to=self.type())
        if c == "f":
            return Type("function", result=self.type())
        if c in "kB":
            return self.description()
        if c == "@":  # bool, with its size in bits
            self.take(r"s8;-16;")
            return Type("int", bytes=1, signed=False)
        if c == "r":
            self.type()
            self.take(";")
            low = self.take(r"-?\d+")
            self.take(";")
            high = self.take(r"-?\d+")
            self.take(";")
            return self.integer(low, high)
        if c == "a":
            self.take("r")
            self.type()
            self.take(";")
            low = self.number()
            self.take(";")
            high = self.number()
            self.take(";")
            return Type("array", count=high - low + 1, of=self.type())
        if c == "e":
            names = {}
            while self.peek() != ";":
                name = self.take(r"[^:]+")
                self.take(":")
                names[self.number()] = name
                self.take(",")
            self.take(";")
            return Type("enum", names=names, bytes=4)
        if c == "x":
            kind = self.take("[sue]")
            name = self.take(r"(?:[^:]|::)*")
            self.take(":")
            return Type("forward", tag=name, bytes=0)
        if c in "su":
            return self.structure("struct" if c == "s" else "union")
        if c == "#":
            return self.method()
        raise ValueError(f"unknown type {c}: {self.text[self.pos - 1:self.pos + 60]}")

    @staticmethod
    def integer(low, high):
        """Of a range type: the bounds tell the size; 64-bit ones are written in octal."""
        sizes = {("0", "255"): (1, False), ("-128", "127"): (1, True), ("0", "127"): (1, True), ("0", "65535"): (2, False),
                 ("-32768", "32767"): (2, True), ("0", "4294967295"): (4, False), ("-2147483648", "2147483647"): (4, True),
                 ("0", "-1"): (4, False), ("0", "037777777777"): (4, False), ("0000000000000", "0037777777777"): (4, False),
                 ("0020000000000", "0017777777777"): (4, True)}
        if (low, high) in sizes:
            size, signed = sizes[low, high]
        elif int(high) == 0 and int(low) > 0:
            return Type("float", bytes=int(low))
        else:
            size, signed = 8, low.startswith("01")
        return Type("int", bytes=size, signed=signed)

    def method(self):
        if self.peek() == "#":
            self.pos += 1
            t = self.type()
            self.take(";")
            return Type("function", result=t)
        self.type()
        self.take(",")
        self.type()
        while self.peek() == ",":
            self.pos += 1
            self.type()
        self.take(";")
        return Type("function", result=None)

    def structure(self, kind):
        size, fields, bases = self.number(), [], []
        if self.pos < len(self.text) and self.peek() == "!":
            self.pos += 1
            count = self.number()
            self.take(",")
            for _ in range(count):
                self.take(r"[01][0-2]")
                offset = self.number()
                self.take(",")
                bases.append((self.type(), offset))
                self.take(";")
        while self.peek() != ";":
            name = self.take(r"[^:;]*")
            if self.text.startswith("::", self.pos):  # methods
                self.pos += 2
                while self.peek() != ";":
                    self.type()
                    self.take(r":[^;]*;[0-2][A-D][.*?]")
                    if self.text[self.pos - 1] == "*":
                        self.number()
                        self.take(";")
                        self.type()
                        self.take(";")
                self.take(";")
                continue
            self.take(":")
            if self.peek() == "/":
                self.pos += 2
            t = self.type()
            if name.startswith((".vf", ".vb")):  # the pointer to the virtual functions or to a virtual base
                self.take(",")
                fields.append((name, t, self.number(), 32))
                self.take(";")
                continue
            if self.peek() == ":":  # a static member
                self.take(r":[^;]*;")
                continue
            self.take(",")
            offset = self.number()
            self.take(",")
            bits = self.number()
            self.take(";")
            fields.append((name, t, offset, bits))
        self.take(";")
        if self.pos < len(self.text) and self.peek() == "~":
            self.take(r"~%")
            self.type()
            self.take(";")
        return Type(kind, bytes=size, fields=fields, bases=bases)
