#!/usr/bin/env python3
"""The scripts of the game as files to read and change (data/**/*.script), and back.

    python3 tools/scripts.py field data/scripts/NAME.script build/data/scripts/NAME.s

A script is a list of commands (include/script/script_commands.h has their names) with their arguments:

    gStardustFieldsScript:
        set_var $12, BINOP_NONE, 1, 0
        branch_if CMP_EQ, $FIELD_VAR_LEAD_HERO, PARTY_MARIO, true, gStardustFieldsScript_2

`$12` is variable 12: most arguments can be a number or a variable. A name is the address of another script or a text, or
it stands for a number: MEANINGS says which enum or #defines of the C an argument has its names from, VARIABLES the same for
the variables. All of them can be written as numbers, too. `$447` is a flag or variable of the game without a name, number
447 - 61 (include/struct/game_vars.h), `$8191` no variable at all: the result is thrown away.

In the ROM the arguments have as many bits as the tables of the command set say (gScriptArgWidths ...), and what is left of
the last byte is skipped: where the original has something in these bits, `!` and their value follow.

A long file is a list of shorter ones, `include field/stardust_fields.field.script` (tools/parts.py)."""
import functools
import itertools
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import constants  # noqa: E402
import parts  # noqa: E402

ROM_START = 0x08000000
LANGUAGES = {"field": ("FieldScriptCommand", "FIELD_CMD_"), "battle": ("BattleScriptCommand", "BATTLE_CMD_"),
             "menu": ("MenuScriptCommand", "MENU_CMD_")}
TABLES = "gScriptHasExtraArg", "gScriptArgCounts", "gScriptArgWidths", "gScriptArgSigned", "gScriptFirstArgs"
EXTRA_BITS = 13  # the number of the variable that a command with an extra argument sets
ADDRESS = 0x80   # the width of an argument that is an address

# The names of the variables up to VAR_GAME_LAST; the flags and variables of the game follow behind it
VARIABLES = {"field": ["FieldVar", "VAR_TEXT_NUMBER"], "battle": ["BattleVar", "VAR_TEXT_NUMBER"],
             "menu": ["MenuVar", "VAR_TEXT_NUMBER"]}

# What the variables hold where a command compares them with a number
VARIABLE_MEANINGS = {"BATTLE_VAR_FLAGS": "BattleEvent*", "FIELD_VAR_LEAD_HERO": "PartyBro"}

