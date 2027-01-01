#!/usr/bin/env python3
"""Compile a C or C++ file with agbcc the way the original was built (cpp -> agbcc or agbcp -> as).

    tools/agbcc.py [-DNAME] -o OUT.o IN.cpp

Writes OUT.o.d (the headers) for ninja.
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from symbols import binutil  # noqa: E402
AGBCC = os.path.join(ROOT, "tools/agbcc/bin/agbcc")
AGBCP = os.path.join(ROOT, "tools/agbcc/bin/agbcp")
OLD_AGBCC = os.path.join(ROOT, "tools/agbcc/bin/old_agbcc")
CFLAGS = ["-mthumb-interwork", "-Wimplicit", "-Wparentheses", "-Werror", "-O2"]
CXXFLAGS = ["-quiet", "-mthumb-interwork", "-Wparentheses", "-Werror", "-O3", "-fno-rtti", "-fno-exceptions", "-fpermissive", "-w"]


def run(cmd, **kw):
    r = subprocess.run(cmd, **kw)
    if r.returncode != 0:
        sys.exit(r.returncode)
    return r


# Folders under src/ whose units were not built with the game's -funroll-loops: the sound driver
# and the libraries (Nintendo's AGB libraries, libgcc, newlib's libc).
LIBRARY_DIRS = ("sound", "agb", "libgcc", "libc", "mario_bros", "mario_bros_battle")


# The program that receives the battle of Mario Bros. was built without optimization.
UNOPTIMIZED_DIRS = ("mario_bros_boot",)


def game_flags(src):
    """The game's own source files were built with -funroll-loops; the sound driver and the
    libraries (units in LIBRARY_DIRS) were not."""
    parts = os.path.normpath(src).split(os.sep)
    top = parts[parts.index("src") + 1] if "src" in parts[:-1] else ""
    if top in UNOPTIMIZED_DIRS:
        return ["-O0"]
    return [] if top in LIBRARY_DIRS else ["-funroll-loops"]


def unit_flags(path):
    """Extra agbcc flags of a unit, from a first-line comment like `/* agbcc: -fno-unroll-loops */`
    (for original source files that were compiled with other options). `--old` compiles the unit
    with old_agbcc and only -O2, the way the SDK's libgcc was built."""
    with open(path) as f:
        m = re.match(r"/\* agbcc: ([-\w ]+) \*/", f.readline())
    return m.group(1).split() if m else []


def preprocess(src, out, *options, overlay=None, cxx=None):
    """cpp for IN.c or IN.cpp, or for either as C++ (cxx). The headers in overlay/include, if given, hide those of the project."""
    include = [d + "/include" for d in ([overlay] if overlay else []) + ["."]]
    lang = ["-x", "c++", "-std=gnu++98", "-D__cplusplus=1"] if cxx or src.endswith(".cpp") else ["-std=gnu89"]
    return ["cpp", *lang, "-nostdinc", "-undef", *[x for d in include for x in ("-I", d)],
            "-I", "tools/agbcc/include", *[x for d in include for x in ("-iquote", d)], "-iquote", ".",
            *options, src, "-o", out]


def compiler(src):
    """The compiler with its options. C++ is what the game itself was written in."""
    flags = unit_flags(os.path.join(ROOT, src))
    if "--old" in flags:
        # library sources the SDK's libgcc was built from: old_agbcc, plain -O2 (no interworking)
        return [OLD_AGBCC, "-O2", *[f for f in flags if f != "--old"]]
    if src.endswith(".cpp"):
        return [AGBCP, *CXXFLAGS, *game_flags(src), *flags]
    return [AGBCC, *CFLAGS, *game_flags(src), *flags]


