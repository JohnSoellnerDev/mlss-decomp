#!/usr/bin/env python3
"""The samples of the game as sound files to hear and change (data/**/*.wav), and back.

    python3 tools/samples.py encode data/sound/samples/NAME.wav build/assets/sound/samples/NAME.sample

A file is 8-bit mono PCM. Its rate is the one at which the sample has the pitch of the key C4, as far as a whole number of
hertz can say it, and a `smpl` chunk has the loop, which always goes to the end of the sample. An own chunk, `mlss`, keeps
what has no place in a WAV: the exact pitch, whether the numbers are signed in the ROM, and the bytes that fill up the last
word. An audio editor may drop it, or change the rate, the length or the loop: the rest of the file is then what counts.

In the ROM a sample is the type (0x40000000: it loops), the pitch in 1024ths of a hertz, the start of the loop, the length,
and the data. The mixer of the main game takes unsigned numbers, Nintendo's in Mario Bros. signed ones. That one also reads
one number behind a loop, which is the first of the loop again."""
import os
import struct
import sys

HEADER = struct.Struct("<4I")       # type, pitch, loop, length
EXACT = struct.Struct("<3I2B")      # the chunk `mlss`: type, pitch, loop, signed, number of bytes at the end, and these
FORMAT = struct.Struct("<2H2I2H")
LOOP = struct.Struct("<9I6I")       # the chunk `smpl` with one loop
LOOPS = 0x40000000
PITCH_UNIT = 1024
MIDDLE_C = 60
SIGNED_FOLDER = "mario_bros"        # where the samples are signed: data/mario_bros*/
OTHER_SIGN = bytes(i ^ 0x80 for i in range(256))


class Sample:
    """A sample: `data` is unsigned whatever the ROM has, `loop` None if it does not loop."""

    def __init__(self, pitch, loop, data):
        self.pitch, self.loop, self.data = pitch, loop, data


def rate_of(pitch):
    return max(1, round(pitch / PITCH_UNIT))


def decode(sample, signed):
    """The WAV file for a sample of the ROM."""
    kind, pitch, loop, length = HEADER.unpack_from(sample)
    data, rest = sample[HEADER.size:HEADER.size + length], sample[HEADER.size + length:]
    if kind not in (0, LOOPS) or len(data) != length or len(rest) > 3:
        raise ValueError("not a sample")
    rate = rate_of(pitch)
    chunks = [(b"fmt ", FORMAT.pack(1, 1, rate, rate, 1, 8)),
              (b"mlss", EXACT.pack(kind, pitch, loop, signed, len(rest)) + rest)]
    if kind == LOOPS:
        chunks.append((b"smpl", LOOP.pack(0, 0, 10 ** 9 // rate, MIDDLE_C, 0, 0, 0, 1, 0, 0, 0, loop, length - 1, 0, 0)))
    chunks.append((b"data", data.translate(OTHER_SIGN) if signed else data))
    body = b"".join(name + struct.pack("<I", len(chunk)) + chunk + bytes(len(chunk) % 2) for name, chunk in chunks)
    return b"RIFF" + struct.pack("<I", len(body) + 4) + b"WAVE" + body


def chunks_of(wav):
    if wav[:4] != b"RIFF" or wav[8:12] != b"WAVE":
        raise ValueError("not a WAV file")
    chunks, pos = {}, 12
    while pos + 8 <= len(wav):
        size = struct.unpack_from("<I", wav, pos + 4)[0]
        chunks.setdefault(wav[pos:pos + 4], wav[pos + 8:pos + 8 + size])
        pos += 8 + size + size % 2
    if b"fmt " not in chunks or b"data" not in chunks:
        raise ValueError("no sound in the file")
    return chunks


def read(wav):
    """The Sample in a WAV file, and its chunk `mlss`: (type, loop, signed, bytes at the end), or None if that is gone."""
    chunks = chunks_of(wav)
    kind, channels, rate, _, _, bits = FORMAT.unpack_from(chunks[b"fmt "])
    if kind not in (1, 0xFFFE) or channels != 1 or bits != 8:
        raise ValueError(f"{bits} bits, {channels} channels: save it as unsigned 8-bit PCM, mono")
    data, pitch, loop, exact = chunks[b"data"], rate * PITCH_UNIT, None, None
    if b"smpl" in chunks and struct.unpack_from("<I", chunks[b"smpl"], 28)[0]:
        loop, end = struct.unpack_from("<2I", chunks[b"smpl"], 44)
        if not loop <= end == len(data) - 1:
            raise ValueError(f"the loop has to go to the end of the sample, {len(data) - 1}, not {end}")
    if b"mlss" in chunks:
        old_type, old_pitch, old_loop, signed, count = EXACT.unpack_from(chunks[b"mlss"])
        exact = old_type, old_loop, bool(signed), chunks[b"mlss"][EXACT.size:EXACT.size + count]
        if rate == rate_of(old_pitch):
            pitch = old_pitch
    return Sample(pitch, loop, data), exact


def encode(wav, signed):
    """The sample for a WAV file; `signed` goes for a file without the chunk `mlss`."""
    sample, exact = read(wav)
    kind, loop, rest = 0 if sample.loop is None else LOOPS, sample.loop or 0, None
    if exact:
        old_kind, old_loop, signed, rest = exact
        loop = loop if kind else old_loop if kind == old_kind else 0
    data = sample.data.translate(OTHER_SIGN) if signed else sample.data
    if rest is None or (len(data) + len(rest)) % 4:  # the length is another one
        rest = (data[loop:loop + 1] if kind and signed else b"")
        rest += bytes(-(len(data) + len(rest)) % 4)
    return HEADER.pack(kind, sample.pitch, loop, len(data)) + data + rest


def is_signed(path):
    """Whether the samples in this folder of data/ are signed in the ROM."""
    return any(part.startswith(SIGNED_FOLDER) for part in os.path.normpath(path).split(os.sep))


def encode_file(source, out):
    with open(source, "rb") as f:
        try:
            sample = encode(f.read(), is_signed(source))
        except (ValueError, struct.error) as e:
            sys.exit(f"{source}: {e}")
    with open(out, "wb") as f:
        f.write(sample)


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] != "encode":
        sys.exit(__doc__)
    encode_file(*sys.argv[2:])
