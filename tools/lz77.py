#!/usr/bin/env python3
"""Pack a file for the BIOS call LZ77UnCompWram the way the original's tool did.

    tools/lz77.py IN OUT

Greedy: at every position the longest match of up to 18 bytes, the nearest of equally long ones.
"""
import sys

MIN_MATCH, MAX_MATCH, WINDOW = 3, 18, 4096


def longest_match(data, pos):
    """(length, distance) of the best match for data[pos:]."""
    best, limit = (0, 0), min(MAX_MATCH, len(data) - pos)
    for distance in range(1, min(pos, WINDOW) + 1):
        n = 0
        while n < limit and data[pos + n] == data[pos + n - distance]:
            n += 1
        if n > best[0]:
            best = (n, distance)
    return best


def pack(data):
    out = bytearray((len(data) << 8 | 0x10).to_bytes(4, "little"))
    pos = 0
    while pos < len(data):
        flags, block = 0, bytearray()
        for bit in range(8):
            if pos >= len(data):
                break
            length, distance = longest_match(data, pos)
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
