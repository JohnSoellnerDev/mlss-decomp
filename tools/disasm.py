#!/usr/bin/env python3
"""Disassemble functions of the MLSS ROM into GNU as source, one file per function.

    tools/disasm.py [--rom baserom.gba] [--symbols config/symbols.txt] FUNC...   (names or addresses)
    tools/disasm.py --write [UNIT...]      asm/UNIT/FUNC.s for these units (all without names)

asm/ is not in the repository: configure.py runs `--write` whenever config/ or this file
changed, so asm/ always follows config/symbols.txt and config/units.txt (edits in asm/ get
overwritten). Files only change when their text does; files of functions that no longer
exist are removed.

Every function runs from its entry to the next symbol in config/symbols.txt. Inside that
range the code is followed recursively (branches, jump tables, code addresses in pool words
such as the landing label of __builtin_setjmp); words loaded with
`ldr rX, [pc, #n]` become literal pools. Pool words are written as symbols where the value
is a known function or data address (see `symbolize`). Bytes behind the last reached
instruction/pool word that are not alignment padding are reported as data ("tail"), so the
caller can give them their own data symbol.

Instructions that GNU as encodes differently are written as raw `.2byte`/`.4byte`
(`tools/bin/ninja expected` checks the result against the ROM).
Needs capstone (tools/setup.sh puts it into tools/pylib).
"""
import argparse
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(1, os.path.join(os.path.dirname(os.path.abspath(__file__)), "pylib"))
import capstone
from capstone import arm as csarm

ROM_BASE = 0x08000000
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

EWRAM = (0x02000000, 0x02040000)
IWRAM = (0x03000000, 0x03007E00)  # without the stack and the BIOS area at the end


# ---------------------------------------------------------------------------- symbols

from symbols import Sym, binutil, load_symbols, load_units, write_symbols  # noqa: E402


# ---------------------------------------------------------------------------- analysis

class Func:
    def __init__(self, sym, limit):
        self.sym, self.addr, self.limit = sym, sym.addr, limit
        self.thumb = sym.kind == "thumb"
        self.insns = {}       # addr -> capstone insn
        self.pool = set()     # addresses of 4-byte pool words
        self.jt = {}          # addr of jump table word -> target
        self.labels = set()   # branch / pool / table targets inside the function
        self.calls = set()
        self.inner_bl = set()  # bl targets inside the function
        self.known_jt = set()  # jump table words found in earlier analysis passes
        self.unreached = set()
        self.end = sym.addr
        self.warnings = []