# What the arguments of the commands mean, as tools/constants.py reads it, in the order they are written; `-` is a plain
# number, `=` what the variable in front of it holds. An entry with the name of the first argument goes for the command
# with that argument.
MEANINGS = {
    "all": {
        "start_script": "ScriptStart*",
        "move_in_direction": "Dir8/Offset, -, Bool, MoveKind",
        "show_emote": "-, EmoteKind, Bool, -, -, EMOTE_USUAL_TIME",
        "wait_emote": "SCRIPT_ANY_OBJECT",
        "music": "MusicCmd",
        "music MUSIC_PLAY": "MusicCmd, -, Song",
        "music MUSIC_PLAY_FULL": "MusicCmd, -, Song",
        "music MUSIC_END": "MusicCmd, MusicEnd",
        "music_with_volume": "MusicVolumeCmd",
        "music_with_volume MUSIC_VOLUME_PLAY": "MusicVolumeCmd, -, Song",
        "sound": "SoundCmd, SoundEffect",
        "sound SOUND_STOP": "SoundCmd, ALL_SOUNDS/SoundEffect",
        "screen_timer": "ScreenTimerCmd",
        "set_var_timer": "-, TimerVar",
        "change_bro_stats": "PartyBro, ChangedStat, ChangeSign",
        "set_var_bro_stat": "-, PartyBro, BroStatVar",
        "change_goods": f"-, GoodsChange, {constants.THING}, ChangeSign",
        "set_var_goods": f"-, PARTY_COINS/{constants.THING}",
        "set_var": "-, BinaryOp",
        "press_keys": "PressKeys, Key*",
        "block_keys": "Key*",
        "set_key_sounds": "Key*",
        "branch_if_keys": "KeyTest, KeyMatch, Key*",
        "branch_if_keys_fired": "KeyFiredTest, KeyMatch, Key*",
        "branch_if": "CompareOp, -, =, Bool",
        "loop_next": "LoopStep|LoopEnd, CompareOp",
        "case": "CompareOp",
        "system": "SystemCmd",
        "branch_or_call": "BranchKind",
        "play_anim": "-, Bool",
        "wait_script": "Bool",
        "text_pause": "TextPause",
        "start_shake": "Bool",
        "rumble": "-, -, -, Bool",
        "other_play_anim": "-, -, Bool",
        "other_show_anim": "-, -, -, Bool",
        "pause_script": "PauseCmd",
    },
    "field": {
        "start_thread": "ScriptPlace",
        "stop_thread": "ScriptPlace",
        "branch_if_thread_runs": "ScriptPlace",
        "set_var_thread_runs": "-, ScriptPlace",
        "start_watch": "-, -, ScriptPlace, Bool",
        "show_anim": "SAME_ANIM, -, Bool",
        "fade": "ScreenFade",
        "control_fade": "FadeControl",
        "set_object_flag": "ObjectFlag, Bool",
        "set_object_flag OBJECT_FLAG_DEPTH": "ObjectFlag, ObjectDepth",
        "set_object_flag OBJECT_FLAG_SPRITE_MODE": "ObjectFlag, ObjMode",
        "set_object_value": "ObjectValue",
        "set_object_value OBJECT_COLLISION": "ObjectValue, Bool, ObjectCollision*",
        "set_object_value OBJECT_SPEED": "ObjectValue, Bool, ARG_FRACTION*|+",
        "set_object_value OBJECT_TRIGGER": "ObjectValue, ObjTrigger",
        "entry_set_flag": "-, EntryFlag, Bool",
        "entry_set_value": "EntryValue, ENTRY_LEADER",
        "entry_set_value ENTRY_WALK_SPEED": "EntryValue, ENTRY_LEADER, ARG_FRACTION*|+",
        "entry_set_value ENTRY_SPRITE_MODE": "EntryValue, -, ObjMode",
        "entry_set_value ENTRY_TRIGGER": "EntryValue, -, ObjTrigger",
        "set_palette_slot": "ENTRY_OWN",
        "flip_object": "ENTRY_OWN, Bool",
        "swing_to_point": "-, SwingAxis",
        "swing_to_entry": "-, SwingAxis",
        "turn_object": "TurnObject",
        "turn_object TURN_TO_DIRECTION": "TurnObject, Dir8",
        "control_tweens": "TweenControl",
        "set_state": "ObjState",
        "entry_set_state": "-, ObjState",
        "set_leader": "NO_LEADER/PartyBro, Bool",
        "set_camera_target": "CAMERA_TARGET_LEAD, Bool",
        "control_palette_anim": "PaletteAnimControl",
        "entry_control_palette_anim": "-, PaletteAnimControl",
        "branch_if_entry": "-, EntryQuestion<<1|Bool",
        "set_path_point": "-, -, -, -, PATH_KEEP_Z",
        "set_behavior_value": "-, BehaviorValue",
        "set_behavior_values": "-, BehaviorValues",
        "set_move_points": "-, MovePoint*",
        "change_room": "-, RoomEntrance*, Dir8, -, -, -, EnterMusic/Song",
        "change_room_cells": "-, RoomEntrance*, Dir8, -, -, -, EnterMusic/Song",
        "start_battle": "-, SCRIPT_OWN_OBJECT, BattleStart, -, Song, AfterBattle*",
        "start_minigame": "Minigame",
        "open_menu": "SCRIPT_SAVE_MENU",
        "bros_formation": "Formation",
        "branch_if_bros": "BrosQuestion",
        "room_display": "RoomDisplay",
        "set_enemy_defeated": "ALL_AREAS, -, Bool",
        "control_pair": "PairControl/PairMove",
        "set_pair_move": "PairMove",
        "set_var_room_value": "-, RoomValue",
        "set_var_object_property": "-, ObjectProperty",
        "move_object": "Bool, MoveKind<<1|FROM_HERE*",
        "place_at_point": "Bool, -, -, -, -, Bool, Bool",
        "jump": "JumpCmd",
        "show_sprite_anim": "-, -, -, Bool",
        "play_sprite_anim": "-, -, Bool",
        "play_anim_then_idle": "-, Bool",
        "play_sprite_anim_then_idle": "-, -, Bool",
        "entry_play_sprite_anim": "-, -, -, Bool",
        "entry_play_sprite_anim_then_idle": "-, -, -, Bool",
        "entry_show_sprite_anim": "-, -, -, -, Bool",
        "fade_palettes": "FadePalettes*",
        "fade_palettes_to_color": "Bool",
        "set_object_or_room_flag": "-, ObjectOrRoomFlag, Bool",
        "set_party_sprite": "PartyBro, -, -, -, Bool, Bool",
        "select_button": "PartyBro",
        "scroll_camera": "Bool, ScrollMode<<1|FROM_HERE*",
        "scroll_to_leader": "Bool",
        "start_motion": "-, MoveKind<<1|IN_TILES*",
        "branch_if_jumping": "Bool",
        "branch_if_entry_jumping": "-, Bool",
        "branch_if_inventory_empty": "Bool",
        "set_wander_area": "IN_TILES*|WANDER_FROM_HERE*",
        "set_wander_lengths": "IN_TILES*|+",
        "set_move_stops": "Bool, Bool",
        "open_shop": "Bool",
        "end_game": "GameEnd",
        "block_keys": "Key*, KeyBlockScope",
        "allow_switch": "Bool",
        "allow_second_event": "Bool",
        "control_spin": "SpinControl",
        "force_icons": "IconsForce",
        "end_pair_move": "Bool",
        "end_pair_move_unstuck": "Bool",
        "use_up_block": "BlockUse",
        "set_map_change_flag": "-, Bool",
    },
    "battle": {
        "show_anim": "ACTION_KEEP, -, Bool",
        "control_fade": "BattleFadeControl",
        "own_set_flag": "SlotFlag<<1|Bool",
        "slot_set_flag": "SlotFlag<<1|Bool",
        "own_set_value": "SlotValue",
        "own_set_value SLOT_WALK_SPEED": "SlotValue, ARG_FRACTION*|+",
        "own_set_value SLOT_ANIM_SPEED": "SlotValue, ARG_FRACTION*|+",
        "slot_set_value": "-, SlotValue",
        "own_set_position": "SlotPos*",
        "own_hold_sprite": "HoldSprite",
        "slot_hold_sprite": "HoldSprite",
        "slot_load_palette": "SCRIPT_OWN_OBJECT",
        "slot_set_hit_flags": "SCRIPT_OWN_OBJECT, SlotHitFlag<<1|Bool",
        "slot_change_hp": "-, SlotHpChange",
        "wait_battle": "WaitBattle",
        "event": "BattleEventCmd, BattleEvent*",
        "event EVENT_HINT": "BattleEventCmd",
        "set_var_slot_value": "-, -, SlotField",
        "set_var_battle_value": "-, BattleSource",
        "set_var_slot_by_hp": "-, SlotByHp",
        "set_var_slot_place": "-, SlotPlaceVar",
        "slot_set_stat": "-, -, SlotField",
        "slot_effect_or_join": "-, SlotExtra",
        "slot_scale_stat": "-, ScaleStat",
        "slot_remove": "SlotRemove",
        "own_attack": "TARGET_RANDOM_BRO, -, StartAttack*, KEEP_VAR, KEEP_VAR, KEEP_VAR, Bool",
        "slot_attack": "-, TARGET_RANDOM_BRO, -, StartAttack*, KEEP_VAR, KEEP_VAR, KEEP_VAR, Bool",
        "own_set_hit_status": "BattleStatus*",
        "slot_set_hit_status": "-, BattleStatus*",
        "display": "BattleDisplay, Bool",
        "block_all_keys": "Key*",
        "place_part": "PlacePart",
        "place_part PART_PUT_IN_SLOT": "PlacePart, EnemyId, -, Bool",
        "place_part PART_DO_NOTHING": "PlacePart, EnemyId",
        "place_part PART_LOAD_GRAPHICS": "PlacePart, -, EnemyId",
        "load_or_swap_parts": "LoadOrSwap",
        "load_or_swap_parts CHANGE_SETUP": "LoadOrSwap, -, EnemyId",
        "scroll_in_direction": "Dir8, -, -, Bool",
        "turn": "TurnCmd",
        "own_play_sprite_anim": "-, -, Bool",
        "own_show_sprite_anim": "-, -, -, Bool",
        "slot_play_sprite_anim": "-, -, -, Bool",
        "slot_show_sprite_anim": "-, -, -, -, Bool",
        "own_move": "Bool, MoveKind<<1|FROM_HERE*",
        "slot_set_home": "HomeCmd",
        "slot_set_targetable": "Bool",
        "branch_if_own_still": "Bool",
        "branch_if_hit": "-, Bool",
        "branch_if_thread_busy": "-, -, Bool",
        "pause_battle": "PauseCmd",
        "battle_return": "Bool",
        "open_menu_or_fade": "MenuOrFade",
        "count_beaten_or_wait": "CountOrWait",
        "own_wait_attack": "WaitAttack",
    },
    "menu": {
        "own_set_shown": "MenuSpriteShow",
        "own_set_value": "MenuSpriteValue",
        "slot_set_value": "-, MenuSpriteValue",
        "own_move": "Bool, MenuTweenMode<<1|FROM_HERE*",
        "show_anim": "-, -, Bool",
        "own_show_sprite_anim": "-, -, -, Bool",
        "show_cursor": "Bool",
    },
}


