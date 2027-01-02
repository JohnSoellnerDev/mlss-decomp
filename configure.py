#!/usr/bin/env python3
"""Generate build.ninja, the linker scripts and objdiff.json from config/.

    python3 configure.py && ninja            # mlss.gba, checked against config/rom.sha1
    ninja report                             # build/report.json (progress)

Layout of the ROM (config/units.txt): the code of the units in ROM order, then their strings and tables in ROM order.
A unit is built from src/UNIT.cpp, src/UNIT.c or src/UNIT.s, and includes the rows of its tables from data/UNIT/. Data that
belongs to no source is a unit of its own, data/UNIT. data/ is not in the repository: tools/extract.py writes it from
baserom.gba whenever config/, a structure or the list of the tables in the sources changed.
Mario Bros. (config/mario_bros/) is a program of its own with other variables at the same RAM addresses: it is
linked first (build/mario_bros.bin) and lies in the ROM of the game like a piece of data. In the same way the two programs
for consoles without a cartridge lie in Mario Bros. (config/mario_bros_boot/, config/mario_bros_battle/); they run in RAM.
The battle is built from the sources of Mario Bros., with BATTLE_PROGRAM defined: src/mario_bros_battle/ only has the files
that are different.

asm/ is not in the repository: it is disassembled from baserom.gba here whenever
config/symbols.txt, config/units.txt or tools/disasm.py changed (tools/unitbuild.py).

Objects per code unit:
  build/expected/UNIT.o  all functions from asm/UNIT/ (the target objdiff compares against)
  build/src/UNIT.o       src/UNIT.cpp, src/UNIT.c or src/UNIT.s (objdiff's base)
  build/assets/NAME      the sounds, pictures, colors and sprites of data/ as they are in the ROM; data/UNIT.s includes them
  build/packed/FILE.lz   src/FILE.s of PACKED_CODE, assembled and packed; the unit that unpacks it includes it
A unit from src/UNIT.s (code that was hand-written assembly in the original) is objdiff's target
as well: the source is the original form, and the ROM check proves its bytes.
"""
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from constants import SOURCES as CONSTANT_SOURCES  # noqa: E402
from symbols import binutil, load_programs  # noqa: E402
from unitbuild import ASM_INPUTS, DATA_INPUTS, assets, expected_source, generate_asm, generate_data, data_tool, text_parts, unit_source  # noqa: E402

# Code that lies packed inside a unit and runs in IWRAM: src/FILE.s, and the unit that includes build/packed/FILE.lz
PACKED_CODE = {"sound/mixer_iwram": "sound/mixer"}
CATEGORIES = [("game", "Game"), ("sound", "Sound engine"), ("lib", "Library"), ("mario_bros", "Mario Bros.")]
FOLDER_CATEGORIES = {"sound": "sound", "agb": "lib", "libgcc": "lib", "libc": "lib", "mario_bros": "mario_bros", "mario_bros_boot": "mario_bros",
                     "mario_bros_battle": "mario_bros"}


def category(unit):
    return FOLDER_CATEGORIES.get(unit.split("/")[0], "game")


def once_section(s):
    """The section of a symbol that is linked once, else None."""
    if s.name.startswith("_vt."):
        return ".gnu.linkonce.d." + s.name
    return ".gnu.linkonce.t." + s.name if "inline" in s.flags else None


def segments(program, programs):
    """The pieces of a program in ROM order: (kind, start, end, name) with the kinds code (a unit), once (what the
    compiler writes into every object that needs it and the linker keeps one of: the table of a class's virtual
    functions, a method defined in its class), unitdata (data from a unit's source: UNIT.o(SECTION)), program (another
    program, already linked) and data."""
    parts = [(start, end, "code", name) for start, end, name in program.units]
    parts += [(start, end, "unitdata", f"{name}.o({section})") for start, end, name, section in program.unit_data]
    order = sorted(program.syms)
    parts += [(a, a + s.size if s.size else order[order.index(a) + 1], "once", s.name) for a, s in program.syms.items() if once_section(s)]
    parts += [(*(program.base + place for place in p.rom_range()), "program", p.name) for p in program.parts(programs)]
    segs, pos = [], program.start
    for start, end, kind, name in sorted(parts) + [(program.end, program.end, None, None)]:
        if start < pos:
            sys.exit(f"config: {name} overlaps the piece before it")
        if start > pos:
            segs.append(("data", pos, start, f"data_{pos:08X}"))
        if kind:
            segs.append((kind, start, end, name))
        pos = end
    return segs


