"""The layout of the Mare Nox disk, shared by make.py (the game's disk) and the loader's tests (test/).

  bytes 0 to 1023        boot block (boot/boot.s): the table of the two programs at its end, the checksum
  bytes 1024 to 5119     the directory: 'MNX1', the count (4 bytes, big endian), then 32 bytes for each file:
                         the name (16 bytes, zero padded), the disk offset, the packed size, the unpacked size and the
                         method (4 bytes each, big endian): 0 stored, 1 packed (lz.py, unpack.c)
  then                   the A500's program, the A1200's program, the files; each starts at a multiple of 512 bytes

The disk is 1760 sectors of 512 bytes (880 KB) in 160 tracks of 11 sectors. Track t is cylinder t // 2, head t % 2 (0 is the
lower head); byte n of the disk is at track n // 5632, sector (n % 5632) // 512 (the AmigaDOS format, in the loader's order).
"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import lz  # noqa: E402

SECTOR = 512
SECTORS = 11
TRACK = SECTORS * SECTOR           # 5632 bytes of data a track
TRACKS = 160
DISK = TRACKS * TRACK              # 901120
WAR_SAVE_MARK_TRACK = 150         # a read-only mark for the war save format
WAR_SAVE_MARK = b"MARE NOX WAR 1"
WAR_SAVE_FIRST_TRACK = 151        # see war_save.h (two slots, two copies of two tracks each)
SAVE_TRACK = TRACKS - 1            # see save.h
SAVE_MARK = b"MARE NOX SAVE 1"
BOOT = 1024
DIRECTORY = 4096                   # 127 files; the loader reads it from byte 1024 (sectors 2 to 9 of track 0)
MAGIC = b"MNX1"
NAME_LEN = 16                      # at most 15 characters and a zero byte
ENTRY = 32
MAX_FILES = (DIRECTORY - 8) // ENTRY
STORED, PACKED = 0, 1


def init_save_track(disk):
    for track, mark in ((SAVE_TRACK, SAVE_MARK), (WAR_SAVE_MARK_TRACK, WAR_SAVE_MARK)):
        for sector in (0, 5):
            at = track * TRACK + sector * SECTOR
            disk[at:at + len(mark)] = mark


def round_up(n):
    return (n + SECTOR - 1) // SECTOR * SECTOR


def pack_file(name, data):
    """(name, packed bytes, unpacked size, method): packed only when that is shorter."""
    data = bytes(data)
    raw = name.encode("ascii")
    if not raw or len(raw) >= NAME_LEN or b"\0" in raw:
        raise ValueError("a file name is 1 to 15 characters: %r" % name)
    packed = lz.pack(data)
    if len(packed) < len(data):
        return name, packed, len(data), PACKED
    return name, data, len(data), STORED


def place(files, start):
    """Places packed files from start: returns (entries, image). entries: (name, offset, packed, unpacked, method)."""
    entries, image, at = [], bytearray(), start
    for name, packed, unpacked, method in files:
        entries.append((name, at, len(packed), unpacked, method))
        padded = packed + bytes(round_up(len(packed)) - len(packed))
        image += padded
        at += len(padded)
    return entries, bytes(image)


def directory(entries):
    """The directory block (DIRECTORY bytes) for the entries of place()."""
    if len(entries) > MAX_FILES:
        raise ValueError("the directory has room for %d files, not %d" % (MAX_FILES, len(entries)))
    block = bytearray(DIRECTORY)
    block[0:8] = MAGIC + len(entries).to_bytes(4, "big")
    for i, (name, offset, packed, unpacked, method) in enumerate(entries):
        at = 8 + ENTRY * i
        block[at:at + NAME_LEN] = name.encode("ascii").ljust(NAME_LEN, b"\0")
        for j, value in enumerate((offset, packed, unpacked, method)):
            block[at + NAME_LEN + 4 * j:at + NAME_LEN + 4 * j + 4] = value.to_bytes(4, "big")
    return bytes(block)


def read_directory(block):
    """The entries of a directory block: [(name, offset, packed, unpacked, method)]. Raises ValueError when it is not one."""
    if block[0:4] != MAGIC:
        raise ValueError("no directory")
    count = int.from_bytes(block[4:8], "big")
    if count > MAX_FILES:
        raise ValueError("a directory of %d files" % count)
    out = []
    for i in range(count):
        at = 8 + ENTRY * i
        name = block[at:at + NAME_LEN].split(b"\0")[0].decode("ascii")
        values = [int.from_bytes(block[at + NAME_LEN + 4 * j:at + NAME_LEN + 4 * j + 4], "big") for j in range(4)]
        out.append((name, *values))
    return out