class Disassembler:
    def __init__(self, rom, syms):
        self.rom, self.syms = rom, syms
        self.thumb_cs = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_THUMB)
        self.arm_cs = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
        for c in (self.thumb_cs, self.arm_cs):
            c.detail = True
            c.syntax = capstone.CS_OPT_SYNTAX_NOREGNAME  # r9-r12 instead of sb/sl/fp/ip
        self.order = sorted(syms)

    def u16(self, a):
        return struct.unpack_from("<H", self.rom, a - ROM_BASE)[0]

    def u32(self, a):
        return struct.unpack_from("<I", self.rom, a - ROM_BASE)[0]

    def next_symbol(self, addr):
        import bisect
        i = bisect.bisect_right(self.order, addr)
        while i < len(self.order) and self.syms[self.order[i]].kind in ("ram", "label"):
            i += 1
        return self.order[i] if i < len(self.order) else ROM_BASE + len(self.rom)

    def decode(self, f, a):
        c = self.thumb_cs if f.thumb else self.arm_cs
        n = 4 if not f.thumb else (4 if (self.u16(a) & 0xF800) == 0xF000 else 2)
        if a + n > f.limit:
            return None
        insn = next(c.disasm(self.rom[a - ROM_BASE:a - ROM_BASE + n], a, 1), None)
        if insn is None or insn.size != n:
            return None
        return insn

    def analyze(self, sym, limit=None):
        f = Func(sym, limit or self.next_symbol(sym.addr))
        if sym.size:
            f.limit = min(f.limit, sym.addr + sym.size)
        # later passes: pool words and jump tables found before stop linear decoding (also behind
        # a far-jump bl, see _effects)
        for _ in range(3):
            f.insns.clear(); f.jt.clear(); f.labels.clear(); f.calls.clear(); f.inner_bl.clear()
            pool_before, jt_before = set(f.pool), set(f.known_jt)
            self._walk(f, [f.addr])
            entries = self._code_pointers(f) - f.labels
            while entries:
                f.labels |= entries
                self._walk(f, sorted(entries))
                entries = self._code_pointers(f) - f.labels
            f.known_jt |= set(f.jt)
            if f.pool == pool_before and f.known_jt == jt_before:
                break
        covered = [a + i.size for a, i in f.insns.items()] + [a + 4 for a in f.pool] + [a + 4 for a in f.jt]
        f.end = max(covered) if covered else f.addr
        if sym.size:
            f.end = sym.addr + sym.size
        elif f.end < f.limit:
            # bytes up to the next symbol belong to this function, except the zero padding
            # that aligns the next function to 4 bytes
            gap = self.rom[f.end - ROM_BASE:f.limit - ROM_BASE]
            if not (len(gap) == 2 and f.limit % 4 == 0 and gap == bytes(2)):
                f.end = f.limit
                f.warnings.append(f"{len(gap)} bytes behind the last instruction up to {f.limit:08X}")
        self._fill_unreached(f)
        return f

    def _walk(self, f, work):
        step = 2 if f.thumb else 4
        seen = set()
        while work:
            a = work.pop()
            while True:
                if a in seen or a in f.insns or a in f.pool or a in f.jt or not (f.addr <= a < f.limit):
                    break
                if any(p <= a < p + 4 for p in (a - 2,) if p in f.pool):
                    break
                seen.add(a)
                insn = self.decode(f, a)
                if insn is None:
                    f.warnings.append(f"undecodable at {a:08X}")
                    break
                f.insns[a] = insn
                stop = self._effects(f, insn, work)
                if stop:
                    break
                a += insn.size

    def _code_pointers(self, f):
        """Code addresses inside the function held by its pool words: the landing label that
        __builtin_setjmp stores is only reached through such a word, so it is another entry point
        of the walk. Only instruction boundaries count (not inside an instruction, a pool word or
        a jump table)."""
        inside = set()
        for a, i in f.insns.items():
            inside.update(range(a + 1, a + i.size))
        for a in list(f.pool) + list(f.jt):
            inside.update(range(a, a + 4))
        step = 2 if f.thumb else 4
        return {w for w in map(self.u32, f.pool) if f.addr < w < f.limit and w % step == 0 and w not in inside}

    def _pc_rel(self, f, insn):
        """Address loaded by `ldr rX, [pc, #n]`, or None."""
        if insn.id != csarm.ARM_INS_LDR or len(insn.operands) < 2:
            return None
        mem = insn.operands[1]
        if mem.type != csarm.ARM_OP_MEM or mem.mem.base != csarm.ARM_REG_PC or mem.mem.index:
            return None
        if f.thumb:
            return ((insn.address + 4) & ~3) + mem.mem.disp
        return insn.address + 8 + mem.mem.disp

    def _effects(self, f, insn, work):
        """Record targets of insn; True when control does not continue behind it."""
        mn = insn.mnemonic
        ops = insn.operands
        pool = self._pc_rel(f, insn)
        if pool is not None:
            if f.addr <= pool < f.limit:
                f.pool.add(pool)
                f.labels.add(pool)
            else:
                f.warnings.append(f"pool word {pool:08X} outside the function ({insn.address:08X})")
            if ops[0].reg == csarm.ARM_REG_PC:
                return insn.cc in (csarm.ARM_CC_AL, csarm.ARM_CC_INVALID)
            return False
        if insn.id in (csarm.ARM_INS_B, csarm.ARM_INS_BL) and ops and ops[0].type == csarm.ARM_OP_IMM:
            t = ops[0].imm
            uncond = insn.cc in (csarm.ARM_CC_AL, csarm.ARM_CC_INVALID)
            if insn.id == csarm.ARM_INS_BL:
                if f.addr < t < f.limit and t not in self.syms:
                    # far jump inside the function (agbcc uses bl when b cannot reach), or a call
                    # of a function that has no symbol yet: follow both ways
                    f.labels.add(t); work.append(t)
                    f.inner_bl.add(t)
                    # a far jump does not come back: a pool or jump table (maybe behind the two
                    # zero bytes that align it) right after it ends the straight-line code
                    nxt = insn.address + 4
                    data = f.pool | f.known_jt | set(f.jt)
                    return nxt in data or (f.thumb and nxt % 4 == 2 and self.u16(nxt) == 0
                                           and nxt + 2 in data)
                f.calls.add(t)
                return False
            if f.addr <= t < f.limit:
                f.labels.add(t); work.append(t)
            else:
                f.warnings.append(f"branch out of the function to {t:08X} ({insn.address:08X})")
            return uncond
        if insn.id == csarm.ARM_INS_BX:
            return insn.cc in (csarm.ARM_CC_AL, csarm.ARM_CC_INVALID)
        if insn.id == csarm.ARM_INS_POP or (insn.id in (csarm.ARM_INS_LDM,) and not f.thumb):
            regs = [o.reg for o in ops if o.type == csarm.ARM_OP_REG]
            if csarm.ARM_REG_PC in regs:
                return insn.cc in (csarm.ARM_CC_AL, csarm.ARM_CC_INVALID)
            return False
        if insn.id in (csarm.ARM_INS_MOV, csarm.ARM_INS_ADD) and ops and ops[0].type == csarm.ARM_OP_REG \
                and ops[0].reg == csarm.ARM_REG_PC:
            self._jump_table(f, insn, work)
            return insn.cc in (csarm.ARM_CC_AL, csarm.ARM_CC_INVALID)
        if insn.id == csarm.ARM_INS_ADR or (insn.id == csarm.ARM_INS_ADD and len(ops) == 3
                                            and ops[1].type == csarm.ARM_OP_REG and ops[1].reg == csarm.ARM_REG_PC
                                            and ops[2].type == csarm.ARM_OP_IMM):
            base = ((insn.address + 4) & ~3) if f.thumb else insn.address + 8
            t = base + (ops[-1].imm if insn.id == csarm.ARM_INS_ADD else 0)
            if insn.id == csarm.ARM_INS_ADR:
                t = ops[1].imm if ops[1].type == csarm.ARM_OP_IMM else t
            if f.addr <= t < f.limit:
                f.labels.add(t)
        return False

    def _jump_table(self, f, insn, work):
        """agbcc switch: ldr rT, =table; add rA, rI, rT; ldr rA, [rA]; mov pc, rA.

        The table register is followed back through the instructions before the jump (other
        literal loads can sit in between)."""
        table = None
        src = self._reg_source(f, insn.address, insn.operands[-1].reg)
        if src and src[0] == "load":
            add = self._reg_source(f, src[2], src[1])
            if add and add[0] == "add":
                for r in add[1:3]:
                    lit = self._reg_source(f, add[3], r)
                    if lit and lit[0] == "lit" and insn.address < lit[1] < f.limit + 0x10000:
                        table = lit[1]
        if table is None:
            f.warnings.append(f"computed jump without table at {insn.address:08X}")
            return
        if table >= f.limit:
            f.warnings.append(f"jump table {table:08X} outside the function ({insn.address:08X})")
            return
        f.labels.add(table)
        a, first_target = table, f.limit + 0x10000
        while a + 4 <= f.limit and a < first_target and a not in f.insns:
            w = self.u32(a)
            t = w & ~1
            if not (f.addr <= t < f.limit + 0x10000) or table <= t < a + 4:
                break
            if t >= f.limit:
                f.warnings.append(f"jump table target {t:08X} outside the function ({insn.address:08X})")
                first_target = min(first_target, t)
                a += 4
                continue
            f.jt[a] = w
            f.labels.add(t)
            work.append(t)
            if t > table:
                first_target = min(first_target, t)
            a += 4

    def _reg_source(self, f, before, reg, window=40):
        """How reg got its value before address `before` (same block, at most `window` bytes back):
        ("lit", value) | ("load", base_reg, addr) | ("add", reg_a, reg_b, addr) | None."""
        for a in range(before - (2 if f.thumb else 4), before - window, -(2 if f.thumb else 4)):
            i = f.insns.get(a)
            if i is None or not i.operands or i.operands[0].type != csarm.ARM_OP_REG:
                continue
            if i.operands[0].reg != reg or i.id in (csarm.ARM_INS_CMP, csarm.ARM_INS_TST, csarm.ARM_INS_STR,
                                                    csarm.ARM_INS_STRB, csarm.ARM_INS_STRH, csarm.ARM_INS_CMN):
                continue
            p = self._pc_rel(f, i)
            if p is not None:
                return ("lit", self.u32(p))
            ops = i.operands
            if i.id == csarm.ARM_INS_LDR and ops[1].type == csarm.ARM_OP_MEM and not ops[1].mem.index \
                    and ops[1].mem.disp == 0:
                return ("load", ops[1].mem.base, a)
            if i.id == csarm.ARM_INS_ADD and len(ops) == 3 and ops[2].type == csarm.ARM_OP_REG:
                return ("add", ops[1].reg, ops[2].reg, a)
            if i.id == csarm.ARM_INS_ADD and len(ops) == 2 and ops[1].type == csarm.ARM_OP_REG:
                return ("add", ops[0].reg, ops[1].reg, a)
            if i.id in (csarm.ARM_INS_MOV, csarm.ARM_INS_ADD) and ops[1].type == csarm.ARM_OP_REG and \
                    (len(ops) == 2 or (ops[2].type == csarm.ARM_OP_IMM and ops[2].imm == 0)):
                return self._reg_source(f, a, ops[1].reg, window)
            return None
        return None

    def _fill_unreached(self, f):
        """Code between reached parts that nothing branches to (dead code after noreturn calls)."""
        covered = set()
        for a, i in f.insns.items():
            covered.update(range(a, a + i.size))
        for a in list(f.pool) + list(f.jt):
            covered.update(range(a, a + 4))
        if not covered:
            return
        top = f.end
        step = 2 if f.thumb else 4
        a = f.addr
        while a < top:
            if a in covered:
                a += 1
                continue
            # alignment padding before a pool / table
            if f.thumb and a % 4 == 2 and self.u16(a) == 0 and (a + 2) in covered and \
                    ((a + 2) in f.pool or (a + 2) in f.jt):
                a += 2
                continue
            insn = self.decode(f, a) if a % step == 0 else None
            if insn is None or any(x in covered for x in range(a, a + insn.size)):
                a += 1
                continue
            f.insns[a] = insn
            f.unreached.add(a)
            covered.update(range(a, a + insn.size))
            a += insn.size


