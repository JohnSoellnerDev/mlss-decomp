#!/usr/bin/env python3
"""Packs data the way the tools of the original did, and unpacks it.

    python3 tools/pack.py encode data/mario_bros/graphics_1/NAME.tilemap build/assets/mario_bros/graphics_1/NAME.tilemap.lz77

What the packed file is called says how (FORMATS):

  .packed       the format of the game itself: src/system/decompress.s unpacks it
  .lz77         for the BIOS call LZ77UnCompWram
  .lz77vram     for LZ77UnCompVram: VRAM takes no single bytes, so nothing is copied from one byte back
  .huffman      for HuffUnComp, with 8 bits to a symbol

All of them are greedy: at every place they take what covers the most bytes. Which of several equal ways they take is known
from the ROM, every packed file of which comes out the same again."""
import heapq
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lz77  # noqa: E402

# The commands of the game's format
REPEAT, LITERALS, PAIRS, RUN, ZEROS = 0x00, 0x80, 0xA0, 0xC0, 0xE0
MANY_ZEROS = 0xFF
END = b"\x7F\xFF"
WINDOW = 0x400
MAX_REPEAT = 31                     # 33 bytes would fit, but REPEAT with the highest count is the end
MAX_COUNT = 32                      # of literals and pairs
MAX_RUN = 33
MAX_ZEROS = 32 + 255

LEAF, FIRST_LEAF = 0x40, 0x80       # in a node of the Huffman tree: its second child is a symbol, its first


# ---- the format of the game

def same_bytes(data, pos, limit):
    """How often data[pos] stands there in a row."""
    end = min(pos + limit, len(data))
    return end - pos - len(data[pos:end].lstrip(data[pos:pos + 1]))


def pairs_at(data, pos):
    """How many pairs of a 0 and another byte there are."""
    count = 0
    while count < MAX_COUNT and pos + 1 < len(data) and not data[pos] and data[pos + 1]:
        count, pos = count + 1, pos + 2
    return count


def repeat_at(data, pos):
    """(length, distance) of the longest piece that was there before, the nearest of equally long ones. It does not
    reach into what it makes."""
    best = 0, 0
    for length in range(2, min(MAX_REPEAT, len(data) - pos) + 1):
        found = data.rfind(data[pos:pos + length], max(0, pos - WINDOW), pos)
        if found < 0:
            break
        best = length, pos - found
    return best


def command_at(data, pos):
    """(command, bytes it covers, distance) of the best command for data[pos:]."""
    length, distance = repeat_at(data, pos)
    if data[pos]:
        run = same_bytes(data, pos, MAX_RUN)
        if run > 1 and run >= length:
            return RUN, run, 0
    else:
        zeros, pairs = same_bytes(data, pos, MAX_ZEROS), pairs_at(data, pos)
        if zeros >= length and zeros >= pairs:
            return ZEROS, zeros, 0
        if pairs > length:          # the original compares the pairs, not their bytes
            return PAIRS, 2 * pairs, 0
    return (REPEAT, length, distance) if length else (LITERALS, 1, 0)


