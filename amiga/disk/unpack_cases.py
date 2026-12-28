"""Test streams for the unpacker (unpack.c, unpack.s), with the result the reference decoder gives for each.

Used by make.py unpack (the 68000 test: a few dozen small cases, in unpack_cases.h) and by test/unpack_random.py (the PC: a few
thousand cases with the bytes, checked by the C unpackers with sanitizers). The streams are lz.py's, valid or broken: a valid
stream (lz.pack of random-looking data), the same with a byte changed, a bit flipped, a byte dropped or added, a stream cut
short, a size off by a little, and plain garbage. The reference below is written apart from unpack.c, from the stream's rules
(lz.py's docstring), so the two are checked against each other.
"""
import random
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import lz  # noqa: E402


def reference(stream, size):
    """(0, the bytes) when the stream gives exactly `size` bytes, else (-1, None). The same answers as unpack.c: a stream that
    asks for a byte past its end, a copy from before the start, or a write past size is refused; bytes after size are ignored."""
    out = bytearray()
    i = 0
    n = len(stream)
    while len(out) < size:
        if i >= n:
            return -1, None
        c = stream[i]
        i += 1
        if c < 128:
            for _ in range(c + 1):
                if len(out) >= size or i >= n:
                    return -1, None
                out.append(stream[i])
                i += 1
        else:
            length = c - 125
            if i + 2 > n:
                return -1, None
            dist = ((stream[i] << 8) | stream[i + 1]) + 1
            i += 2
            if dist > len(out) or len(out) + length > size:
                return -1, None
            for _ in range(length):
                out.append(out[-dist])
    return 0, bytes(out)


def sample(rng, n):
    """n bytes of data with runs, repeats of earlier bytes and text-like parts (so that lz.pack finds copies)."""
    out = bytearray()
    while len(out) < n:
        kind = rng.randrange(4)
        length = rng.randrange(1, 40)
        if kind == 0:
            out += bytes(rng.randrange(256) for _ in range(length))
        elif kind == 1:
            out += bytes([rng.randrange(256)]) * length
        elif kind == 2 and out:
            dist = rng.randrange(1, len(out) + 1)
            for _ in range(length):
                out.append(out[-dist])
        else:
            out += bytes(rng.choice(b"abc  ") for _ in range(length))
    return bytes(out[:n])


def mutate(rng, stream, size):
    """A broken variant of a valid stream and its size."""
    s = bytearray(stream)
    kind = rng.randrange(6)
    if kind == 0 and s:
        s[rng.randrange(len(s))] = rng.randrange(256)
    elif kind == 1:
        del s[rng.randrange(len(s) + 1):]
    elif kind == 2:
        s += bytes(rng.randrange(256) for _ in range(rng.randrange(1, 6)))
    elif kind == 3:
        size = max(0, size + rng.choice((-3, -2, -1, 1, 2, 3)))
    elif kind == 4 and s:
        s[rng.randrange(len(s))] ^= 1 << rng.randrange(8)
    elif kind == 5 and s:
        del s[rng.randrange(len(s))]
    return bytes(s), size


def cases(seed, count, max_size):
    """count cases (stream, size, rc, out): rc 0 with the bytes out, or rc -1 with out None. Valid, broken and garbage in turn."""
    rng = random.Random(seed)
    result = []
    for _ in range(count):
        size = rng.randrange(0, max_size + 1)
        kind = rng.randrange(10)
        if kind < 4:
            data = sample(rng, size)
            stream = lz.pack(data)
            assert lz.unpack(stream, size) == data
            rc, out = reference(stream, size)
            assert rc == 0 and out == data
        elif kind < 8:
            stream, size = mutate(rng, lz.pack(sample(rng, size)), size)
            rc, out = reference(stream, size)
        else:
            stream = bytes(rng.randrange(256) for _ in range(rng.randrange(0, 40)))
            size = rng.randrange(0, 60)
            rc, out = reference(stream, size)
        result.append((stream, size, rc, out))
    return result


def far_cases(seed=3):
    """Two long cases: a copy 65536 bytes back (the largest distance) and the same stream asked for one byte more (refused)."""
    rng = random.Random(seed)
    head = bytes(rng.randrange(256) for _ in range(65536))
    data = head + head[:4000] + b"y" * 300
    stream = lz.pack(data)
    rc, out = reference(stream, len(data))
    assert rc == 0 and out == data
    rc1, out1 = reference(stream, len(data) + 1)
    assert rc1 == -1 and out1 is None
    return [(stream, len(data), rc, out), (stream, len(data) + 1, rc1, out1)]


def c_header(items):
    """unpack_cases.h for the 68000 test: CASE_BYTES (every stream, one after another, and a zero byte at the end so the array
    is never empty), CASES (where each stream is, its length, the size and the result) and CASE_COUNT."""
    blob = bytearray()
    entries = []
    for stream, size, rc, _ in items:
        entries.append((len(blob), len(stream), size, rc))
        blob += stream
    blob.append(0)
    lines = ["/* Made by make.py unpack from unpack_cases.py: %d streams of the unpacker's test. */" % len(items),
             "struct rnd_case { unsigned long at, n, size; int rc; };",
             "static const unsigned char CASE_BYTES[] = {"]
    for start in range(0, len(blob), 16):
        lines.append("    " + ", ".join("0x%02X" % b for b in blob[start:start + 16]) + ",")
    lines.append("};")
    lines.append("static const struct rnd_case CASES[] = {")
    for at, n, size, rc in entries:
        lines.append("    { %d, %d, %d, %d }," % (at, n, size, rc))
    lines.append("};")
    lines.append("#define CASE_COUNT %d" % len(entries))
    return "\n".join(lines) + "\n"
