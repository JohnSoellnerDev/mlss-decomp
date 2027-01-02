"""The types of the game's data: read from the declarations in the C++ sources with the help of the compiler, or from the
`as=` of config/symbols.txt for data that no source declares."""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import agbcc  # noqa: E402
from stabs import Stabs, Type  # noqa: E402

EXTERN = re.compile(r"(?m)^\s*extern\s[^;{}]*;")
SIZES = {"8": 1, "16": 2, "32": 4}
POINTER = Type("pointer", to=Type("void", bytes=0))
BYTE = Type("int", bytes=1, signed=False)
ADDRESS_TYPES = {"ScriptAddr"}  # numbers that are addresses


INCLUDE = re.compile(r'#include "data/(.+)/(\w+)\.inc"')  # of a table, or of what it points to (NAME_refs)


def sources_of(program):
    """The C and C++ sources of a program. The library files that several use have no tables."""
    found = (os.path.relpath(os.path.join(folder, f), ROOT) for folder, _, files in os.walk(os.path.join(ROOT, "src")) for f in files)
    folder = lambda f: f.split("/")[1] if f.startswith("src/mario_bros") else "mlss"
    return sorted(f for f in found if f.endswith((".c", ".cpp")) and folder(f) == program.name)


def included_tables(program):
    """The data that the sources define themselves: source -> names of the files they include from data/UNIT/."""
    found = {}
    for source in sources_of(program):
        with open(os.path.join(ROOT, source), encoding="utf-8") as file:
            text = file.read()
        names = [m[2] for m in INCLUDE.finditer(text)]
        wrong = [m[0] for m in INCLUDE.finditer(text) if "src/" + m[1] != os.path.splitext(source)[0]]
        if wrong:
            sys.exit(f"{source}: {wrong[0]}: a source includes its own data only")
        if names:
            found[source] = names
    return found


def declared_types(program, names):
    """name -> Type of the names that a source of the program declares as extern or defines with data from data/, and for
    each such include the words of the source in front of it: (source, name) -> set.

    The compiler only writes the types of what a file defines, so each file gets one pointer more per declaration. Only
    the C++ compiler can write them; it takes the files in C, too."""
    included, words = included_tables(program), {}
    sources = [s for s in sources_of(program) if s.endswith(".cpp") or program.name != "mlss" or s in included]
    with tempfile.TemporaryDirectory() as tmp:
        paths = {s: os.path.join(tmp, s.replace("/", "_") + ".ii") for s in sources}
        for source, files in included.items():  # data/ is not there yet
            folder = os.path.join(tmp, "include/data", os.path.splitext(source)[0][4:])
            os.makedirs(folder, exist_ok=True)
            for f in files:
                with open(os.path.join(folder, f + ".inc"), "w") as file:
                    file.write("" if f.endswith("_refs") else "0\n")

        def preprocess(source):
            r = subprocess.run(agbcc.preprocess(source, paths[source], overlay=tmp, cxx=True), cwd=ROOT, capture_output=True, text=True)
            if r.returncode:
                sys.exit(r.stderr)
            agbcc.plain_names(paths[source])
            with open(paths[source]) as f:
                text = f.read()
            tables = included.get(source, [])
            for name in tables:
                start = re.search(rf'(?m)^# 1 ".*/{name}\.inc" 1', text).start()
                words[source, name] = set(re.findall(r"[A-Za-z_]\w*", text[:start]))
            found = [w for m in EXTERN.finditer(text) for w in re.findall(r"\w+", re.sub(r"(?m)^#.*", "", m[0])) if w in names]
            return found + [name for name in tables if name in names]

        def compile_types(job):
            source, found = job
            with open(paths[source], "a") as f:
                f.write("".join(f"\n__typeof__({name}) *type_of_{name};" for name in found) + "\n")
            out = paths[source] + ".s"
            r = subprocess.run([agbcc.AGBCP, *agbcc.CXXFLAGS, "-gstabs+", paths[source], "-o", out], cwd=ROOT, capture_output=True, text=True)
            if r.returncode:
                sys.exit(f"{source}: {r.stderr}")
            with open(out) as f:
                variables = Stabs(f.read()).variables
            return {name: variables["type_of_" + name].target.to for name in found}

        with ThreadPoolExecutor(min(os.cpu_count() or 1, 8)) as pool:
            # the source that defines a table knows all of its type, others perhaps only the names of structures
            owners = {name: source for source, files in included.items() for name in files}
            seen, jobs = set(), []
            for source, found in zip(sources, pool.map(preprocess, sources)):
                new = [n for n in dict.fromkeys(found) if n not in seen and owners.get(n, source) == source]
                seen.update(new)
                if new:
                    jobs.append((source, new))
            return {name: t for types in pool.map(compile_types, jobs) for name, t in types.items()}, words