class Language:
    """A set of commands: their names and the widths of their arguments, as the game's tables have them."""

    def __init__(self, name, rom, symbols):
        self.index = list(LANGUAGES).index(name)
        enum, prefix = LANGUAGES[name]
        shared, own = command_names("ScriptCommand", "CMD_"), command_names(enum, prefix)
        self.names = shared | {number: f"{name}_{n}" if n in shared.values() else n for number, n in own.items()}
        self.numbers = {n: number for number, n in self.names.items()}
        address = {s.name: s.addr for s in symbols.values()}

        def table(name, form):
            start, = struct.unpack_from("<I", rom, address[name] - ROM_START + self.index * 4)
            return struct.unpack_from(form, rom, start - ROM_START)

        self.meanings = {command: [None if m == "-" else m for m in text.split(", ")]
                         for command, text in (MEANINGS["all"] | MEANINGS[name]).items()}
        self.variables = {number: text for group in VARIABLES[name] for number, text in constants.group(group).items()}
        behind, = constants.group("VAR_GAME_LAST")
        self.variables |= {behind + 1 + number: text for group in ("GameFlag", "GameVar")
                           for number, text in constants.group(group).items()}
        self.variable_numbers = {text: number for number, text in self.variables.items()}
        has_extra, counts, widths, signed, first = TABLES
        self.first = table(first, "<192H")
        self.count, self.has_extra = table(counts, "192B"), table(has_extra, "192B")
        self.widths, self.signed = table(widths, "1072B"), table(signed, "1072B")

    @functools.lru_cache(None)
    def arguments(self, command):
        """(width, signed) of each argument"""
        first = self.first[command]
        return [(self.widths[i], self.signed[i] == 1) for i in range(first, first + self.count[command])]

    def meanings_of(self, command, words):
        """What each argument of a command means (None: a plain number) whose arguments are written like this."""
        name, first = self.names[command], words[0] if words else ""
        meanings = self.meanings.get(name, [None])
        if meanings[0] and first[0] != "$":
            first = constants.name(constants.value(first, meanings[0]), meanings[0])
            meanings = self.meanings.get(f"{name} {first}", meanings)
        if "=" in meanings:
            variables = [self.variable_name(self.variable_number(w))[1:] if w[0] == "$" else None for w in words]
            meanings = [VARIABLE_MEANINGS.get(variables[i - 1]) if meaning == "=" else meaning
                        for i, meaning in enumerate(meanings[:len(words)])]
        return itertools.chain(meanings, itertools.repeat(None))

    def variable_name(self, number):
        return f"${self.variables.get(number, number)}"

    def variable_number(self, word):
        """The number of the variable `$NAME` or `$12`."""
        return self.variable_numbers[word[1:]] if word[1:] in self.variable_numbers else int(word[1:])


