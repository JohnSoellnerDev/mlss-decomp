"""Data as C++: the initializers of tables that a source defines itself, for the extractor (tools/extract.py)."""

import itertools

import constants

WIDTH = 118
INT_NAMES = {(1, False): "u8", (1, True): "s8", (2, False): "u16", (2, True): "s16", (4, False): "u32", (4, True): "s32",
             (8, False): "u64", (8, True): "s64"}
C_NAMES = {"int", "short int", "long int", "unsigned char", "signed char", "unsigned int", "short unsigned int", "long unsigned int",
           "long long int", "long long unsigned int"}

# What the numbers in a table or in a field of a structure mean, as tools/constants.py reads it. Fields whose type is an enum
# need no entry. The source of a table has to include what declares the names.
MEANINGS = {
    "AccessoryRow.stat": "GearStat/GearEffect-1",
    "Attack.hitFlags": "AttackFlag*|+",
    "Attack.openFlags": "ATTACK_OPEN*|+",
    "Attack.dodge": "DodgeKind",
    "BattleEnemy.id": "EnemyId",
    "BattleEnemy.gfx": "NO_PART_GFX",
    "BattleEntry.background": "ROOM_BACKGROUND",
    "BattleEntry.flags": "BATTLE_NO_FLEE*|+",
    "BroStats.gearStat": "GearStat/GearEffect-1",
    "DropRoll.item1": "Goods",
    "DropRoll.item2": "Goods",
    "GearRow.stat1": "GearStat",
    "GearRow.stat2": "GearStat/GearEffect-1",
    "GearRow.wearers": "Wearer*",
    "ItemEntry.kind": "ItemKind",
    "ItemEntry.flags": "ItemPlace*",
    "ItemEntry.amount": "ItemAmount",
    "MapAnimEntry.flags": "MapAnimFlag*|+",
    "MapAnimEntry.mode": "MapAnimMode",
    "MapAnimFrame.duration": "MAP_ANIM_FRAME_LAST*|+",
    "MapBlendEntry.mode": "MapBlendMode",
    "MapChange.flag": "MAP_CHANGE_NO_FLAG",
    "MapPaletteAnim.flags": "MapPaletteFlag*|+",
    "MapTile.blockShape": "TileShape",
    "MapTile.floorSlope": "TileShape",
    "MapTile.kind": "TileKind",
    "MapWave.mode": "MapWaveMode",
    "MbActor.kind": "MbActorKind",
    "MbEffect.kind": "MbEffectKind",
    "MbFreeziePart.size": "FREEZIE_PARTS_END",
    "MbSceneRecord.style": "MbFieldStyle",
    "MbSceneRecord.jingle": "MbSong",
    "MbSceneRecord.song": "MbSong",
    "MbSpawn.kind": "MbActorKind",
    "PartTemplate.status": "IS_MAIN_PART*|PartDownChance|PartPoisonChance|PartStatChance|+",
    "PartTemplate.reaction": "PartReaction*<<6|PartReaction*<<4|PartReaction*<<2|+",
    "PartTemplate.thunder": "PartElement",
    "PartTemplate.fire": "PartElement",
    "PartTemplate.dropItem0": constants.THING,
    "PartTemplate.dropItem1": constants.THING,
    "gCastleGearShopGoods": constants.THING,
    "gCastleItemShopGoods": constants.THING,
    "gFungitownGearShopGoods": constants.THING,
    "gFungitownItemShopGoods": constants.THING,
}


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


class Fields(list):
    """The values of a structure, with the names of its fields."""

    def __init__(self, values, names):
        super().__init__(values)
        self.names = names