def main():
    programs = load_programs()
    units = [u for p in programs for u in p.units if p.owns(u[2])]
    os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
    with ThreadPoolExecutor() as pool:
        for job in [pool.submit(generate_asm), pool.submit(generate_data)]:
            job.result()

    gen = lambda *p: os.path.join(ROOT, "build", *p)
    write_if_changed = _write_if_changed

    # expected objects: the original assembly of each function
    for p in programs:
        for unit in p.units:
            if p.owns(unit[2]):
                write_if_changed(gen("expected", unit[2] + ".s"), expected_source(p, unit[2]))
        for name in p.data_units:
            write_if_changed(gen("expected", name + ".s"), expected_source(p, name))

    # linker script: the segments one after the other. In our build every symbol comes from an object and its variables are
    # laid out like in any program, unit after unit; the original assembly gets the addresses of data and variables
    # from config/symbols.txt.
    def link_script(program, objs, build):
        out = ["OUTPUT_ARCH(arm)", "SECTIONS", "{", f"\t. = 0x{program.start:08X};", "\t.rom :", "\t{"]
        for o in objs:
            if o.startswith(".gnu.linkonce."):  # from whichever unit has it
                out.append(f"\t\t*({o})")
                continue
            if o.endswith((")", ";")):
                out.append(f"\t\t{o}")
                continue
            unit = o.split("/", 2)[2][:-2]  # build/{src,expected,data}/UNIT.o
            own = {d[3] for d in program.data_of(unit)}
            out.append(f"\t\t{o}(" + " ".join(s for s in (".text", ".text.*", ".rodata", ".rodata.*", ".data") if s not in own) + ")")
        out.append("\t}")
        for a, s in sorted(program.syms.items()):  # check_unit.py links one unit of ours with the expected ones
            if once_section(s) and once_section(s) not in objs:
                out.append(f"\t.{s.name} 0x{a:08X} (NOLOAD) : {{ *({once_section(s)}) }}")
        in_bss = lambda a: any(start <= a < end for start, end, _, _ in program.unit_ram)
        own_ram = build == "src"
        if own_ram and program.unit_ram:
            out += [f"\t.bss 0x{program.unit_ram[0][0]:08X} (NOLOAD) :", "\t{"]
            out += [f"\t\tbuild/src/{unit}.o({section})" for _, _, unit, section in program.unit_ram]
            out += ["\t\t*(.bss)", f"\t\tINCLUDE build/{program.name}_common.ld", "\t\t. = ALIGN(4);", "\t\tend = .;", "\t}"]
        else:  # for check_unit.py, which puts one unit of ours in here
            out += [f"\t{section.lower()}.{unit.replace('/', '_')} 0x{start:08X} (NOLOAD) : {{ build/{build}/{unit}.o({section}) }}"
                    for start, _, unit, section in program.unit_ram]
        out += ["\t/DISCARD/ : { *(.comment) *(.note.*) }", "}", ""]
        in_data_file = lambda a: any(start <= a < end and name.startswith("data/") for start, end, name, _ in program.unit_data)
        in_code = lambda a: any(start <= a < end for start, end, _ in program.units)
        for a, s in sorted(program.syms.items()):
            if s.is_func and (in_code(a) or s.kind == "thumb"):
                continue
            if own_ram and (s.kind == "ram" or s.kind == "data" and in_data_file(a)):
                continue
            value = a | 1 if s.kind == "thumb" else a
            common = s.kind == "ram" and program.unit_ram and not in_bss(a)  # or the linker places it
            out.append(f"{s.name} = 0x{value:08X};" if common else f"PROVIDE({s.name} = 0x{value:08X});")
        if not own_ram and program.data_units:
            out.append(f"INCLUDE data/{program.name}.ld")
        for a, s in sorted(program.syms.items()):
            for name in s.names("dup") + s.names("end"):
                out.append(f"PROVIDE({name} = 0x{(a | 1 if s.kind == 'thumb' else a):08X});")
        return "\n".join(out) + "\n"

    # data: bytes from baserom.gba, or a program linked before
    segs = {p.name: segments(p, programs) for p in programs}
    with open(os.path.join(ROOT, "baserom.gba"), "rb") as f:
        rom = f.read()
    objects = {}  # (program, "src" or "expected") -> its objects in ROM order
    for p in programs:
        for kind, start, end, name in segs[p.name]:
            section = kind == "once" and once_section(p.syms[start])
            if kind == "once":
                name = f"once_{start:08X}"
            if kind in ("data", "once"):
                write_if_changed(gen("data", name + ".s"),
                                 f'\t.section .rodata\n\t.incbin "baserom.gba", 0x{start - p.base:X}, 0x{end - start:X}\n')
            for build in ("src", "expected"):
                if kind == "program":
                    label = f"\t.global {p.syms[start].name}\n{p.syms[start].name}:\n" if start in p.syms else ""
                    write_if_changed(gen("data", f"{name}_{build}.s"), f'\t.section .rodata\n{label}\t.incbin "build/{name}_{build}.bin"\n')
                obj = {"data": f"build/data/{name}.o", "once": f"build/data/{name}.o" if build == "expected" else section,
                       "program": f"build/data/{name}_{build}.o",
                       "code": f"build/{build}/{name}.o", "unitdata": f"build/{build}/{name}"}[kind]
                if build == "src" and kind == "data" and not any(rom[start - p.base:end - p.base]):
                    if end - start < 4:  # the next piece is aligned
                        continue
                    obj = ". = ALIGN(32);" if end - start < 32 and end % 32 == 0 else f". = 0x{end - p.start:X};"
                if build == "src" and kind == "unitdata" and start % 4 == 0 and start > p.start:
                    objects[p.name, build].append(". = ALIGN(4);")
                objects.setdefault((p.name, build), []).append(obj)
        # Thumb functions that no unit has yet: the linker has to know that they are Thumb code
        outside = [s for a, s in sorted(p.syms.items())
                   if s.kind == "thumb" and not any(start <= a < end for start, end, _ in p.units)]
        if outside:  # weak: a method defined in its class also has a copy in our objects
            write_if_changed(gen("data", f"{p.name}_functions.s"), "".join(
                f"\t.weak {s.name}\n\t.type {s.name}, %function\n\t.thumb_set {s.name}, 0x{s.addr | 1:08X}\n" for s in outside))
            for build in ("src", "expected"):
                objects[p.name, build].append(f"build/data/{p.name}_functions.o")
        write_if_changed(gen(f"{p.name}_src.ld"), link_script(p, objects[p.name, "src"], "src"))
        write_if_changed(gen(f"{p.name}_expected.ld"), link_script(p, objects[p.name, "expected"], "expected"))

    # ninja
    n = []
    n += ["# generated by configure.py", "ninja_required_version = 1.10", "",
          f"AS = {tool('as')}", f"LD = {tool('ld')}", f"OBJCOPY = {tool('objcopy')}",
          "PYTHON = python3", "",
          "rule configure", "  command = $PYTHON configure.py", "  generator = 1",
          "  description = configure", "",
          "rule as", "  command = $AS -mcpu=arm7tdmi -I . $define --MD $out.d -o $out $in",
          "  depfile = $out.d", "  deps = gcc", "  description = as $in", "",
          "rule pack", "  command = $AS -mcpu=arm7tdmi -I . -o $out.o $in && $OBJCOPY -O binary $out.o $out.bin && "
          "$PYTHON tools/lz77.py $out.bin $out",
          "  description = pack $in", "",
          "rule texts", "  command = $PYTHON tools/texts.py $section $in $out", "  description = texts $in", "",
          "rule scripts", "  command = $PYTHON tools/scripts.py $language $section $in $out", "  description = scripts $in", "",
          "rule asset", "  command = $PYTHON $tool encode $in $out", "  description = $tool $in", "",
          "rule cc", "  command = $PYTHON tools/agbcc.py $define -o $out $in",
          "  depfile = $out.d", "  deps = gcc", "  description = cc $in", "",
          "rule link", "  command = $LD --no-check-sections -T $script -Map $map -o $out", "  description = link $out", "",
          "rule commons", "  command = $PYTHON tools/commons.py -o $out $symbols $in", "  description = variables of $out", "",
          "rule objcopy", "  command = $OBJCOPY -O binary $in $out", "  description = objcopy $out", "",
          "rule check", "  command = $PYTHON tools/check_rom.py $in && touch $out",
          "  description = check $in", "",
          "rule report", "  command = tools/objdiff-cli report generate -o $out",
          "  description = objdiff report", ""]
    units_of = lambda p: [u[2] for u in p.units if p.owns(u[2])] + p.data_units
    asset_files = {source: found for p in programs for name in units_of(p) for source in [unit_source(name, p)] if (found := assets(source))}
    lists = {source: found for p in programs for name in units_of(p) for source in [unit_source(name, p)] if (found := text_parts(source))}
    config_files = sorted({*ASM_INPUTS, *DATA_INPUTS, *asset_files, *lists} | {"configure.py", "tools/unitbuild.py"})
    src_dirs = sorted({os.path.dirname(os.path.join("src", u[2])) for u in units})
    n += [f"build build.ninja: configure | {' '.join(config_files)} " + " ".join(d for d in src_dirs if os.path.isdir(os.path.join(ROOT, d))), ""]

    packed = {}  # unit -> the packed files it includes
    for file, unit in PACKED_CODE.items():
        n.append(f"build build/packed/{file}.lz: pack src/{file}.s | tools/lz77.py")
        packed.setdefault(unit, []).append(f"build/packed/{file}.lz")
    made = {}  # (source, tool) -> what is made from it: two files of a sprite
    for file, source, asset_tool in [a for found in asset_files.values() for a in found]:
        made.setdefault((source, os.path.relpath(asset_tool.__file__, ROOT)), []).append(file)
    packers = ["tools/pack.py", "tools/lz77.py"]
    asset_inputs = {"tools/gfx.py": packers, "tools/palettes.py": packers, "tools/pack.py": packers[1:]}
    for (source, asset_tool), files in made.items():
        n += [f"build {' '.join(files)}: asset {source} | {' '.join([asset_tool, *asset_inputs.get(asset_tool, [])])}", f"  tool = {asset_tool}"]
    tool_inputs = {"texts": ["tools/texts.py", "tools/parts.py"],
                   "scripts": ["tools/scripts.py", "tools/parts.py", "tools/constants.py", *CONSTANT_SOURCES]}
    section_of = {d[2]: d[3] for p in programs for d in p.unit_data}
    for p, name in [(p, name) for p in programs for name in units_of(p)]:
        n.append(f"build build/expected/{name}.o: as build/expected/{name}.s")
        src = unit_source(name, p)
        tool_for = data_tool(src)
        if tool_for:
            n.append(f"build build/src/{name}.s: {tool_for} {src} | {' '.join([*lists.get(src, []), *tool_inputs[tool_for]])}")
            n.append(f"  section = {section_of[name]}")
            n += [f"  language = {src.split('.')[1]}"] if tool_for == "scripts" else []
            src = f"build/src/{name}.s"
        included = packed.get(name, []) + [file for file, _, _ in asset_files.get(src, [])]
        n.append(f"build build/src/{name}.o: {'as' if src.endswith('.s') else 'cc'} {src}"
                 + (f" | {' '.join(included)}" if included else ""))
        if p.define and not name.startswith("data/"):
            n.append(f"  define = {f'--defsym {p.define}=1' if src.endswith('.s') else f'-D{p.define}'}")
    for p in programs:
        if f"build/data/{p.name}_functions.o" in objects[p.name, "src"]:
            n.append(f"build build/data/{p.name}_functions.o: as build/data/{p.name}_functions.s")
        for kind, start, end, name in segs[p.name]:
            if kind == "once":
                name = f"once_{start:08X}"
            if kind in ("data", "once"):
                n.append(f"build build/data/{name}.o: as build/data/{name}.s | baserom.gba")
            for build in ("src", "expected"):
                if kind == "program":
                    n.append(f"build build/data/{name}_{build}.o: as build/data/{name}_{build}.s | build/{name}_{build}.bin")
        for build, elf in (("src", f"build/{p.name}.elf"), ("expected", f"build/{p.name}_expected.elf")):
            script = f"build/{p.name}_{build}.ld"
            objs = [o for o in objects[p.name, build] if o.endswith(".o")]
            objs += [f"build/{build}/{name}.o" for name in p.data_units]
            common = ""
            if build == "src":
                common = f"build/{p.name}_common.ld"
                symbols = os.path.relpath(p.symbols_path, ROOT)
                n += [f"build {common}: commons {' '.join(o for o in objs if o.startswith('build/src/'))} | {symbols} tools/commons.py",
                      f"  symbols = {symbols}"]
            n += [f"build {elf}: link {' '.join(objs)} | {script} {common}", f"  script = {script}", f"  map = {elf[:-4]}.map"]
            if p.name != "mlss":
                n.append(f"build build/{p.name}_{build}.bin: objcopy {elf}")
    unit_objs = [f"build/{build}/{u[2]}.o" for build in ("expected", "src") for u in units]
    n += ["", "build mlss.gba: objcopy build/mlss.elf",
          "build build/mlss.ok: check mlss.gba",
          "build build/expected.gba: objcopy build/mlss_expected.elf",
          "build build/expected.ok: check build/expected.gba",
          "build build/report.json: report | objdiff.json " + " ".join(unit_objs),
          "build rom: phony build/mlss.ok",
          "build expected: phony build/expected.ok",
          "build report: phony build/report.json",
          "build objects: phony " + " ".join(unit_objs),
          "default rom", ""]
    with open(os.path.join(ROOT, "build.ninja"), "w") as f:  # always: ninja checks its mtime
        f.write("\n".join(n))

    # objdiff
    cfg = {
        "$schema": "https://raw.githubusercontent.com/encounter/objdiff/main/config.schema.json",
        "custom_make": "ninja",
        "custom_args": [],
        "build_target": False,
        "build_base": True,
        "watch_patterns": ["*.cpp", "*.c", "*.h", "*.s", "*.inc"],
        "units": [],
        "progress_categories": [{"id": i, "name": t} for i, t in CATEGORIES],
    }
    for p, name in [(p, u[2]) for p in programs for u in p.units if p.owns(u[2])]:
        src = unit_source(name, p)
        base = f"build/src/{name}.o"
        cfg["units"].append({
            "name": name,
            "target_path": base if src.endswith(".s") else f"build/expected/{name}.o",
            "base_path": base,
            "metadata": {"progress_categories": [category(name)], "auto_generated": False,
                         "source_path": src, "complete": True},
        })
    write_if_changed(os.path.join(ROOT, "objdiff.json"), json.dumps(cfg, indent=2) + "\n")


def tool(name):
    """arm-none-eabi-NAME for build.ninja: tools/binutils (relative path) or the one on PATH."""
    path = binutil(name, ROOT)
    return os.path.relpath(path, ROOT) if os.path.isabs(path) else path


def _write_if_changed(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path) and open(path).read() == text:
        return
    with open(path, "w") as f:
        f.write(text)


if __name__ == "__main__":
    main()
