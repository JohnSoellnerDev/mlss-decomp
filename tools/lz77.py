#!/usr/bin/env python3
"""Pack a file for the BIOS call LZ77UnCompWram the way the original's tool did.

    tools/lz77.py IN OUT

Greedy: at every position the longest match of up to 18 bytes, the nearest of equally long ones. tools/pack.py has the
other formats.
"""
import sys

MIN_MATCH, MAX_MATCH, WINDOW = 3, 18, 4096


def longest_match(data, pos, nearest=1):
    """(length, distance) of the best match for data[pos:], at least `nearest` bytes back."""
    best = 0, 0
    for length in range(MIN_MATCH, min(MAX_MATCH, len(data) - pos) + 1):
        found = data.rfind(data[pos:pos + length], max(0, pos - WINDOW), pos + length - nearest)
        if found < 0:
            break
        best = length, pos - found
    return best


def pack(data, nearest=1):
    out = bytearray((len(data) << 8 | 0x10).to_bytes(4, "little"))
    pos = 0
    while pos < len(data):
        flags, block = 0, bytearray()
        for bit in range(8):
            if pos >= len(data):
                break
            length, distance = longest_match(data, pos, nearest)
            if length >= MIN_MATCH:
                flags |= 0x80 >> bit
                block += ((length - 3) << 12 | (distance - 1)).to_bytes(2, "big")
                pos += length
            else:
                block.append(data[pos])
                pos += 1
        out.append(flags)
        out += block
    return bytes(out)


if __name__ == "__main__":
    src, dst = sys.argv[1:]
    with open(src, "rb") as f:
        packed = pack(f.read())
    with open(dst, "wb") as f:
        f.write(packed)
