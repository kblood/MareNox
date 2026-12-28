"""The packer of the disk's files (the Amiga unpacks them with disk/unpack.c). A small LZ77 with one token per run:

  control byte c below 128: c + 1 literal bytes follow (1 to 128)
  control byte c from 128: a copy of c - 125 bytes (3 to 130) from `distance` bytes back; the distance follows as
                           two bytes, big endian, minus one (1 to 65536)

The stream has no header and no end: the unpacked size is in the directory. Greedy matching with a short hash chain.
"""

MIN_MATCH = 3
MAX_MATCH = 130
MAX_LITERALS = 128
WINDOW = 65536
CHAIN = 16


def pack(data):
    data = bytes(data)
    out = bytearray()
    heads = {}
    literals = bytearray()

    def flush():
        while literals:
            run = literals[:MAX_LITERALS]
            del literals[:MAX_LITERALS]
            out.append(len(run) - 1)
            out.extend(run)

    i = 0
    n = len(data)
    while i < n:
        best_len, best_dist = 0, 0
        if i + MIN_MATCH <= n:
            key = data[i:i + MIN_MATCH]
            for j in reversed(heads.get(key, [])[-CHAIN:]):
                dist = i - j
                if dist > WINDOW:
                    continue
                k = 0
                limit = min(MAX_MATCH, n - i)
                while k < limit and data[j + k] == data[i + k]:
                    k += 1
                if k > best_len:
                    best_len, best_dist = k, dist
                    if k == limit:
                        break
        if best_len >= MIN_MATCH:
            flush()
            out.append(0x80 | (best_len - 3))
            out.extend(((best_dist - 1) >> 8 & 0xFF, (best_dist - 1) & 0xFF))
            step = best_len
        else:
            literals.append(data[i])
            step = 1
        for k in range(i, min(i + step, n - MIN_MATCH + 1)):
            heads.setdefault(data[k:k + MIN_MATCH], []).append(k)
        i += step
    flush()
    return bytes(out)


def unpack(packed, size):
    """The reference unpacker (the same rules as unpack.c); used by the tests."""
    out = bytearray()
    i = 0
    while len(out) < size:
        c = packed[i]
        i += 1
        if c < 0x80:
            out.extend(packed[i:i + c + 1])
            i += c + 1
        else:
            length = c - 128 + 3
            dist = ((packed[i] << 8) | packed[i + 1]) + 1
            i += 2
            if dist > len(out):
                raise ValueError("a copy before the start")
            for _ in range(length):
                out.append(out[-dist])
    if len(out) != size:
        raise ValueError("the stream gives %d bytes, not %d" % (len(out), size))
    return bytes(out)