# ---------------------------------------------------------------------------- output

def lab(a):
    return f".L{a:08X}"


def load_numeric_pool():
    """Pool words written differently from the symbol that has their value
    (config/pool_numbers.txt), as {ROM address: text}. A line ending in "written as a number"
    gives None: the original source used a plain address there, e.g. gObjLists as a number, and
    only a number lets GCC build the next addresses from it.
    A line ending in "written as SYMBOL+0xOFF" gives that text: the original reached the
    address as an offset into another object (e.g. a field of gSys)."""
    path = os.path.join(ROOT, "config/pool_numbers.txt")
    if not os.path.exists(path):
        return {}
    pool = {}
    for l in open(path):
        if not l.strip() or l.startswith("#"):
            continue
        as_text = l.rsplit(" written as ", 1)[-1].strip()
        pool[int(l.split()[0], 16)] = None if as_text == "a number" else as_text
    return pool


class Writer:
    def __init__(self, dis, code_ranges):
        self.dis, self.syms = dis, dis.syms
        self.code_ranges = code_ranges
        self.data_starts = sorted(a for a, s in self.syms.items() if s.kind in ("data", "ram") and s.size)
        self.raw_texts = set()  # (thumb, text, encoding) that GNU as encodes differently
        self.numeric_pool = load_numeric_pool()

    def in_code(self, a):
        return any(s <= a < e for s, e in self.code_ranges)

    def symbolize(self, w, f=None):
        """Text for a pool word with value w: label inside the function, function, data symbol
        (+offset) or number."""
        if f is not None and f.addr <= w < f.end and w in f.labels:
            return lab(w)
        s = self.syms.get(w & ~1)
        if s is not None and s.is_func and (s.kind == "thumb") == bool(w & 1):
            return s.name  # functions outside the code units are PROVIDEd by the linker script
        s = self.syms.get(w)
        if s is not None and not s.is_func:
            return s.name
        import bisect
        i = bisect.bisect_right(self.data_starts, w) - 1
        if i >= 0:
            s = self.syms[self.data_starts[i]]
            if s.addr < w < s.addr + s.size:
                return f"{s.name}+0x{w - s.addr:X}"
        return f"0x{w:08X}"

    def pool_word(self, f, a):
        """Text for the pool word at a. GCC keeps one entry per constant in a pool, so two words with
        the same value in one pool are different expressions for it: gSineTable[64] for a second
        gCosineTable (the sine table runs straight into the cosine table), and the `dup=` name of
        config/symbols.txt for the first of two words of a RAM routine that starts its block. Code that
        copies a block of routines has its end and its start in two words next to each other: the end
        gets the `end=` name."""
        if a in self.numeric_pool:
            text = self.numeric_pool[a]
            if text is None:
                return f"0x{self.dis.u32(a):08X}"  # the original wrote this address as a number
            name, _, off = text.partition("+")
            s = next((x for x in self.syms.values() if x.name == name), None)
            if s is None or s.addr + int(off or "0", 16) != self.dis.u32(a):
                sys.exit(f"config/pool_numbers.txt: {a:08X} is not {text}")
            return text  # the original reached this address as an offset into another object
        text = self.symbolize(self.dis.u32(a), f)
        s = self.syms.get(self.dis.u32(a) & ~1)
        named = s is not None and s.name == text
        if named and s.names("end") and any(
                q in f.pool and self.dis.u32(q) in self.syms and 0 < s.addr - self.dis.u32(q) < 0x1000
                for q in (a - 4, a + 4)):
            return s.names("end")[0]
        dup = s.names("dup") if named else []
        if dup:
            # the routine and its block start: two names for one address, the routine comes first
            p = a + 4
            while p in f.pool:
                if self.dis.u32(p) == self.dis.u32(a):
                    return dup[0]
                p += 4
        if text == "gCosineTable":
            p = a - 4
            while p in f.pool:
                if self.symbolize(self.dis.u32(p), f) == text:
                    return "gSineTable+0x80"
                p -= 4
        return text

    def operand_text(self, f, insn):
        """Instruction text, or None when it has to be written as raw bytes."""
        mn, op = insn.mnemonic, insn.op_str
        ops = insn.operands
        pool = self.dis._pc_rel(f, insn)
        if pool is not None and pool in f.pool:
            return f"{mn} {op.split(',')[0]}, {lab(pool)}"
        if insn.id in (csarm.ARM_INS_B, csarm.ARM_INS_BL) and ops and ops[0].type == csarm.ARM_OP_IMM:
            t = ops[0].imm
            if t in f.labels and (insn.id == csarm.ARM_INS_B or t not in self.syms):
                return f"{mn} {lab(t)}"
            s = self.syms.get(t)
            if s is not None and s.is_func and self.in_code(t) and (s.kind == "thumb") == f.thumb:
                return f"{mn} {s.name}"  # (a branch into the other mode would get a linker veneer)
            return None  # target without a symbol in the code units
        if insn.id == csarm.ARM_INS_ADR:
            base = ((insn.address + 4) & ~3) if f.thumb else insn.address + 8
            t = ops[1].imm
            if f.addr <= t < f.end:
                return f"add {op.split(',')[0]}, pc, #0x{t - base:X}"
            return None
        if "pc" in op and insn.id not in (csarm.ARM_INS_MOV, csarm.ARM_INS_ADD, csarm.ARM_INS_BX,
                                          csarm.ARM_INS_POP, csarm.ARM_INS_PUSH, csarm.ARM_INS_LDM,
                                          csarm.ARM_INS_STM, csarm.ARM_INS_STMDB):
            return None  # other pc-relative forms
        text = f"{mn} {op}" if op else mn
        m = re.fullmatch(r"add (r\d), sp, \1", text) if f.thumb else None
        if m:
            text = f"add {m.group(1)}, sp"  # GNU as does not take the three-operand form
        enc = bytes(insn.bytes)
        if (f.thumb, text, enc) in self.raw_texts:
            return None
        return text

    def raw_insn(self, f, insn):
        if insn.size == 2:
            return f".2byte 0x{self.dis.u16(insn.address):04X}"
        if f.thumb:
            return f".2byte 0x{self.dis.u16(insn.address):04X}, 0x{self.dis.u16(insn.address + 2):04X}"
        return f".4byte 0x{self.dis.u32(insn.address):08X}"

    def plain_texts(self, f):
        """(thumb, text, encoding) of the instructions whose text has no label or symbol."""
        out = set()
        for a, insn in f.insns.items():
            if self.dis._pc_rel(f, insn) is not None or insn.id in (csarm.ARM_INS_B, csarm.ARM_INS_BL, csarm.ARM_INS_ADR):
                continue
            text = f"{insn.mnemonic} {insn.op_str}" if insn.op_str else insn.mnemonic
            out.add((f.thumb, text, bytes(insn.bytes)))
        return out

    def check_encodings(self, items, tmpdir):
        """Assemble every distinct instruction text once; remember those GNU as encodes differently."""
        import subprocess
        for thumb in (True, False):
            group = sorted({(t, e) for th, t, e in items if th == thumb})
            if not group:
                continue
            src = os.path.join(tmpdir, "enc.s")
            with open(src, "w") as fh:
                fh.write("\t.syntax unified\n\t" + (".thumb" if thumb else ".arm") + "\n")
                for text, _ in group:
                    fh.write(f"\t.balign 8, 0xEE\n\t{text}\n")
                fh.write("\t.balign 8, 0xEE\n")
            obj, binf = src[:-2] + ".o", src[:-2] + ".bin"
            r = subprocess.run([binutil("as"), "-mcpu=arm7tdmi", "-o", obj, src], capture_output=True, text=True)
            if r.returncode != 0:
                # texts GNU as rejects: find them one by one
                bad = set()
                for text, enc in group:
                    with open(src, "w") as fh:
                        fh.write("\t.syntax unified\n\t" + (".thumb" if thumb else ".arm") + f"\n\t{text}\n")
                    if subprocess.run([binutil("as"), "-mcpu=arm7tdmi", "-o", obj, src],
                                      capture_output=True).returncode != 0:
                        bad.add(text)
                for text, enc in group:
                    if text in bad:
                        self.raw_texts.add((thumb, text, enc))
                group = [(t, e) for t, e in group if t not in bad]
                with open(src, "w") as fh:
                    fh.write("\t.syntax unified\n\t" + (".thumb" if thumb else ".arm") + "\n")
                    for text, _ in group:
                        fh.write(f"\t.balign 8, 0xEE\n\t{text}\n")
                    fh.write("\t.balign 8, 0xEE\n")
                subprocess.run([binutil("as"), "-mcpu=arm7tdmi", "-o", obj, src], check=True)
            subprocess.run([binutil("objcopy"), "-O", "binary", "-j", ".text", obj, binf], check=True)
            out = open(binf, "rb").read()
            for i, (text, enc) in enumerate(group):
                slot = out[8 * i:8 * i + 8]
                if slot[:len(enc)] != enc or (len(enc) < 8 and slot[len(enc)] != 0xEE):
                    self.raw_texts.add((thumb, text, enc))

    def body(self, f):
        """Lines of the function body (without the function header/footer macros)."""
        dis = self.dis
        out = []
        a = f.addr
        while a < f.end:
            if a in f.labels and a != f.addr:
                out.append(f"{lab(a)}:")
            if a in f.insns:
                insn = f.insns[a]
                text = self.operand_text(f, insn)
                if text is None:
                    comment = f"{insn.mnemonic} {insn.op_str}".strip()
                    out.append(f"\t{self.raw_insn(f, insn)} @ {comment}")
                else:
                    out.append(f"\t{text}")
                a += insn.size
            elif a in f.pool:
                out.append(f"\t.4byte {self.pool_word(f, a)}")
                a += 4
            elif a in f.jt:
                w = f.jt[a]
                out.append(f"\t.4byte {lab(w & ~1)}" + ("+1" if w & 1 else ""))
                a += 4
            elif f.thumb and a % 4 == 2 and dis.u16(a) == 0 and (a + 2 in f.pool or a + 2 in f.jt):
                out.append("\t.align 2, 0")
                a += 2
            else:
                # bytes the walk did not reach: raw up to the next known item
                b = a + 1
                while b < f.end and b not in f.insns and b not in f.pool and b not in f.jt and b not in f.labels:
                    b += 1
                chunk = dis.rom[a - ROM_BASE:b - ROM_BASE]
                for i in range(0, len(chunk), 16):
                    out.append("\t.byte " + ", ".join(f"0x{x:02X}" for x in chunk[i:i + 16]))
                a = b
        return out


