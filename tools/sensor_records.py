"""The records in gSensorBoxes (`as=sensors` in config/symbols.txt): the parameters of the field enemies and what they watch.

A record does not say what it is, only the script commands that use it do, `set_behavior_and_sensor BEHAVIOR, parameters,
sensor`. STRUCTS says which structures of include/struct/enemy_params.h and sensor.h a behavior (a row of gFieldBehaviors)
reads. A record can end before its structure does, when its behavior reads no more or the original forgot it."""
import struct
from collections import Counter, namedtuple

import constants

HEADERS = ["struct/enemy_params.h", "struct/sensor.h"]
COMMAND = "set_behavior_and_sensor"
# behavior -> the structures of its parameters and of its sensor
STRUCTS = {
    8: ("SpinyParams", "AreaSensor"), 9: ("SpinyParams", "PathSensor"), 10: ("FlyParams", "TileBox"), 11: ("FlyParams", "TileBox"),
    12: ("BeanieParams", "HuntSensor"), 13: ("BeanieParams", "HuntSensor"), 14: ("HuntParams", "HuntSensor"),
    15: ("HuntParams", "HuntSensor"), 16: ("SwormParams", "TileBox"), 17: ("ParabeanieParams", "GuardSensor"),
    18: ("LakipeaParams", "LakipeaSensor"), 19: ("SharpeaParams", "GuardSensor"), 20: ("SharpeaParams", "SharpeaSensor"),
    21: ("TanoombaParams", "TileBox"), 22: ("BobOmbParams", "TileBox"), 23: ("TroopeaParams", "GuardSensor"),
    24: ("ParatroopeaParams", "ParatroopeaSensor"), 25: ("SpinyParams", "TileBox"), 26: ("HuntParams", "HuntSensor"),
    27: ("ChuckGuyParams", "TileBox"), 28: ("HuntParams", "TileBox"), 29: ("VirusParams", "VirusSensor"),
    30: ("GrittyGoombaParams", "GuardSensor"), 31: ("AnubooParams", "TileBox"), 32: ("GoomdiverParams", "TileBox"),
    33: ("CheepCheepParams", "TileBox"), 34: ("BlooperParams", "DiveSensor"), 36: ("DiveParams", "DiveSensor"),
    37: ("StarkissParams", "TileBox"), 38: ("SandCheepParams", "SandCheepSensor"), 39: ("IceSnifitParams", "TileBox"),
    41: ("GlurpParams", "GlurpSensor"), 43: ("GunnerGuyParams", "GunnerGuySensor"), 44: ("MagikoopaParams", "MagikoopaSensor"),
    45: ("BooParams", "BooSensor"), 51: ("WanderParams", "TileBox"),
}
NOTHING = 46  # this behavior reads neither
# Pestnut and Laser Snifit load HuntParams.chase with enemy_load_wander: its speeds are u16
WIDE_CHASE = 26, 28
# What follows the structure in some records. Nothing reads it, it only looks like this
REST = {"VirusParams": "FlyParams", "BlooperParams": "DiveParams", "BooParams": "SpinyParams", "VirusSensor": "TileReach",
        "ParatroopeaSensor": "TileBox", "TileBox": "TileBox"}
# The groups of values in WanderParams and the like: enum WanderGroup, name, format
GROUPS = [(1, "wait", "4H"), (2, "speed", "4H"), (4, "animSpeed", "4b"), (8, "jumpSpeed", "4H"), (0x10, "jumpGravity", "4H"),
          (0x20, "length", "2b"), (0x40, "stepChance", "2b")]
WANDERS = {"WanderParams": "4H", "JumpWanderParams": "4H", "PackedWanderParams": "4b"}  # and the format of their speeds
DIRECTIVES = {"B": ".byte", "b": ".byte", "H": ".2byte", "h": ".2byte"}

Item = namedtuple("Item", "offset format name")  # format: as struct.unpack takes it, without the order of bytes


def size_of(item):
    return struct.calcsize("<" + item.format)


def code_of(t):
    return {(1, False): "B", (1, True): "b", (2, False): "H", (2, True): "h"}[t.target.size, t.target.signed]


def items(t, data, start=0, prefix="", wide=()):
    """The values of a structure in the record: its own fields, and the groups of a wander record in it, which can be fewer or
    more than the structure has."""
    found, groups, fields = [], [], t.target.fields
    for name, ft, at, _ in fields:
        at, u, full = start + at // 8, ft.target, prefix + name
        if at >= len(data) or "filler" in name:
            continue
        if ft.name in WANDERS or u.name in WANDERS:
            groups += wander(data, at, full + ".", "4H" if name in wide else WANDERS[ft.name or u.name])
        elif u.kind == "struct" and len({code_of(f[1]) for f in u.fields if f[1].target.kind == "int"}) == 1 and not any(
                f[1].target.kind == "array" for f in u.fields):  # a box: one line
            found.append(Item(at, f"{len(u.fields)}{code_of(u.fields[0][1])}", f"{full}: {', '.join(f[0] for f in u.fields)}"))
        elif u.kind == "struct":
            found += items(ft, data, at, full + ".")
        elif u.kind == "array" and u.of.target.kind in ("struct", "array"):  # the last field, as many as there are
            inner = u.of.target
            count, code = (inner.count, code_of(inner.of)) if inner.kind == "array" else (len(inner.fields), code_of(inner.fields[0][1]))
            names = "x, y" if inner.kind == "array" else ", ".join(f[0] for f in inner.fields)
            places = range(at, len(data), struct.calcsize(f"<{count}{code}"))
            found += [Item(a, f"{count}{code}", f"{full}[{i}]: {names}") for i, a in enumerate(places)]
        elif u.kind == "array":
            found.append(Item(at, f"{u.count}{code_of(u.of)}", full))
        else:
            found.append(Item(at, "1" + code_of(ft), full))
    if t.name in WANDERS or t.target.name in WANDERS:
        return wander(data, start, prefix, WANDERS[t.name or t.target.name])
    if groups:  # where the values of a group are fields of their own as well, they go by these
        taken = {i for item in found for i in range(item.offset, item.offset + size_of(item))}
        found += [item for item in groups if not taken & set(range(item.offset, item.offset + size_of(item)))]
    return sorted(found)


