"""The names of numbers as the C has them, for the scripts (tools/scripts.py) and tables (tools/initializers.py) in data/.

What a number means is said by a string that names an enum or a group of #defines:

    CompareOp           one of an enum
    Key*                flags: some of a group or none, `A_BUTTON | B_BUTTON`
    Goods<<7|+          parts of one number, `GOODS_ITEM << 7 | 3`; + is what has no name
    GearEffect-1        names of other numbers, `GEAR_EFFECT_COUNTER - 1`
    EnterMusic/Song     the first of several that has a name for it; a single constant works as well
    Bool                false and true

A number without a name stays a number. A name is only known where its group is expected."""
import functools
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Where the enums and the #defines are. What one of them refers to has to come before it.
SOURCES = ["include/gba/io_reg.h", "include/struct/dir.h", "include/struct/game_vars.h", "include/struct/sound_ids.h",
           "include/struct/songs.h", "include/struct/goods.h", "include/struct/items.h", "include/struct/enemy_id.h",
           "include/struct/sprite.h", "include/struct/emote.h", "include/struct/field_obj.h", "include/struct/room.h",
           "include/struct/party.h", "include/struct/actor_part.h", "include/struct/part_template.h",
           "include/struct/battle_params.h",
           "include/struct/field_map.h", "include/struct/map_tile.h", "include/struct/enemy_params.h",
           "include/struct/pause_menu.h", "include/struct/rope_jump.h",
           "include/struct/script.h", "include/field/hit_block.h", "include/field/map_data.h", "include/field/obj_defs.h",
           "include/script/battle_slots.h", "include/script/field_inline.h", "include/minigame/minigame_start.h",
           "include/minigame/barrel_game.h", "include/minigame/cart_game.h", "src/minigame/chuckola_bounce.cpp",
           "src/minigame/stache_smash.cpp", "src/script/shared_cmds.cpp", "src/script/field_script.cpp", "src/script/battle_script.cpp",
           "src/script/menu_script.cpp", "include/mario_bros/actor.h", "include/mario_bros/effect.h", "include/mario_bros/freezie.h",
           "include/mario_bros/scene.h", "include/mario_bros/song.h"]
DEFINES = {  # the names of the constants in a group
    "AfterBattle": r"BATTLE_(STAYS_AFTER_\w+|MAY_LOSE)", "AttackFlag": r"ATTACK_(?!OPEN)\w+",
    "BattleEvent": r"BATTLE_EVENT_\w+", "BattleVar": r"BATTLE_VAR_\w+",
    "EnterMusic": r"ENTER_MUSIC_\w+", "FadePalettes": r"FADE_PALETTES_\w+", "FieldVar": r"FIELD_VAR_\w+",
    "GameFlag": r"FLAG_(?!LAST$|\w+_BASE$)\w+",
    "GameVar": r"VAR_(?!\w+_LAST$|TEXT_NUMBER$)\w+", "GearStat": r"GEAR_STAT_\w+", "ItemAmount": r"ITEM_AMOUNT_\w+",
    "ItemPlace": r"ITEM_(IN_\w+|ANYWHERE)", "Key": r"\w+_BUTTON|DPAD_\w+|KEYS_ALL", "LoopEnd": r"LOOP_END_IF_\w+",
    "MapAnimFlag": r"MAP_ANIM_ENTRY_\w+", "MapAnimMode": r"MAP_ANIM_MODE_\w+", "MapBlendMode": r"BLEND_ANIM_(LOOP|PINGPONG)",
    "MapPaletteFlag": r"PALETTE_ANIM_(ON_DEMAND|LAST)", "MapWaveMode": r"WAVE_(HORIZONTAL|VERTICAL)", "MenuVar": r"MENU_VAR_\w+",
    "Offset": r"OFFSET_(HIGHER|LOWER)", "PartDownChance": r"PART_DOWN_\d+", "PartPoisonChance": r"PART_POISON_\d+",
    "PartStatChance": r"PART_STAT_\d+", "PartyBro": r"PARTY_(MARIO|LUIGI)",
    "RoomEntrance": r"ROOM_(WALK_IN|LONE_BRO_STAYS)", "Shadow": r"SHADOW_\w+", "SlotPos": r"SLOT_POS_\w+",
    "StartAttack": r"START_ATTACK_\w+", "Wearer": r"WEARERS?_\w+"}
