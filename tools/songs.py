#!/usr/bin/env python3
"""The songs of the main game as scores to read and change (data/sound/songs/*.song.txt), and back.

    python3 tools/songs.py encode data/sound/songs/NAME.song.txt build/assets/sound/songs/NAME.song
    python3 tools/songs.py to-midi data/sound/songs/NAME.song.txt NAME.mid     or --all FOLDER
    python3 tools/songs.py to-wav data/sound/songs/NAME.song.txt NAME.wav      or --all FOLDER

A song lists the tracks it uses, then has the commands of each (src/sound/sound_driver.c plays them):

    tracks 0, 8

    track0:                     @ sample
        tempo 120
        program 12
    track0_loop:
        note C4, 24
        wait 24
        jump track0_loop

Tracks 0-7 play samples, 8 and 9 square waves, 10 the wave channel and 11 noise. Times are in ticks, 48 to a quarter note,
and the tempo is in quarter notes a minute; each track has its own.

    note KEY, TICKS             a note and the time until the next command. C4 is key 60, C-1 key 0
    note KEY, TICKS, WAIT       ... and a wait after it. From the first of these on every note of the track needs one
    hold KEY, WAIT              a note that sounds until the next one, which only changes its pitch; WAIT can be missing
    wait TICKS                  the longest is 255
    note_off                    ends the note, unless it is held
    tempo, program, volume      0-255; the programs are the lists of tones in gToneBank
    pan left N, center, right N     0-127
    bend N, bend_range KEYS     -128 to 127 is the range down or up (half of it on the tracks 8-10)
    fine N                      -128 to 127, in 256ths of a key
    jump LABEL
    loop N, COUNT, LABEL        N is the counter, 0-3. As the driver is, it jumps for ever unless COUNT is 0,
    loop_break N, COUNT, LABEL  and this only jumps if COUNT is 0
    pitch_lfo DEPTH, FRAMES, DELAY, pitch_lfo_on, pitch_lfo_off; volume_lfo ... the same
    end                         of the track
    bytes N, ...                what is no command

What follows an `end` or `jump` without a label is never played; the original has some of it.

`to-midi` puts each track on a channel, with the programs above 127 in bank 1. `to-wav` mixes at the rate of the game with
the samples in data/sound/samples (or --samples) and simple versions of the other channels. Both play until every track has
come to its first jump back (at most --max-secs), and leave out the LFOs, which no song of the game uses."""
import argparse
import array
import glob
import itertools
import os
import re
import struct
import sys
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import samples  # noqa: E402

TRACKS = 12
SQUARE_TRACKS, WAVE_TRACK, NOISE_TRACK = (8, 9), 10, 11
CHANNELS = ["sample"] * 8 + ["square wave 1", "square wave 2", "wave channel", "noise"]
KEYS = "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
# number -> name and arguments: u a number, s a signed one, p a pan, a the address of a label
COMMANDS = {0xE0: ("pitch_lfo", "uuu"), 0xE1: ("pitch_lfo_on", ""), 0xE2: ("pitch_lfo_off", ""),
            0xE3: ("volume_lfo", "uuu"), 0xE4: ("volume_lfo_on", ""), 0xE5: ("volume_lfo_off", ""),
            **{0xE8 + n: (f"loop_break {n}", "ua") for n in range(4)}, **{0xEC + n: (f"loop {n}", "ua") for n in range(4)},
            0xF0: ("program", "u"), 0xF1: ("volume", "u"), 0xF2: ("pan", "p"), 0xF3: ("fine", "s"), 0xF4: ("bend_range", "u"),
            0xF5: ("bend", "s"), 0xF6: ("wait", "u"), 0xF7: ("note_off", ""), 0xF8: ("jump", "a"), 0xF9: ("tempo", "u"),
            0xFF: ("end", "")}
NUMBERS = {name: number for number, (name, _) in COMMANDS.items()}
WITH_COUNTER = "loop", "loop_break"
LAST = "end", "jump"   # the next command is not played after these
HOLD = 0               # the length of a note that is held
WITH_WAIT = 0x80       # in the key of a note
CENTER = 0x7F