def wander(data, at, prefix, speeds):
    """The groups that the first word says are there."""
    mask, found = int.from_bytes(data[at:at + 2], "little"), [Item(at, "1H", prefix + "groups")]
    at += 2
    for bit, name, form in GROUPS:
        if mask & bit and at < len(data):
            found.append(Item(at, speeds if name == "speed" else form, prefix + name))
            at += size_of(found[-1])
    return found


def lines(types, name, data, behavior):
    """A record as the structure `name`, a line for each field."""
    t, pos = types[name], 0
    parts = [(t, 0, "")]
    size = max((at + bits) // 8 for _, _, at, bits in t.target.fields)  # without what the compiler adds to align the next one
    rest = types.get(REST.get(name))
    flexible = name in ("PathSensor", "SharpeaSensor", "LakipeaSensor")  # ends with any number of boxes or points
    if rest and not flexible:
        parts += [(rest, start, "not read: ") for start in range(size, len(data) - 3, rest.size)][:2 if rest.size < 8 else 1]
    for t, start, note in parts:
        end = len(data) if flexible or len(parts) > 1 and start else min(len(data), size)
        for item in items(t, data[:end], start, "", ("chase",) if behavior in WIDE_CHASE else ()) if t.target.fields[0][0] != "left" \
                else [Item(start, f"4{code_of(t.target.fields[0][1])}", ("" if note else "home: ") + "left, top, right, bottom")]:
            if item.offset >= end:
                break
            if item.offset > pos:
                yield unknown(data[pos:item.offset])
            if item.offset < pos:
                raise ValueError(f"{name}: {item.name} overlaps what is before it")
            have = (end - item.offset) // struct.calcsize("<" + item.format[-1])
            count = min(int(item.format[:-1]), have)
            numbers = struct.unpack_from(f"<{count}{item.format[-1]}", data, item.offset)
            text = ", ".join(groups_text(n) if item.name.lower().endswith("groups") else str(n) for n in numbers)
            yield line(f"{DIRECTIVES[item.format[-1]]} {text}", note + item.name + " ..." * (count < int(item.format[:-1])))
            pos = item.offset + struct.calcsize(f"<{count}{item.format[-1]}")
    if pos < len(data):
        yield unknown(data[pos:])


def line(text, comment):
    return f"\t{text:<46} @ {comment}\n"


def unknown(data):
    return line(f".byte {', '.join(map(str, data))}", "unknown")


def groups_text(number):
    """enum WanderGroup; the upper four bits are a number of their own, Enemy.spiked."""
    spiked = number >> 12
    return " | ".join([constants.name(number & 0xFFF, "WanderGroup*|+")] + [f"{spiked} << 12"] * bool(spiked))


def definitions():
    """The names in the groups."""
    names = {n: text for n, text in constants.group("WanderGroup").items() if n < 0x1000}
    return "".join(f"\t.set {text}, 0x{n:X}\n" for n, text in sorted(names.items()))


class Records:
    """Which records the scripts use, and for what. uses: (behavior, parameters, sensor, script) with the addresses."""

    def __init__(self, types, uses, behaviors):
        self.types, self.behaviors, self.users = types, behaviors, {}
        for behavior, *records, script in uses:
            for which, address in enumerate(records):
                self.users.setdefault((address, which), []).append((behavior, script))

    def lines(self, address, data):
        """What a record is and who uses it, and its values."""
        both = [which for which in (0, 1) if (address, which) in self.users]
        if len(both) != 1:
            return [f"\t@ {'Parameters as well as a sensor' if both else 'No script uses it'}\n"], [unknown(data)]
        users = self.users[address, both[0]]
        counts = Counter(behavior for behavior, _ in users)
        behavior = next((b for b, _ in counts.most_common() if b in STRUCTS), NOTHING)
        name = STRUCTS[behavior][both[0]] if behavior != NOTHING else "TileBox"
        who = ", ".join(f"{b} {self.behaviors[b]}" + f" x{n}" * (both[0] == 0 and n > 1) for b, n in sorted(counts.items()))
        others = [f", which {b} reads as {STRUCTS[b][both[0]]}" for b in counts if STRUCTS.get(b, (name, name))[both[0]] != name]
        scripts = list(dict.fromkeys(script for _, script in users))
        where = f"; {', '.join(scripts[:3])}{' ...' * (len(scripts) > 3)}" if both[0] else ""
        what = "Home" if name == "TileBox" else name
        head = f"\t@ {('Parameters', 'Sensor')[both[0]]} of {who}: {what}{''.join(others)}{where}\n"
        return [head], list(lines(self.types, name, data, behavior))