def command_names(enum, prefix):
    with open(os.path.join(ROOT, "include/script/script_commands.h")) as f:
        text = re.sub(r"/\*.*?\*/", "", f.read(), flags=re.S)
    names, number = {}, 0
    for name, value in re.findall(r"(\w+)(?:\s*=\s*(\w+))?", re.search(r"enum " + enum + r"\s*\{(.*?)\}", text, re.S)[1]):
        number = int(value, 0) if value else number
        names[number] = name.removeprefix(prefix).lower()
        number += 1
    return names


class Command:
    """One command at `start`: `arguments` has (kind, value) with the kinds number, variable and address."""
    __slots__ = ("start", "end", "number", "arguments", "unused")


def decode(language, data, start, base):
    """The command at the address start, or None if there is none. data begins at the address base."""
    pos, bits = start - base, 8

    def read(count):
        nonlocal pos, bits
        value = 0
        while count:
            part = min(count, bits)
            bits -= part
            value = value << part | data[pos] >> bits & (1 << part) - 1
            count -= part
            if not bits:
                pos, bits = pos + 1, 8
        return value

    def skip_rest():
        command.unused.append(read(bits) if bits != 8 else None)

    command = Command()
    command.start, command.number, command.arguments, command.unused = start, read(8), [], []
    if command.number not in language.names:
        return None
    widths = language.arguments(command.number)
    variables = read(len(widths))
    if language.has_extra[command.number]:
        command.arguments.append(("variable", read(EXTRA_BITS)))
    for i, (width, signed) in enumerate(widths):
        if width & ADDRESS:
            skip_rest()
            command.arguments.append(("address", int.from_bytes(data[pos:pos + 4], "little")))
            pos += 4
        else:
            value = read(width)
            if variables >> i & 1:
                command.arguments.append(("variable", value))
            else:
                command.arguments.append(("number", value - (1 << width) if signed and value >> width - 1 else value))
    skip_rest()
    command.end = pos + base
    return command