TOP_LEVEL = re.compile(r'"(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'|^\s*#.*|[{};]', re.M)
FUNCTION = re.compile(r"[^=(:]*\b\w+\s*\(")


def plain_names(path):
    """The functions of the game keep the names of config/symbols.txt: outside of classes, all of a C++ file has
    C linkage. (The real names, which would say the types of the parameters, are not known.)"""
    with open(path) as f:
        text = f.read()
    out, start, depth, body, plain = [], 0, 0, False, False
    for m in TOP_LEVEL.finditer(text):
        c = m.group()
        if c == "{":
            if depth == 0:
                body = text[start:m.start()].rstrip().endswith((")", "const"))  # of a function
            depth += 1
            continue
        if c == "}":
            depth -= 1
        if depth or c not in ";}" or (c == "}" and not body):
            continue
        # the end of a declaration
        piece, start, body = text[start:m.end()], m.end(), False
        code = re.sub(r"(?m)^\s*#.*", "", piece)
        c_name = "{" not in code or FUNCTION.match(code) is not None
        c_name = c_name and "operator" not in code
        if c_name != plain:
            out.append(('extern "C" {' if c_name else "}") + ("\n" if piece.startswith("#") else ""))
            plain = c_name
        out.append(piece)
    with open(path, "w") as f:
        f.write("".join(out) + ("}" if plain else "") + text[start:])


def assembly(src, base, *options, overlay=None, flags_of=None):
    """src -> base.agb.s, with the compiler options of the file flags_of if given. Returns None, or the messages
    if it does not compile."""
    i = base + (".ii" if src.endswith(".cpp") else ".i")
    r = subprocess.run(preprocess(src, i, *options, overlay=overlay), cwd=ROOT, capture_output=True, text=True)
    if r.returncode == 0:
        if src.endswith(".cpp"):
            plain_names(os.path.join(ROOT, i))
        r = subprocess.run([*compiler(flags_of or src), i, "-o", base + ".agb.s"], cwd=ROOT, capture_output=True, text=True)
    return r.stderr or "the compiler stopped" if r.returncode else None


def main():
    args = sys.argv[1:]
    out = args[args.index("-o") + 1]
    defines = [a for a in args if a.startswith("-D")]
    src = [a for i, a in enumerate(args) if a != "-o" and a not in defines and (i == 0 or args[i - 1] != "-o")][0]
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    base = out[:-2]
    messages = assembly(src, base, *defines, "-MMD", "-MF", base + ".cpp.d", "-MT", out)
    if messages:
        sys.exit(messages)
    with open(os.path.join(ROOT, base + ".agb.s"), "r+") as f:  # the gaps between the pieces are zeros
        text = f.read()
        once = sorted(set(re.findall(r"^\t\.section (\.gnu\.linkonce\.t\..*)", text, re.M)))
        text += "".join(f"\t.section {x}\n\t.align 2, 0\n" for x in once) + "\t.text\n\t.align 2, 0\n"
        # agbcc aligns a function before it goes back to .text; that would leave a gap in the data in front of it
        text = re.sub(r"^\t\.align\t2, 0\n\.text\n", ".text\n", text, flags=re.M)
        # The assembler works out a call of a static function by itself. objdiff compares the names of what is called, so
        # the object file has all functions as global ones (config/symbols.txt has every name once).
        text = re.sub(r"^\t\.type\t +(\w+),function\n", r"\t.globl\t\1\n\g<0>", text, flags=re.M)
        f.seek(0)
        f.truncate()
        f.write(text)
    run([binutil("as"), "-mcpu=arm7tdmi", "-I", ".", "--MD", base + ".as.d", "-o", out, base + ".agb.s"],
        cwd=ROOT)
    deps = set()
    for d in (base + ".cpp.d", base + ".as.d"):
        text = open(os.path.join(ROOT, d)).read().replace("\\\n", " ")
        deps.update(text.split(":", 1)[1].split())
        os.remove(os.path.join(ROOT, d))
    with open(os.path.join(ROOT, out + ".d"), "w") as f:
        f.write(out + ": " + " ".join(sorted(x for x in deps if not x.endswith(".agb.s"))) + "\n")


if __name__ == "__main__":
    main()