# A thing to get, as party_give takes it
THING = "/".join(f"GOODS_{kind}<<7|{row}" for kind, row in [
    ("ITEM", "ItemId"), ("BEAN", "BeanId"), ("KEY_ITEM", "KeyItemId"), ("BADGE", "BadgeId"), ("PANTS", "PantsId"),
    ("ACCESSORY", "AccessoryId")]) + "/Goods<<7|+"


@functools.lru_cache(None)
def constants():
    """{enum: {name: number}}, {#define: number} and {any of these names: number}"""
    numbers, enums, defines = {}, {"Bool": {"false": 0, "true": 1}}, {}

    def number(text):
        text = re.sub(r"\b(0x[\dA-Fa-f]+|\d+)[uUlL]+\b", r"\1", text)
        return eval(f"({text})", {"__builtins__": {}}, numbers)

    for source in SOURCES:
        with open(os.path.join(ROOT, source), encoding="utf-8") as f:
            text = re.sub(r"(?s)/\*.*?\*/", "", f.read())
        for define, value, enum, body in re.findall(r"(?m)^#define (\w+)[ \t]+(.+)$|^enum (\w+)\s*\{([^}]*)\}", text):
            if enum:
                last, enums[enum] = -1, {}
                for name, value in re.findall(r"(\w+)\s*(?:=\s*([^,]+))?(?:,|\s*$)", body):
                    last = numbers[name] = enums[enum][name] = number(value) if value else last + 1
            elif re.fullmatch(r"[\w\s()|<+-]+", value):
                try:
                    numbers[define] = defines[define] = number(value)
                except (NameError, SyntaxError, TypeError):
                    pass  # not a number
    return enums, defines, numbers


@functools.lru_cache(None)
def group(name):
    """{number: name} of an enum, a group of #defines or a single constant."""
    enums, defines, numbers = constants()
    names = enums.get(name) or {n: number for n, number in (defines if name in DEFINES else numbers).items()
                                if re.fullmatch(DEFINES.get(name, name), n)}
    if not names:
        raise KeyError(f"tools/constants.py: {name} is in none of the sources")
    found = {}
    for n, number in names.items():
        found.setdefault(number, n)
    return found


@functools.lru_cache(None)
def parts(meaning):
    """The alternatives of a meaning, each a list of its parts: ({number: text}, whether they are flags), or None for the +."""
    def part(text):
        if text == "+":
            return None
        name, flags, sign, count = re.fullmatch(r"(\w+)(\*?)(?:(<<|-)(\d+))?", text).groups()
        change = {"<<": lambda n: n << int(count), "-": lambda n: n - int(count), None: lambda n: n}[sign]
        return {change(n): f"{t} {sign} {count}" if sign else t for n, t in group(name).items()}, bool(flags)

    return [[part(p) for p in alternative.split("|")] for alternative in meaning.split("/")]


def combine(number, alternative):
    """The text of a number out of the parts of an alternative, or None."""
    if len(alternative) == 1 and number in alternative[0][0]:
        return alternative[0][0][number]
    words = []
    for names, flags in filter(None, alternative):
        mask = functools.reduce(int.__or__, names)
        mine = number & mask
        if number < 0 or len(alternative) == 1 and not flags:
            return None
        if mine in names and (mine or not flags):
            words.append(names[mine])
        elif flags:
            found = [n for n in names if n & mine == n and n & n - 1 == 0 and n]
            if sum(found) != mine:
                return None
            words += [names[n] for n in found]
        elif mine or len(names) == 1:  # a single constant has to be there
            return None
        number &= ~mask
    if not words or number and None not in alternative:
        return None
    # what is left of a number with a kind belongs to the kind, even if it is 0
    return " | ".join(words + [str(number)] * (number != 0 or alternative[-1] is None and not alternative[0][1]))


def names(meanings):
    """{name: number} of all the constants that these meanings can write."""
    groups = {g for meaning in meanings for g in re.findall(r"[A-Za-z_]\w*", meaning)}
    return {text: number for g in groups for number, text in group(g).items()}


def name(number, meaning):
    """The text of a number: names where there are some."""
    return next(filter(None, (combine(number, a) for a in parts(meaning))), str(number)) if meaning else str(number)


def value(text, meaning):
    """The number that the text stands for, a number or names as name() writes them."""
    known = {t.replace(" ", ""): n for a in parts(meaning) for p in a if p for n, t in p[0].items()} if meaning else {}
    number = 0
    for word in text.replace(" ", "").split("|"):
        if word not in known and not re.fullmatch(r"-?(0[xX][\dA-Fa-f]+|\d+)", word):
            raise ValueError(f"{word} is neither a number nor a name that can be here")
        number |= known[word] if word in known else int(word, 0)
    return number