def structures_in(headers, names):
    """name -> Type of structures that headers in include/ declare."""
    with tempfile.TemporaryDirectory() as tmp:
        source, out = os.path.join(tmp, "types.cpp"), os.path.join(tmp, "types")
        with open(source, "w") as f:
            f.write("".join(f'#include "{h}"\n' for h in headers) + "".join(f"{name} *type_of_{name};\n" for name in names))
        for step in (agbcc.preprocess(source, out + ".ii", overlay=tmp, cxx=True), [agbcc.AGBCP, *agbcc.CXXFLAGS, "-gstabs+", out + ".ii", "-o", out + ".s"]):
            r = subprocess.run(step, cwd=ROOT, capture_output=True, text=True)
            if r.returncode:
                sys.exit(r.stderr)
            if "gstabs" not in " ".join(step):
                agbcc.plain_names(out + ".ii")
        with open(out + ".s") as f:
            variables = Stabs(f.read()).variables
    return {name: variables["type_of_" + name].target.to for name in names}


def parse_type(text):
    """`u16`, `ptr` or `name:type,name:type[3]`. Returns the type of one element of the table."""
    def simple(word):
        m = re.fullmatch(r"(ptr|[usx](?:8|16|32)|a(\d+))(?:\[(\d+)\])?", word)
        if not m:
            raise ValueError(f"unknown type {word}")
        if m[1] == "ptr":
            t = POINTER
        elif m[2]:
            t = Type("array", of=Type("char", bytes=1), count=int(m[2]))
        else:
            t = Type("hexadecimal" if m[1][0] == "x" else "int", bytes=SIZES[m[1][1:]], signed=m[1][0] == "s")
        return Type("array", of=t, count=int(m[3])) if m[3] else t

    if ":" not in text:
        return simple(text)
    fields, offset = [], 0
    for field in text.split(","):
        name, word = field.split(":")
        t = simple(word)
        fields.append((name, t, offset * 8, t.size * 8))
        offset += t.size
    return Type("struct", bytes=offset, fields=fields, bases=[])


class Value:
    """A number or pointer in a flat list of what a type consists of."""
    __slots__ = ("offset", "size", "kind", "name", "type")

    def __init__(self, offset, size, kind, name, type_):
        self.offset, self.size, self.kind, self.name, self.type = offset, size, kind, name, type_


def flatten(t):
    """The values of a type in the order of their offsets. Bit fields come as the bytes they are in, what has no
    name as `pad`."""
    values, bits = [], []

    def walk(t, offset, name):
        while t.kind == "same" and t.name not in ADDRESS_TYPES:
            t = t.of
        u = POINTER if t.name in ADDRESS_TYPES else t.target
        if u.kind == "array":
            for i in range(u.count):
                walk(u.of, offset + i * u.of.size * 8, f"{name}{i}" if name and not name[-1].isdigit() else f"{name}_{i}".lstrip("_"))
        elif u.kind in ("struct", "union"):
            for base, at in u.bases:
                walk(base, offset + at, name)
            for field, ft, at, size in u.fields[:1] if u.kind == "union" else u.fields:
                full = f"{name}_{field}" if name else field
                if ft.target.kind not in ("array", "struct", "union") and size < ft.size * 8:
                    bits.append((offset + at, size, full))
                else:
                    walk(ft, offset + at, full)
        else:
            values.append(Value(offset // 8, u.size, u.kind, name, u))

    walk(t, 0, "")
    taken = {i for v in values for i in range(v.offset, v.offset + v.size)}
    groups = []  # bit fields that share a byte with the one before
    for start, size, name in sorted(bits):
        if groups and (groups[-1][1] - 1) // 8 >= start // 8:
            groups[-1][1] = max(groups[-1][1], start + size)
            groups[-1][2].append(name)
        else:
            groups.append([start, start + size, [name]])
    for start, end, names in groups:
        offset, size = start // 8, (end - 1) // 8 - start // 8 + 1
        size = 4 if size > 2 else size
        if offset % size:
            size = 1
        for i in range(offset, max((end + 7) // 8, offset + size), size):
            if not taken & set(range(i, i + size)):
                label = names[0] if len(names) == 1 else (names[0].rsplit("_", 1)[0] + "_" if "_" in names[0] else "") + "bits"
                values.append(Value(i, size, "hexadecimal", label, Type("int", bytes=size, signed=False)))
                taken |= set(range(i, i + size))
    for i in range(t.size):
        if i not in taken:
            values.append(Value(i, 1, "int", "pad", BYTE))
    values.sort(key=lambda v: v.offset)
    seen = {}
    for v in values:  # the names are the parameters of a macro
        v.name = v.name or "value"
        seen[v.name] = seen.get(v.name, 0) + 1
        if seen[v.name] > 1:
            v.name = f"{v.name}_{seen[v.name]}"
    return values