# ---- the bytes of the ROM and the text

def key_name(key):
    return f"{KEYS[key % 12]}{key // 12 - 1}"


def key_number(text):
    m = re.fullmatch(r"([A-G]#?)(-?\d+)", text)
    key = KEYS.index(m[1]) + 12 * (int(m[2]) + 1) if m and m[1] in KEYS else -1
    if not 0 <= key < WITH_WAIT:
        raise ValueError(f"{text} is no key from C-1 to G9")
    return key


def pan_text(pan):
    return "center" if pan == CENTER else f"right {CENTER - pan}" if pan < CENTER else f"left {pan - CENTER - 1}"


def pan_number(text):
    side, _, distance = text.partition(" ")
    if text == "center":
        return CENTER
    if side not in ("left", "right") or not 0 <= int(distance) <= 127:
        raise ValueError(f"{text} is no pan: center, left 0-127 or right 0-127")
    return CENTER - int(distance) if side == "right" else CENTER + 1 + int(distance)


class Command:
    """A command: its name, its arguments as numbers (a label as its name or, while decoding, its place), and its bytes."""

    def __init__(self, name, arguments, start=0, end=0):
        self.name, self.arguments, self.start, self.end = name, arguments, start, end


def read_command(song, pos, end):
    """The command at song[pos:], or None if it does not end before `end`."""
    start, number = pos, song[pos]
    pos += 1
    name, kinds = COMMANDS.get(number, (None, None))
    if name is None:
        size = 2 if pos < end and song[pos] & WITH_WAIT else 1
        if pos + size > end:
            return None
        key, wait = song[pos] % WITH_WAIT, list(song[pos + 1:pos + size])
        name, length = ("hold", []) if number == HOLD else ("note", [number])
        return Command(name, [key, *length, *wait], start, pos + size)
    arguments = []
    for kind in kinds:
        size = 2 if kind == "a" else 1
        if pos + size > end:
            return None
        value = int.from_bytes(song[pos:pos + size], "little", signed=kind in "sa")
        pos += size
        arguments.append(value + pos if kind == "a" else value)
    return Command(name, arguments, start, pos)


def decode(song, title=""):
    """The text of a song of the ROM."""
    mask = struct.unpack_from("<H", song)[0]
    if len(song) % 4 or mask >> TRACKS:
        raise ValueError("not a song")
    used = [n for n in range(TRACKS) if mask >> n & 1]
    starts = dict(zip(struct.unpack_from(f"<{len(used)}H", song, 2), used))
    commands, pos = [], 2 + 2 * len(used)
    borders = sorted({pos, *starts, len(song)})
    if borders[0] != pos or borders[-1] != len(song) or len(starts) != len(used):
        raise ValueError("not a song")
    for start, end in zip(borders, borders[1:]):
        pos = start
        while pos < end:
            if end == len(song) and end - pos < 4 and not any(song[pos:]):
                break  # only fills up the last word
            command = read_command(song, pos, end) or Command("bytes", list(song[pos:end]), pos, end)
            commands.append(command)
            pos = command.end

    labels, counts, track = {}, {}, None
    targets = {c.arguments[-1] for c in commands if "a" in kinds_of(c.name)}
    if not targets <= {c.start for c in commands}:
        raise ValueError("a jump into the middle of a command")
    for c in commands:
        track = starts.get(c.start, track)
        if c.start in targets:
            counts[track] = counts.get(track, 0) + 1
            number = counts[track] if counts[track] > 1 else ""
            labels[c.start] = f"track{track}_loop{number}"
    lines = [f"@ {title}\n"] * bool(title) + [f"tracks {', '.join(map(str, used))}".rstrip() + "\n"]
    last = "end"
    for c in commands:
        if c.start in starts:
            n = starts[c.start]
            lines.append("\n" + f"track{n}:".ljust(24) + f"@ {CHANNELS[n]}\n")
        elif last in LAST and c.start not in labels:
            lines.append("\n\t@ never played\n")
        if c.start in labels:
            lines.append(f"{labels[c.start]}:\n")
        lines.append(write_command(c, labels) + "\n")
        last = c.name
    return "".join(lines)