def write(language, command, name_of):
    """The line of a command; name_of(address) gives the name of an address."""
    plain = {"number": str, "variable": language.variable_name, "address": name_of}
    words = [plain[kind](value) for kind, value in command.arguments]
    meanings = language.meanings_of(command.number, words)
    words = [constants.name(value, meaning) if kind == "number" else word
             for (kind, value), word, meaning in zip(command.arguments, words, meanings)]
    unused = [u for u in command.unused if u is not None]
    return (f"\t{language.names[command.number]} {', '.join(words)}".rstrip()
            + (f" !{' '.join(map(str, unused))}" if any(unused) else ""))


def encode(language, line):
    """The assembly for the line of a command."""
    line, _, unused = line.partition("!")
    unused = [int(u) for u in unused.split()]
    name, _, words = line.strip().partition(" ")
    words = [w.strip() for w in words.split(",")] if words else []
    number = language.numbers[name]
    widths = language.arguments(number)
    extra = language.has_extra[number]
    if len(words) != len(widths) + (1 if extra else 0):
        raise ValueError(f"{len(widths)} arguments expected")
    meanings = language.meanings_of(number, words)
    out, bits = [str(number)], ""

    def put(value, width):
        nonlocal bits
        if not -(1 << width) <= value < 1 << width:
            raise ValueError(f"{value} has more than {width} bits")
        bits += format(value & (1 << width) - 1, f"0{width}b") if width else ""

    def fill():
        nonlocal bits
        if len(bits) % 8:
            put(unused.pop(0) if unused else 0, 8 - len(bits) % 8)
        out.extend(str(int(bits[i:i + 8], 2)) for i in range(0, len(bits), 8))
        bits = ""

    put(sum(1 << i for i, w in enumerate(words[1 if extra else 0:]) if w[0] == "$"), len(widths))
    if extra:
        put(language.variable_number(words.pop(0)), EXTRA_BITS)
        next(meanings)
    lines = []
    for word, (width, _), meaning in zip(words, widths, meanings):
        if width & ADDRESS:
            fill()
            lines += ["\t.byte " + ",".join(out)] if out else []
            lines.append(f"\t.4byte {word}")
            out = []
        else:
            put(language.variable_number(word) if word[0] == "$" else constants.value(word, meaning), width)
    fill()
    return "\n".join(lines + (["\t.byte " + ",".join(out)] if out else [])) + "\n"


def assemble(name, section, source, out):
    from symbols import load_symbols
    with open(os.path.join(ROOT, "baserom.gba"), "rb") as f:
        language = Language(name, f.read(), load_symbols(os.path.join(ROOT, "config/symbols.txt")))
    with open(out, "w") as o:
        o.write(f"\t.section {section}\n")
        for part in parts.included(source):
            with open(part) as f:
                for number, line in enumerate(f, 1):
                    line = line.split("#")[0].rstrip()
                    try:
                        if line.endswith(":"):
                            o.write(f"\t.global {line[:-1]}\n{line}\n")
                        elif line:
                            o.write(encode(language, line))
                    except (KeyError, ValueError) as e:
                        sys.exit(f"{part}:{number}: {line.strip()}: {e}")


if __name__ == "__main__":
    assemble(*sys.argv[1:])