def pack_game(data):
    size, rest = len(data) - 1, bytearray()
    first, size = size & 0x3F, size >> 6
    while size:
        rest.append(size & 0xFF)
        size >>= 8
    out, pos = bytearray([len(rest) << 6 | first]) + rest, 0
    while pos < len(data):
        command, length, distance = command_at(data, pos)
        end = pos + length
        if command == LITERALS:     # they go on until something saves a byte
            while end < len(data) and (command_at(data, end)[0] == LITERALS or command_at(data, end)[:2] == (REPEAT, 2)):
                end += 1
            for start in range(pos, end, MAX_COUNT):
                piece = data[start:min(start + MAX_COUNT, end)]
                out += bytes([LITERALS | len(piece) - 1]) + piece
        elif command == REPEAT:
            out += (length - 2 << 10 | WINDOW - distance).to_bytes(2, "big")
        elif command == PAIRS:
            out += bytes([PAIRS | length // 2 - 1]) + data[pos + 1:end:2]
        elif command == RUN:
            out += bytes([RUN | length - 2, data[pos]])
        else:
            out += bytes([ZEROS | length - 1] if length < 32 else [MANY_ZEROS, length - 32])
        pos = end
    return bytes(out + END)


def unpack_game(data):
    extra = data[0] >> 6
    size = (data[0] & 0x3F) + (int.from_bytes(data[1:1 + extra], "little") << 6) + 1
    out, pos = bytearray(), 1 + extra
    while data[pos:pos + 2] != END:
        command, count, pos = data[pos] & 0xE0, (data[pos] & 0x1F) + 1, pos + 1
        if command < LITERALS:
            distance = WINDOW - ((data[pos - 1] & 3) << 8 | data[pos])
            count, pos = (data[pos - 1] >> 2) + 2, pos + 1
            for _ in range(count):
                out.append(out[-distance])
        elif command == LITERALS:
            out += data[pos:pos + count]
            pos += count
        elif command == PAIRS:
            for byte in data[pos:pos + count]:
                out += bytes([0, byte])
            pos += count
        elif command == RUN:
            out += data[pos:pos + 1] * (count + 1)
            pos += 1
        elif data[pos - 1] == MANY_ZEROS:
            out += bytes(data[pos] + 32)
            pos += 1
        else:
            out += bytes(count)
    if len(out) != size:
        raise ValueError(f"unpacks to {len(out)} bytes, not {size}")
    return bytes(out), pos + 2


# ---- the formats of the BIOS

def unpack_lz77(data):
    """Also says how near the nearest match is."""
    size, out, pos, nearest = int.from_bytes(data[1:4], "little"), bytearray(), 4, lz77.WINDOW
    while len(out) < size:
        flags, pos = data[pos], pos + 1
        for bit in range(7, -1, -1):
            if len(out) >= size:
                break
            if flags >> bit & 1:
                distance = ((data[pos] & 0xF) << 8 | data[pos + 1]) + 1
                nearest = min(nearest, distance)
                for _ in range((data[pos] >> 4) + 3):
                    out.append(out[-distance])
                pos += 2
            else:
                out.append(data[pos])
                pos += 1
    return bytes(out), pos, nearest


def huffman_tree(data):
    """The tree: a byte, or a pair of trees. All 256 bytes are in it, used or not. Of two equally frequent trees the older
    one comes first, else the more frequent one does."""
    counts = Counter(data)
    heap = [(counts[byte], byte, byte) for byte in range(256)]
    heapq.heapify(heap)
    for number in range(256, 511):
        rare, common = heapq.heappop(heap), heapq.heappop(heap)
        pair = (rare[2], common[2]) if rare[0] == common[0] else (common[2], rare[2])
        heapq.heappush(heap, (rare[0] + common[0], number, pair))
    return heap[0][2]


def pack_huffman(data):
    used, codes = set(data), {}

    def is_used(tree):
        return tree in used if isinstance(tree, int) else is_used(tree[0]) or is_used(tree[1])

    root = huffman_tree(data)
    order, children, nodes = [root], {}, [(0, root, "")]  # the tree row by row, and where the children of each node are
    for place, tree, code in nodes:
        children[place] = len(order)
        for bit, child in enumerate(tree):
            if not bit and not is_used(child):  # then the second one is not used, either: only that one is written
                child = None
            elif isinstance(child, int):
                codes[child] = code + str(bit)
            else:
                nodes.append((len(order), child, code + str(bit)))
            order.append(child)
    table = bytearray()
    for place, tree in enumerate(order):
        if isinstance(tree, tuple):
            distance = (children[place] + 1) // 2 - (place + 1) // 2 - 1
            if distance > 0x3F:
                raise ValueError("the tree is too wide for this format")
            table.append(distance | FIRST_LEAF * isinstance(tree[0], int) | LEAF * isinstance(tree[1], int))
        else:
            table.append(tree or 0)
    table += bytes(-(len(table) + 1) % 4)
    bits = "".join([codes[byte] for byte in data])
    bits += "0" * (-len(bits) % 32)
    words = b"".join(int(bits[i:i + 32], 2).to_bytes(4, "little") for i in range(0, len(bits), 32))
    return (len(data) << 8 | 0x28).to_bytes(4, "little") + bytes([len(table) // 2]) + table + words


def unpack_huffman(data):
    size, out = int.from_bytes(data[1:4], "little"), bytearray()
    root, pos = 5, 4 + (data[4] + 1) * 2
    node = root
    while len(out) < size:
        word, pos = int.from_bytes(data[pos:pos + 4], "little"), pos + 4
        for place in range(31, -1, -1):
            bit = word >> place & 1
            child = (node & ~1) + ((data[node] & 0x3F) + 1) * 2 + bit
            if data[node] & (LEAF if bit else FIRST_LEAF):
                out.append(data[child])
                node = root
                if len(out) == size:
                    break
            else:
                node = child
    return bytes(out), pos


FORMATS = {".packed": pack_game, ".lz77": lz77.pack, ".lz77vram": lambda data: lz77.pack(data, nearest=2), ".huffman": pack_huffman}


def unpack(data):
    """(what is in the packed data at the start of `data`, how many bytes that takes, its format). The size of a picture or
    map is even, so the first byte of the game's own format cannot be 0x10 or 0x28."""
    if data[0] == 0x28:
        return *unpack_huffman(data), ".huffman"
    if data[0] != 0x10:
        return *unpack_game(data), ".packed"
    plain, length, nearest = unpack_lz77(data)
    return plain, length, ".lz77" if nearest == 1 else ".lz77vram"


def pack_for(path, data):
    """The data as the file of this name has it: packed if it has the name of a format."""
    how = FORMATS.get(os.path.splitext(path)[1])
    return how(data) if how else data


def encode_file(source, out):
    with open(source, "rb") as f:
        packed = pack_for(out, f.read())
    with open(out, "wb") as f:
        f.write(packed)


if __name__ == "__main__":
    if len(sys.argv) != 4 or sys.argv[1] != "encode" or os.path.splitext(sys.argv[3])[1] not in FORMATS:
        sys.exit(__doc__)
    encode_file(*sys.argv[2:])