def kinds_of(name):
    return COMMANDS[NUMBERS[name]][1] if name in NUMBERS else ""


def write_command(command, labels):
    name, arguments = command.name, command.arguments
    if name in ("note", "hold"):
        words = [key_name(arguments[0]), *map(str, arguments[1:])]
    elif name == "bytes":
        words = map(str, arguments)
    else:
        words = [pan_text(a) if kind == "p" else labels[a] if kind == "a" else str(a) for kind, a in zip(kinds_of(name), arguments)]
    separator = ", " if name.split()[0] in WITH_COUNTER else " "
    return f"\t{name}{separator}{', '.join(words)}".rstrip()


def parse_command(line):
    name, _, rest = line.partition(" ")
    words = [w.strip() for w in rest.split(",")] if rest.strip() else []
    if name in WITH_COUNTER and words:
        name += f" {words.pop(0)}"
    if name in ("note", "hold"):
        least = 2 if name == "note" else 1
        if not least <= len(words) <= least + 1:
            raise ValueError(f"{name} has {least} or {least + 1} arguments")
        arguments = [key_number(words[0]), *map(int, words[1:])]
        if name == "note" and (arguments[1] == HOLD or arguments[1] in COMMANDS):
            raise ValueError(f"a note cannot be {arguments[1]} ticks long, that is the number of a command")
        limits = [(0, 255)] * len(words)
    elif name == "bytes":
        arguments, limits = [int(w) for w in words], [(0, 255)] * len(words)
    elif name in NUMBERS:
        kinds = kinds_of(name)
        if len(words) != len(kinds):
            raise ValueError(f"{name} has {len(kinds)} argument{'s' * (len(kinds) != 1)}")
        arguments = [pan_number(w) if kind == "p" else w if kind == "a" else int(w) for kind, w in zip(kinds, words)]
        limits = [(-128, 127) if kind == "s" else (0, 255) for kind in kinds]
    else:
        raise ValueError("no such command")
    for value, (low, high) in zip(arguments, limits):
        if not isinstance(value, str) and not low <= value <= high:
            raise ValueError(f"{value} is not between {low} and {high}")
    return Command(name, arguments)


class Score:
    """A song as its text has it: the numbers of its tracks, its commands, and the labels: name -> number of the command."""

    def __init__(self, path):
        self.used, self.commands, self.labels, lines = None, [], {}, []
        with open(path, encoding="utf-8") as f:
            for number, line in enumerate(f, 1):
                line = " ".join(line.split("@")[0].split())
                try:
                    if line.endswith(":"):
                        if line[:-1] in self.labels:
                            raise ValueError("this label is there twice")
                        self.labels[line[:-1]] = len(self.commands)
                    elif line.partition(" ")[0] == "tracks":
                        self.used = sorted(int(n) for n in line[6:].split(",") if n.strip())
                    elif line:
                        self.commands.append(parse_command(line))
                        lines.append(number)
                except ValueError as e:
                    raise ValueError(f"{path}:{number}: {line}: {e}") from None
        named = sorted(int(name[5:]) for name in self.labels if re.fullmatch(r"track\d+", name))
        if self.used is None or self.used != named or not set(named) <= set(range(TRACKS)):
            raise ValueError(f"{path}: `tracks` has to list every track from 0 to {TRACKS - 1} that there is a label for (track0: ...)")
        self.place()
        for c, number in zip(self.commands, lines):
            if "a" in kinds_of(c.name) and c.arguments[-1] not in self.labels:
                raise ValueError(f"{path}:{number}: there is no label {c.arguments[-1]}")
        self.check_waits(path, lines)

    def place(self):
        """Gives each command its place in the song."""
        pos = 2 + 2 * len(self.used)
        for c in self.commands:
            c.start = pos
            kinds = kinds_of(c.name)
            sizes = {"note": len(c.arguments), "hold": len(c.arguments) + 1, "bytes": len(c.arguments)}
            pos += sizes.get(c.name, 1 + len(kinds) + kinds.count("a"))
            c.end = pos
        self.end = pos

    def check_waits(self, path, lines):
        """The driver never forgets that a note had a wait of its own, and takes the next byte for one after each that follows."""
        starts, waits = {self.labels[f"track{n}"] for n in self.used}, False
        for i, c in enumerate(self.commands):
            waits &= i not in starts
            if c.name == "note" and waits and len(c.arguments) == 2:
                raise ValueError(f"{path}:{lines[i]}: an earlier note of the track has a wait, so this one needs it, too (it can be 0)")
            waits |= c.name == "note" and len(c.arguments) == 3

    def address(self, label):
        i = self.labels[label]
        return self.commands[i].start if i < len(self.commands) else self.end

    def encode(self):
        """The song for the ROM."""
        out = bytearray(struct.pack("<H", sum(1 << n for n in self.used)))
        out += b"".join(struct.pack("<H", self.address(f"track{n}")) for n in self.used)
        for c in self.commands:
            if c.name == "bytes":
                out += bytes(c.arguments)
            elif c.name in ("note", "hold"):
                key, *numbers = c.arguments
                length, waits = (HOLD, numbers) if c.name == "hold" else (numbers[0], numbers[1:])
                out += bytes([length, key | (WITH_WAIT if waits else 0), *waits])
            else:
                out.append(NUMBERS[c.name])
                for kind, value in zip(kinds_of(c.name), c.arguments):
                    out += struct.pack("<h", self.address(value) - c.end) if kind == "a" else bytes([value & 0xFF])
        return bytes(out) + bytes(-len(out) % 4)