def unit_functions(syms, unit):
    start, end, _ = unit
    return [syms[a] for a in sorted(syms) if start <= a < end and syms[a].is_func]


def write_some_units(job):
    """The part of write_units one process does: (functions, texts kept raw, files written, all files)."""
    import tempfile
    rom, syms, units, todo, outroot = job
    dis = Disassembler(rom, syms)
    w = Writer(dis, [(s, e) for s, e, _ in units])
    funcs = []
    for u in todo:
        for s in unit_functions(dis.syms, u):
            funcs.append((u, dis.analyze(s, limit=min(dis.next_symbol(s.addr), u[1]))))
    items = set()
    for _, f in funcs:
        items |= w.plain_texts(f)
    with tempfile.TemporaryDirectory() as tmp:
        w.check_encodings(items, tmp)
    written, wanted = 0, set()
    for u, f in funcs:
        d = os.path.join(outroot, u[2])
        os.makedirs(d, exist_ok=True)
        path = os.path.join(d, f.sym.name + ".s")
        wanted.add(os.path.normpath(path))
        text = "\n".join(w.body(f)) + "\n"
        if os.path.exists(path) and open(path).read() == text:
            continue  # unchanged: keep the mtime, so ninja does not rebuild the unit
        with open(path, "w") as fh:
            fh.write(text)
        written += 1
    return len(funcs), w.raw_texts, written, wanted


