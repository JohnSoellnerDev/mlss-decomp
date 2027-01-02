"""The songs of Mario Bros. as the assembly that Nintendo's sound driver had them in (used by tools/extract.py).

    .byte KEYSH, 0
    .byte TEMPO, 150/2
    .byte VOICE, 17
    .byte N24, Cn3, v100        @ a note of 24 ticks, its key and velocity
    .byte W24                   @ the time until the next command
    .byte     En3               @ the last command from VOICE on again, with another argument
    .byte FINE

The names are those of the SDK (MPlayDef.s); definitions() has them for an include file. src/mario_bros/m4a_1.s and m4a.c
have the commands (ply_...)."""
import struct

CLOCKS = [*range(25), 28, 30, 32, 36, 40, 42, 44, 48, 52, 54, 56, 60, 64, 66, 68, 72, 76, 78, 80, 84, 88, 90, 92, 96]  # gClockTable
KEYS = "Cn", "Cs", "Dn", "Ds", "En", "Fn", "Fs", "Gn", "Gs", "An", "As", "Bn"
WAIT, FIRST_COMMAND, EOT, TIE = 0x80, 0xB1, 0xCE, 0xCF   # the first wait, the first of COMMANDS, and then the notes
REPEATABLE = 0xBD      # from here on a command can be repeated
NAMED = 0x80           # a command; what is below is an argument
MIDDLE = 0x40          # of the values that go both ways
MODULATIONS = "mod_vib", "mod_tre", "mod_pan"
MEMORY_OPERATIONS = ("mem_set", "mem_add", "mem_sub", "mem_mem_set", "mem_mem_add", "mem_mem_sub", "mem_beq", "mem_bne", "mem_bhi",
                     "mem_bhs", "mem_bls", "mem_blo", "mem_mem_beq", "mem_mem_bne", "mem_mem_bhi", "mem_mem_bhs", "mem_mem_bls", "mem_mem_blo")
JUMPS_FROM = 6         # the operations that compare and have an address
# number -> name and arguments: n a number, t a tempo, v a value from -64 to 63, m a modulation, o an operation on memory,
# a an address, e a command of XCMD
COMMANDS = {0xB1: ("FINE", ""), 0xB2: ("GOTO", "a"), 0xB3: ("PATT", "a"), 0xB4: ("PEND", ""), 0xB5: ("REPT", "na"),
            0xB9: ("MEMACC", "onn"), 0xBA: ("PRIO", "n"), 0xBB: ("TEMPO", "t"), 0xBC: ("KEYSH", "n"), 0xBD: ("VOICE", "n"),
            0xBE: ("VOL", "n"), 0xBF: ("PAN", "v"), 0xC0: ("BEND", "v"), 0xC1: ("BENDR", "n"), 0xC2: ("LFOS", "n"),
            0xC3: ("LFODL", "n"), 0xC4: ("MOD", "n"), 0xC5: ("MODT", "m"), 0xC8: ("TUNE", "v"), 0xCC: ("PORT", "nn"),
            0xCD: ("XCMD", "en")}
EXTENDED = {1: ("xWAVE", "a"), 2: ("xTYPE", "n"), 4: ("xATTA", "n"), 5: ("xDECA", "n"), 6: ("xSUST", "n"), 7: ("xRELE", "n"),
            8: ("xIECV", "n"), 9: ("xIECL", "n"), 10: ("xLENG", "n"), 11: ("xSWEE", "n")}
LAST = "FINE", "GOTO"


def key_name(key):
    octave = key // 12 - 2
    return f"{KEYS[key % 12]}{f'M{-octave}' if octave < 0 else octave}"


def argument(kind, value):
    if kind == "t":
        return f"{2 * value}/2"
    if kind == "v":
        return f"c_v{value - MIDDLE:+d}"
    if kind == "m" and value < len(MODULATIONS):
        return MODULATIONS[value]
    if kind == "o" and value < len(MEMORY_OPERATIONS):
        return MEMORY_OPERATIONS[value]
    return str(value)