# ---- playing

TICKS_PER_BEAT = 48
TEMPO_UNIT = 75                       # the tempo at which a track has one tick in a frame
FRAME_RATE = 16777216 / 280896


class State:
    """What the commands of a track set (track_init)."""

    def __init__(self):
        self.tempo, self.program, self.volume, self.pan = 120, 0, 200, CENTER
        self.bend, self.bend_range, self.fine = 0, 2, 0


def play(score, track, frames=None):
    """Goes through a track as track_step does, and yields (frame, kind, value) for what happens: `on` and `off` with a key,
    `slide` with the key that a held note changes to, or the name of a setting. Without `frames` it ends when the track
    jumps back for the first time, and with them after that many. The last one is `end`."""
    state, loops = State(), [0] * 4
    now, i, key, held, looped_at = 0.0, score.labels[f"track{track}"], None, False, -1.0
    while i < len(score.commands):
        c = score.commands[i]
        name, arguments = c.name, c.arguments
        i += 1
        wait, target = 0, None
        if name in ("note", "hold"):
            if held and key is not None:
                yield now, "slide", arguments[0]
            else:
                yield now, "on", arguments[0]
            key, held = arguments[0], name == "hold"
            waits = arguments[1:]
        elif name == "wait":
            waits = arguments
        elif name == "bytes":
            raise ValueError("bytes that are no command cannot be played")
        else:
            waits = []
            if name == "end":
                break
            if name == "jump":
                target = arguments[0]
            elif name.startswith(WITH_COUNTER):  # as the driver counts, see there
                passes = loops[int(name[-1])] + 1
                leaves = arguments[0] < passes
                target = arguments[1] if leaves == name.startswith("loop_break") else None
                loops[int(name[-1])] = passes if leaves else 0
            elif name in vars(state):
                setattr(state, name, arguments[0])
                yield now, name, arguments[0]
        for wait in waits:
            now += wait * TEMPO_UNIT / max(state.tempo, 1)
            if frames is not None and now >= frames:
                break
            if key is not None and not held:
                yield now, "off", key
                key = None
        if name == "note_off" and key is not None and not held:
            yield now, "off", key
            key = None
        if frames is not None and now >= frames:
            now = frames
            break
        if target is not None:
            back = score.labels[target] < i
            i = score.labels[target]
            if back and (frames is None or now == looped_at):  # once is enough, or it takes no time
                break
            looped_at = now if back else looped_at
    if key is not None:
        yield now, "off", key
    yield now, "end", None


