"""Writes an Amiga disk (ADF bytes) as raw MFM, the way the drive's DMA reads a track: 6400 big-endian words a track, the
sectors after a 0xAAAA gap, each sector: sync $4489 $4489, the info long, the label (4 longs), the header checksum, the data
checksum and the data (512 bytes). A long is coded as its odd bits, then its even bits, each block of longs in its own
run of odd then even parts (floppy.c decodes it the same way). The clock bits are the ones of MFM: a clock is 1 when the
data bits on both sides of it are 0."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import layout  # noqa: E402

SYNC = 0x4489
RAW_WORDS = 6400                   # one track as the DMA reads it (0x1900 words)
GAP = 39                           # 0xAAAA words before each sector: 11 sectors fit in the track


def encode_long(x):
    x &= 0x55555555
    clock = ~((x << 1) | (x >> 1)) & 0xAAAAAAAA
    return x | clock


def encode_block(values):
    """A block of longs: the odd bits of each, then the even bits of each."""
    return [encode_long(v >> 1) for v in values] + [encode_long(v) for v in values]


def sector_longs(track, sector, data):
    info = (0xFF << 24) | (track << 16) | (sector << 8) | (layout.SECTORS - sector)
    label = [0, 0, 0, 0]
    header_sum = info ^ label[0] ^ label[1] ^ label[2] ^ label[3]
    values = [int.from_bytes(data[i:i + 4], "big") for i in range(0, layout.SECTOR, 4)]
    data_sum = 0
    for v in values:
        data_sum ^= v
    longs = encode_block([info]) + encode_block(label) + encode_block([header_sum]) + encode_block([data_sum])
    longs += encode_block(values)
    return longs


def sector_words(track, sector, data):
    words = [SYNC, SYNC]
    for long_value in sector_longs(track, sector, data):
        words += [long_value >> 16, long_value & 0xFFFF]
    return words


def track_words(track, adf):
    """The 6400 words of one track of the ADF (the disk's bytes for that track)."""
    base = track * layout.TRACK
    words = []
    for s in range(layout.SECTORS):
        words += [0xAAAA] * GAP
        at = base + s * layout.SECTOR
        words += sector_words(track, s, adf[at:at + layout.SECTOR])
    words += [0xAAAA] * (RAW_WORDS - len(words))
    if len(words) != RAW_WORDS:
        raise ValueError("a track takes %d words" % len(words))
    return words


def write_mfm(adf, path):
    if len(adf) != layout.DISK:
        raise ValueError("an ADF is %d bytes, not %d" % (len(adf), layout.DISK))
    with open(path, "wb") as f:
        for t in range(layout.TRACKS):
            f.write(b"".join(w.to_bytes(2, "big") for w in track_words(t, adf)))