class Command:
    """A command: what goes behind .byte, the place of the address that follows it or None, and where it ends."""

    def __init__(self, text, address, end):
        self.text, self.address, self.end = text, address, end


def commands(data):
    """The commands in the tracks of a song, and zeros that only fill up the last word. An argument where a command should
    be means that the last command (from VOICE on) is executed again."""
    pos, last, played = 0, None, True
    while pos < len(data):
        if not played and len(data) - pos < 4 and not any(data[pos:]):
            return
        number, repeated = data[pos], data[pos] < NAMED
        if repeated:
            number = last
        else:
            pos += 1
            last = number if number >= REPEATABLE else last
        words, address = [], None
        if number is None or FIRST_COMMAND <= number < EOT and number not in COMMANDS:
            raise ValueError(f"{pos:X}: no command of a song")
        if number < FIRST_COMMAND:
            name = f"W{CLOCKS[number - WAIT]:02}"
        elif number >= EOT:  # up to three arguments: key, velocity and what the length has on top; EOT only has a key
            name = {EOT: "EOT", TIE: "TIE"}.get(number) or f"N{CLOCKS[number - TIE]:02}"
            for write in (key_name, "v{:03}".format, "gtp{}".format)[:1 if number == EOT else 3]:
                if pos == len(data) or data[pos] >= NAMED:
                    break
                words.append(write(data[pos]))
                pos += 1
        else:
            name, kinds = COMMANDS[number]
            if kinds[:1] == "o" and data[pos] >= JUMPS_FROM:
                kinds += "a"
            elif kinds[:1] == "e":
                extended, rest = EXTENDED[data[pos]]
                words.append(extended)
                pos, kinds = pos + 1, rest
            for kind in kinds:
                if kind == "a":
                    address = pos
                    pos += 4
                else:
                    words.append(argument(kind, data[pos]))
                    pos += 1
        text = ", ".join(words if repeated else [name, *words])
        if repeated and number < EOT:  # only a number, unlike a key
            text += f"\t@ {name} again"
        yield Command(text, address, pos)
        played = name not in LAST


def header_line(data):
    """The line for the first word of a song's header."""
    tracks, blocks, priority, reverb = struct.unpack_from("<4B", data)
    return f"\t.byte {tracks}, {blocks}, {priority}, {'reverb_set+' if reverb & NAMED else ''}{reverb % NAMED}\t@ tracks, blocks, priority, reverb\n"


def definitions():
    """The include file with all names."""
    parts = [
        ("The commands of a track", [(name, number) for number, (name, _) in COMMANDS.items()]),
        ("What follows XCMD", [(name, number) for number, (name, _) in EXTENDED.items()]),
        ("Waits, in ticks: a quarter note has 24", [(f"W{clock:02}", WAIT + i) for i, clock in enumerate(CLOCKS)]),
        ("The end of a note of TIE, which has no length, and notes by their length", [("EOT", EOT), ("TIE", TIE)]
         + [(f"N{clock:02}", TIE + i) for i, clock in enumerate(CLOCKS) if i]),
        ("Keys: n natural, s sharp, then the octave, M2 is -2. Cn3 is the middle C", [(key_name(key), key) for key in range(NAMED)]),
        ("Velocities", [(f"v{n:03}", n) for n in range(NAMED)]),
        ("Ticks on top of the length of a note, for the lengths without a command", [(f"gtp{n}", n) for n in range(NAMED)]),
        ("The middle of PAN, BEND and TUNE", [("c_v", MIDDLE)]),
        ("What MODT changes: pitch, volume or pan", list(zip(MODULATIONS, range(len(MODULATIONS))))),
        ("The operations of MEMACC", list(zip(MEMORY_OPERATIONS, range(len(MEMORY_OPERATIONS))))),
        ("In the header: the song sets the reverb", [("reverb_set", NAMED)]),
    ]
    return ("@ The names in the songs of Nintendo's sound driver\n"
            + "".join(f"\n@ {title}\n" + "".join(f"\t.set {name}, 0x{value:02X}\n" for name, value in names) for title, names in parts))