def length_of(score, max_secs):
    """How many frames it takes until every track has ended or jumped back."""
    longest = max((frame for n in score.used for frame, kind, _ in play(score, n) if kind == "end"), default=0)
    return min(longest, max_secs * FRAME_RATE)


# ---- MIDI

def midi_number(n):
    out = [n & 0x7F]
    while n := n >> 7:
        out.append(n & 0x7F | 0x80)
    return bytes(reversed(out))


def midi_track(events):
    """A track chunk of (tick, bytes)."""
    out, last = b"", 0
    for tick, data in sorted(events, key=lambda e: e[0]):  # a stable sort
        out += midi_number(tick - last) + data
        last = tick
    out += b"\0\xFF\x2F\0"
    return b"MTrk" + struct.pack(">I", len(out)) + out


class Clock:
    """The ticks of the MIDI file: those of the first track with a tempo, by frames."""

    def __init__(self, changes):
        self.points, tick = [], 0.0  # frame, tick, tempo from there on
        for frame, tempo in changes:
            if self.points:
                tick = self.tick(frame)
                if self.points[-1][0] == frame:
                    self.points.pop()
            self.points.append((frame, tick, tempo))

    def tick(self, frame):
        start, tick, tempo = next(p for p in reversed(self.points) if p[0] <= frame)
        return tick + (frame - start) * tempo / TEMPO_UNIT