def write_units(dis, units, which, outroot):
    from concurrent.futures import ProcessPoolExecutor
    todo = [u for u in units if not which or u[2] in which]
    # one part per process, each with about the same amount of code
    n = min(len(os.sched_getaffinity(0)), 8)
    parts = [[] for _ in range(n)]
    for u in sorted(todo, key=lambda u: u[0] - u[1]):
        min(parts, key=lambda p: sum(e - s for s, e, _ in p)).append(u)
    with ProcessPoolExecutor(n) as pool:
        done = list(pool.map(write_some_units, [(dis.rom, dis.syms, units, p, outroot) for p in parts if p]))
    raw_texts = set().union(*(d[1] for d in done))
    print(f"{sum(d[0] for d in done)} functions, {len(raw_texts)} instruction texts kept as raw bytes", file=sys.stderr)
    written, wanted = sum(d[2] for d in done), set().union(*(d[3] for d in done))
    # files of functions that were renamed, merged or moved to another unit
    removed = 0
    for top in ([os.path.join(outroot, u[2]) for u in todo] if which else [outroot]):
        for dp, _, files in os.walk(top, topdown=False):
            for fn in files:
                p = os.path.normpath(os.path.join(dp, fn))
                if fn.endswith(".s") and p not in wanted:
                    os.remove(p)
                    removed += 1
            if dp != outroot and not os.listdir(dp):
                os.rmdir(dp)
    print(f"wrote {written} files, removed {removed}", file=sys.stderr)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rom", default=os.path.join(ROOT, "baserom.gba"))
    ap.add_argument("--symbols", default=os.path.join(ROOT, "config/symbols.txt"))
    ap.add_argument("--units", default=os.path.join(ROOT, "config/units.txt"))
    ap.add_argument("--write", nargs="*", metavar="UNIT",
                    help="write asm/UNIT/FUNC.s for these units (all without names)")
    ap.add_argument("--out", default=os.path.join(ROOT, "asm"))
    ap.add_argument("funcs", nargs="*", help="print these functions (names or addresses)")
    args = ap.parse_args()
    rom = open(args.rom, "rb").read()
    syms = load_symbols(args.symbols)
    dis = Disassembler(rom, syms)
    units = load_units(args.units) if os.path.exists(args.units) else []
    if args.write is not None:
        write_units(dis, units, set(args.write), args.out)
        return
    byname = {s.name: s for s in syms.values()}
    w = Writer(dis, [(s, e) for s, e, _ in units])
    for name in args.funcs:
        s = byname.get(name) or syms.get(int(name, 16))
        f = dis.analyze(s)
        print(f"@ {s.name} {s.addr:08X}..{f.end:08X} (limit {f.limit:08X})")
        for warn in f.warnings:
            print(f"@ warning: {warn}")
        print("\n".join(w.body(f)))


if __name__ == "__main__":
    main()