class Initializer:
    """Writes what lies at an address as the initializer of a type. address_of(value, type) gives the text of a pointer."""

    def __init__(self, data, address_of):
        self.data, self.number, self.address_of = data, int.from_bytes(data, "little"), address_of

    def bits(self, offset, size, signed=False):
        n = self.number >> offset & (1 << size) - 1
        return n - (1 << size) if signed and n >> size - 1 else n

    def value(self, t, offset, size=None, meaning=None):
        """A tree of the texts of the values: a text, or a list of trees. offset and size are bits, meaning is one of MEANINGS."""
        if t.name == "ScriptAddr":
            return self.address_of(self.bits(offset, 32), t)
        u = t.target
        size = size or u.size * 8
        if u.kind == "array":
            part = self.data[offset // 8:(offset + size) // 8]
            if u.of.size == 1 and len(part) > 3 and is_text(part):
                return '"%s"' % escape(part.rstrip(b"\0"))
            return [self.value(u.of, offset + i * u.of.size * 8, meaning=meaning) for i in range(u.count)]
        if u.kind in ("struct", "union"):
            return self.structure(u, offset)
        if u.kind == "pointer":
            return self.address_of(self.bits(offset, 32), t)
        n = self.bits(offset, size, u.kind == "char" or u.kind == "int" and u.signed)
        if u.kind == "enum":
            return u.names.get(n) or f"({u.name}){n}"
        if u.name == "bool":
            if n not in (0, 1):
                raise ValueError(f"invalid bool value: {n}")
            return ["false", "true"][n]
        if constants.name(n, meaning) != str(n):
            return constants.name(n, meaning)
        return str(n) if n < 1 << 31 else f"0x{n:X}"  # C warns of a decimal number that is no int

    def structure(self, u, offset):
        if u.bases:
            raise ValueError(f"{u.name} has a base class: C++ cannot initialize it with a list")
        fields = [f for f in u.fields if f[0]]
        fields = fields[:1] if u.kind == "union" else fields
        covered, out = 0, []
        for name, t, at, size in fields:
            out.append(self.value(t, offset + at, size, MEANINGS.get(f"{u.name}.{name}")))
            covered |= (1 << size) - 1 << at
        rest = self.bits(offset, u.size * 8) & ~covered
        if rest:
            raise ValueError(f"{u.name}: what has no name is not zero")
        return Fields(out, [f[0] for f in fields])

    def rows(self, table, t, count=None):
        """The lines of the initializer of a table without its braces: that of an array with count entries, or of one value."""
        entries = [self.value(t, i * t.size * 8, meaning=MEANINGS.get(table)) for i in range(count or 1)]
        if count is None and isinstance(entries[0], list):
            return inner_lines(entries[0], "    ")
        if not any(isinstance(e, list) for e in entries):
            return fill(entries, "    ")
        names = next((field_names(e) for e in entries if fits(e, "    ")), [])
        return [f"    /* {', '.join(names)} */\n"] * bool(names) + [line for e in entries for line in layout(e, "    ")]


def is_text(data):
    text = data.rstrip(b"\0")
    return len(text) > 2 and len(text) < len(data) and all(0x20 <= c < 0x7F for c in text)


def escape(data):
    return "".join(chr(c) if 0x20 <= c < 0x7F and c not in b'"\\' else f"\\{c:03o}" for c in data)


def one_line(tree):
    return tree if isinstance(tree, str) else "{ " + ", ".join(map(one_line, tree)) + " }"


def field_names(tree):
    """The names of the fields of the structure, or of those in an array."""
    return tree.names if isinstance(tree, Fields) else field_names(tree[0]) if isinstance(tree, list) else []


def fits(tree, indent):
    return len(indent) + len(one_line(tree)) + 1 <= WIDTH


def layout(tree, indent):
    """The lines of a value: one line if it fits, otherwise more with what is in it."""
    if isinstance(tree, str) or fits(tree, indent):
        return [f"{indent}{one_line(tree)},\n"]
    return [indent + "{\n", *inner_lines(tree, indent + "    "), indent + "},\n"]


def inner_lines(tree, indent):
    """The lines of the parts of a value: a structure has one or more for each field and says its name."""
    if isinstance(tree, Fields):
        fields = [(layout(part, indent), name) for part, name in zip(tree, tree.names)]
        return [line for lines, name in fields
                for line in ([f"{lines[0][:-1]} /* {name} */\n"] if len(lines) == 1 else [f"{indent}/* {name} */\n", *lines])]
    return [line for is_list, parts in itertools.groupby(tree, lambda part: isinstance(part, list))
            for line in ([x for part in parts for x in layout(part, indent)] if is_list else fill(list(parts), indent))]


def fill(values, indent):
    """Lines of values, as many as fit but in round numbers if they are all short."""
    longest = max(map(len, values), default=0)
    per_line = next((n for n in (16, 8, 4, 2) if n * (longest + 2) + len(indent) <= WIDTH), 1)
    return [indent + ", ".join(values[i:i + per_line]) + ",\n" for i in range(0, len(values), per_line)]