def to_midi(score, max_secs, title=""):
    frames = length_of(score, max_secs)
    tracks = {n: list(play(score, n, frames)) for n in score.used}
    tempos = [[(0.0, State().tempo)] + [(frame, max(value, 1)) for frame, kind, value in events if kind == "tempo"] for events in tracks.values()]
    clock = Clock(max(tempos, key=len, default=[(0.0, State().tempo)]))
    text = title.encode("ascii", "replace")
    conductor = [(0, b"\xFF\x03" + midi_number(len(text)) + text)]
    conductor += [(round(tick), b"\xFF\x51\x03" + round(60_000_000 / tempo).to_bytes(3, "big")) for _, tick, tempo in clock.points]
    chunks = [midi_track(conductor)]
    for n, events in tracks.items():
        channel = n if n < 9 else n + 1  # channel 10 is for drums
        control = lambda number, value: bytes([0xB0 | channel, number, value])
        name = f"track {n}: {CHANNELS[n]}".encode()

        def bend_range(keys):
            cents = keys * 50 if n in (*SQUARE_TRACKS, WAVE_TRACK) else keys * 100
            return control(101, 0) + b"\0" + control(100, 0) + b"\0" + control(6, min(cents // 100, 127)) + b"\0" + control(38, cents % 100)

        first = State()
        out = [(0, b"\xFF\x03" + midi_number(len(name)) + name), (0, control(7, first.volume >> 1)), (0, bend_range(first.bend_range))]
        sounding = None
        for frame, kind, value in events:
            tick, data = round(clock.tick(frame)), None
            if kind in ("on", "slide"):
                if kind == "slide" and value == sounding:
                    continue
                data = bytes([0x90 | channel, value, 100])
                if sounding is not None:  # the new note begins before the old one ends: legato
                    data += bytes([0, 0x80 | channel, sounding, 0])
                sounding = value
            elif kind == "off":
                data, sounding = bytes([0x80 | channel, value, 0]), None
            elif kind == "program":
                data = control(0, value >> 7) + b"\0" + bytes([0xC0 | channel, value & 0x7F])
            elif kind == "volume":
                data = control(7, value >> 1)
            elif kind == "pan":
                data = control(10, 64 + (CENTER - value) * 63 // 127 if value <= CENTER else 64 - (value - CENTER - 1) * 64 // 127)
            elif kind == "bend":
                data = bytes([0xE0 | channel]) + split_14_bits(0x2000 + value * 64)
            elif kind == "bend_range":
                data = bend_range(value)
            elif kind == "fine":
                coarse, fine = split_14_bits(0x2000 + value * 32)[::-1]
                data = control(101, 0) + b"\0" + control(100, 1) + b"\0" + control(6, coarse) + b"\0" + control(38, fine)
            elif kind == "end":
                data = control(123, 0)
            if data:
                out.append((tick, data))
        chunks.append(midi_track(out))
    return b"MThd" + struct.pack(">I3H", 6, 1, len(chunks), TICKS_PER_BEAT) + b"".join(chunks)


def split_14_bits(value):
    return bytes([value & 0x7F, value >> 7])


# ---- sound

MIX_RATE = 15768                      # src/sound/mixer.s
FRAME = 264                           # samples in a frame
POSITION_BITS = 16
CGB_STEP = 256                        # how loud one of the 15 steps of a Game Boy channel is next to a sample
WAVE_VOLUMES = 1, 2, 3, 4             # fourths, from gWaveVolumeCodes
# Program 3 has wave 4, but there are only 0-3: the driver takes what lies behind them, the version of the EEPROM library
BEHIND_WAVES = b"\0\0EEPROM_V124\0\0\2"
FIXED_KEY = 0x8000                    # in the number of a sample: always at its own pitch
MIDDLE_C = samples.MIDDLE_C
C4 = 440 * 2 ** (-9 / 12)             # its frequency


class Sound:
    """What a voice repeats: signed values, where its loop begins (None: it ends), and its rate at the key C4."""

    def __init__(self, values, loop, rate):
        self.values, self.loop, self.rate = values, loop, rate


class Bank:
    """The tones of the programs (gToneBank) and their sounds."""

    def __init__(self, folder):
        with open(os.path.join(ROOT, "data/sound/sound_driver/gToneBank.inc"), encoding="utf-8") as f:
            numbers = [int(n, 0) for n in re.findall(r"\w+", re.sub(r"/\*.*?\*/", "", f.read()))]
        count = numbers[0] // 2  # the first offset is where the tones begin: behind the offsets
        self.offsets, tones, waves = numbers[:count], numbers[count:-64], numbers[-64:]
        self.tones = [tones[i:i + 7] for i in range(0, len(tones), 7)]
        waves += BEHIND_WAVES
        # two rounds of the wave in 32 steps, the upper half of a byte first
        steps = [(byte >> 4 if half == 0 else byte & 15) * 2 - 15 for byte in waves for half in range(2)]
        self.waves = [Sound(steps[i:i + 32], 0, 16 * C4) for i in range(0, len(steps), 32)]
        self.squares = [Sound([15] * high + [-15] * (8 - high), 0, 8 * C4) for high in (1, 2, 4, 6)]
        with open(os.path.join(ROOT, "data/sound/samples.s"), encoding="utf-8") as f:
            self.names = re.findall(r"(?m)^\t\.4byte (\w+) - gToneTable$", f.read())
        with open(os.path.join(ROOT, "data/sound/sound_driver/gKeyNoiseFreqs.inc"), encoding="utf-8") as f:
            self.noise_keys = [int(n) for n in re.findall(r"\d+", f.read())]
        self.folder, self.samples, self.noises = folder, {}, {}

    def tone(self, program, key):
        """The sample, attack, decay, sustain and release of a program for a key, or None."""
        first, end = ((offset - self.offsets[0]) // 8 for offset in self.offsets[program:program + 2])
        return next((t[2:] for t in self.tones[first:end] if t[0] <= key <= t[1]), None)

    def sample(self, number):
        if number not in self.samples:
            with open(os.path.join(self.folder, self.names[number] + ".wav"), "rb") as f:
                sample = samples.read(f.read())[0]
            self.samples[number] = Sound([b - 0x80 for b in sample.data], sample.loop, sample.pitch / samples.PITCH_UNIT)
        return self.samples[number]

    def noise(self, key):
        """The noise channel at the frequency of a key (key_to_noise_freq): the output of its shift register."""
        control = 0xD7 if key <= 20 else self.noise_keys[key - 21] if key <= 80 else 0
        bits = 7 if control & 8 else 15
        if bits not in self.noises:
            register, values = (1 << bits) - 1, []
            for _ in range((1 << bits) - 1):
                values.append(-15 if register & 1 else 15)
                register = register >> 1 | ((register ^ register >> 1) & 1) << bits - 1
            self.noises[bits] = values
        return Sound(self.noises[bits], 0, 524288 / (control & 7 or 0.5) / (2 << (control >> 4)))


class SampleVoice:
    """A voice of the mixer: its envelope goes by steps of 0-255 a frame (sound_voices_mix)."""

    def __init__(self, sound, attack, _, sustain, release):
        self.sound, self.attack, self.sustain, self.release = sound, attack, sustain, release
        self.position, self.level, self.phase = 0, 0, "attack"

    def step(self):
        """One frame of the envelope; false at its end."""
        if self.phase == "attack":
            self.level += self.attack
            if self.level >= 255:
                self.level, self.phase = 255, "decay"
        elif self.phase == "decay":  # goes to the sustain level at once, whatever the tone says
            self.level, self.phase = self.sustain, "sustain"
        elif self.phase == "release":
            self.level -= self.release
        return self.level > 0 or self.phase != "release"

    def volumes(self, state):
        """Left and right. The side that the pan leans to keeps the full volume."""
        scale = state.volume + 1
        sides = (state.pan, 127) if state.pan <= CENTER else (127, 255 - state.pan)
        return [(side * scale >> 8) * self.level >> 8 for side in sides]


class CgbVoice:
    """A channel of the Game Boy: 16 steps of volume, and an envelope that takes 0-7 frames for each (cgb_sequencer)."""

    def __init__(self, sound, track, attack, decay, sustain, release):
        self.sound, self.track = sound, track
        self.periods = {"attack": 255 - attack >> 5, "decay": 255 - decay >> 5, "release": 255 - release >> 5}
        self.sustain = sustain
        self.position, self.level, self.phase, self.frames = 0, 0, "attack", 0

    def step(self):
        if self.track == WAVE_TRACK:
            return self.phase != "release"
        goal = {"attack": 15, "release": 0}.get(self.phase, self.sustain * 15 >> 8)
        if self.phase in self.periods:
            period = self.periods[self.phase]
            self.frames += 1
            if not period:
                self.level = goal
            elif self.frames % period == 0:
                self.level += (goal > self.level) - (goal < self.level)
            if self.level == goal and self.phase != "release":
                self.phase, self.frames = {"attack": "decay", "decay": "sustain"}[self.phase], 0
        return self.level > 0 or self.phase != "release"

    def volumes(self, state):
        if self.track == WAVE_TRACK:
            volume = WAVE_VOLUMES[state.volume >> 6] * CGB_STEP // 4
        else:
            volume = (state.volume >> 4) * self.level * CGB_STEP // (15 * 15)  # the values are 15 at the full volume
        return [volume * (state.pan >= CENTER), volume * (state.pan <= CENTER + 1)]


def start_voice(bank, track, state, key):
    """The voice for a note, or None if the program has no tone for the key."""
    tone = bank.tone(state.program, key)
    if tone is None:
        return None
    number, *envelope = tone
    if track in SQUARE_TRACKS:
        return CgbVoice(bank.squares[number & 3], track, *envelope)
    if track == WAVE_TRACK:
        return CgbVoice(bank.waves[number], track, *envelope)
    if track == NOISE_TRACK:
        return CgbVoice(bank.noise(key), track, *envelope)
    voice = SampleVoice(bank.sample(number % FIXED_KEY), *envelope)
    voice.fixed = number >= FIXED_KEY
    return voice


def rate_of(voice, track, state, key):
    if track == NOISE_TRACK or getattr(voice, "fixed", False):
        return voice.sound.rate
    bend = state.bend * state.bend_range * (1 if track in (*SQUARE_TRACKS, WAVE_TRACK) else 2)
    return voice.sound.rate * 2 ** ((key + (bend + state.fine) / 256 - MIDDLE_C) / 12)


def next_values(voice, rate):
    """The values of a voice for one frame; fewer if its sound ends."""
    values, loop = voice.sound.values, voice.sound.loop
    step, end, out = max(round(rate * (1 << POSITION_BITS) / MIX_RATE), 1), len(values) << POSITION_BITS, []
    while len(out) < FRAME:
        if voice.position >= end:
            if loop is None:
                break
            voice.position = (loop << POSITION_BITS) + (voice.position - end) % (end - (loop << POSITION_BITS))
        places = range(voice.position, min(voice.position + step * (FRAME - len(out)), end), step)
        out += [values[place >> POSITION_BITS] for place in places]
        voice.position += step * len(places)
    return out


def to_wav(score, bank, max_secs):
    """The two sides of the song as 16-bit numbers."""
    length = length_of(score, max_secs)
    total = max(int(length) + 1, 1)
    sides = [[0] * (total * FRAME) for _ in range(2)]
    for track in score.used:
        events = sorted(play(score, track, length), key=lambda e: int(e[0]))
        state, voice, key, i = State(), None, 0, 0
        for frame in range(total):
            while i < len(events) and int(events[i][0]) <= frame:
                _, kind, value = events[i]
                i += 1
                if kind == "on":
                    key, voice = value, start_voice(bank, track, state, value)
                elif kind == "slide":
                    key = value
                elif kind == "off" and voice:
                    voice.phase, voice.frames = "release", 0
                elif kind in vars(state):
                    setattr(state, kind, value)
            if voice is None:
                continue
            values = next_values(voice, rate_of(voice, track, state, key)) if voice.step() else []
            start, stop = frame * FRAME, frame * FRAME + len(values)
            for side, volume in zip(sides, voice.volumes(state)):
                if volume and values:
                    side[start:stop] = [old + value * volume for old, value in zip(side[start:stop], values)]
            if len(values) < FRAME:
                voice = None
    return sides


def write_wav(path, sides):
    interleaved = itertools.chain.from_iterable(zip(*sides))
    data = array.array("h", [max(-0x8000, min(0x7FFF, value)) for value in interleaved])
    if sys.byteorder == "big":
        data.byteswap()
    with wave.open(path, "wb") as f:
        f.setnchannels(2)
        f.setsampwidth(2)
        f.setframerate(MIX_RATE)
        f.writeframes(data.tobytes())


# ---- the command line

def encode_file(source, out):
    with open(out, "wb") as f:
        f.write(Score(source).encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    tools = parser.add_subparsers(dest="tool", required=True)
    tool = tools.add_parser("encode", help="the bytes for the ROM")
    tool.add_argument("source")
    tool.add_argument("out")
    for name, text in (("to-midi", "a MIDI file"), ("to-wav", "a sound file")):
        tool = tools.add_parser(name, help=text)
        tool.add_argument("source", nargs="?", help="NAME.song.txt")
        tool.add_argument("out", nargs="?")
        tool.add_argument("--all", metavar="FOLDER", help="all songs, into this folder")
        tool.add_argument("--max-secs", type=float, default=120, help="the longest that a song may get (120)")
        if name == "to-wav":
            tool.add_argument("--samples", metavar="FOLDER", default=os.path.join(ROOT, "data/sound/samples"), help="the samples as WAV files")
    arguments = parser.parse_args()
    if arguments.tool == "encode":
        return encode_file(arguments.source, arguments.out)
    if bool(arguments.all) == bool(arguments.out) or arguments.all and arguments.source:
        parser.error("give a song and the file to write, or --all FOLDER")
    jobs = [(arguments.source, arguments.out)]
    kind = ".mid" if arguments.tool == "to-midi" else ".wav"
    if arguments.all:
        os.makedirs(arguments.all, exist_ok=True)
        jobs = [(source, os.path.join(arguments.all, title_of(source) + kind))
                for source in sorted(glob.glob(os.path.join(ROOT, "data/sound/songs/*.song.txt")))]
    bank = Bank(arguments.samples) if kind == ".wav" else None
    for source, out in jobs:
        score = Score(source)
        if bank:
            write_wav(out, to_wav(score, bank, arguments.max_secs))
        else:
            with open(out, "wb") as f:
                f.write(to_midi(score, arguments.max_secs, title_of(source)))


def title_of(source):
    return os.path.basename(source).removesuffix(".song.txt")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as e:
        sys.exit(str(e))
