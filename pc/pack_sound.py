#!/usr/bin/env python3
"""Sound for pc/snd.c: the tunes (music/*.mus, docs/MUSIC.md) and the effects (the recipes of web/sound-effects.js) as bytes,
and the chip's tables. pc/pack.py calls files(). All numbers little endian; pc/snd.c reads exactly this layout.

  snd_freq   97 * 16 words: the chip's frequency for pitch n + k/16 half tones (tools/music.py fine_table, A-4 = 440 Hz),
             then 256 words: the filter's cut-off in Hz for each cut value 0..255 (30 * 2^(cut/255*8), at most 7680).
  snd_tunes  a blob: count (u32), then per tune name (16 bytes, zero-padded), offset and size (u32, from the start of the blob),
             then the tunes.
  snd_fx     the same, for the effects, in the order of web/sound-effects.js.

A tune blob has the header of c64/music/README.md without its frequency table (that is in snd_freq):
  [0] speed  [1] rows  [2] volume  [3] flags (bit 0: once)  [4] loop  [5] play list length  [6] patterns  [7] instruments
  [8] word: pattern address table   [10] word: instrument address table   [12] word: play list   [14] word: 0
  then the pattern table (one word a pattern), the instrument table (one word an instrument), the play list (one byte an entry),
  the patterns (rows of 9 bytes: 3 cells of note code, instrument, gate frames) and the instruments (tools/music.py inst_bytes).
  Addresses are offsets from the start of the tune. The same as tools/music.py encode(), minus the frequency table.

Usage: python pc/pack_sound.py          prints the sizes (the whole sound must stay below 300 KB)."""
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path[:0] = [str(ROOT / "tools")]
import music  # noqa: E402  (tools/music.py: the parser, the encoder's instrument bytes, the chip's table)

LIMIT = 300000
FREQ_AT_HEADER = 16


def freq_words():
    top, steps = music.freq_tables()
    fine = music.fine_table(top, steps)
    cut = [min(7680, round(30 * 2 ** (c / 255 * 8))) for c in range(256)]
    return struct.pack("<%dH" % (len(fine) + len(cut)), *fine, *cut)


def tune_blob(t):
    npat, ninst = len(t.pattern_order), len(t.inst_order)
    pat_index = {n: k for k, n in enumerate(t.pattern_order)}
    inst_index = {n: k for k, n in enumerate(t.inst_order)}
    ptab = FREQ_AT_HEADER
    itab = ptab + 2 * npat
    play = itab + 2 * ninst
    pos = play + len(t.play)
    pat_offs, pat_blobs = [], []
    for name in t.pattern_order:
        blob = bytearray()
        for row in t.patterns[name].rows:
            for code, inst, gl in row:
                blob += bytes([code, inst_index[inst] if inst else 0, gl])
        pat_offs.append(pos)
        pat_blobs.append(bytes(blob))
        pos += len(blob)
    inst_offs, inst_blobs = [], []
    for name in t.inst_order:
        blob = music.inst_bytes(t.instruments[name])
        inst_offs.append(pos)
        inst_blobs.append(blob)
        pos += len(blob)
    head = bytes([t.speed, t.rows, t.volume, 1 if t.once else 0, 0 if t.once else t.loop, len(t.play), npat, ninst])
    head += struct.pack("<HHHH", ptab, itab, play, 0)
    data = head + b"".join(struct.pack("<H", o) for o in pat_offs) + b"".join(struct.pack("<H", o) for o in inst_offs)
    data += bytes(pat_index[n] for n, _ in t.play) + b"".join(pat_blobs) + b"".join(inst_blobs)
    assert len(data) == pos, (len(data), pos)
    return data


def parse_checked(text, what):
    t = music.parse(text)
    if t.faults:
        raise SystemExit(f"{what}: {t.faults}")
    return t


def directory(items):
    """items: [(name, bytes)] -> one blob: count, the entries, then the bodies."""
    at = 4 + 24 * len(items)
    table, body = b"", b""
    for name, data in items:
        assert len(name.encode()) < 16, name
        table += name.encode().ljust(16, b"\0") + struct.pack("<II", at + len(body), len(data))
        body += data + bytes(-len(data) % 4)
    return struct.pack("<I", len(items)) + table + body


def tunes():
    out = []
    for path in sorted((ROOT / "music").glob("*.mus")):
        text = path.read_text(encoding="utf-8")
        out.append((path.stem, tune_blob(parse_checked(text, path.name))))
    return out


# The effects: the same objects as web/sound-effects.js EFFECTS, read from its text (one entry a line).
ENTRY = re.compile(r"^\s*(\w+): \{ speed: (\d+), volume: (\d+), inst: \[(.*?)\], rows: \[(.*?)\] \}")


def effects_text():
    out = []
    for line in (ROOT / "web" / "sound-effects.js").read_text(encoding="utf-8").splitlines():
        m = ENTRY.match(line)
        if not m:
            continue
        name, speed, volume = m.group(1), int(m.group(2)), int(m.group(3))
        inst = re.findall(r"'([^']*)'", m.group(4))
        rows = re.findall(r"'([^']*)'", m.group(5))
        note = lambda c: f"{c} x" if re.match(r"^[A-G][#-][0-7]$", c) else c   # noqa: E731
        text = [f"tune {name}", f"speed {speed}", f"rows {len(rows)}", "once", f"volume {volume}",
                "instrument x", *[f"  {x}" for x in inst], "end",
                "pattern A", *[f"  {note(c)} | ... | ..." for c in rows], "end",
                "play A"]
        out.append((name, "\n".join(text) + "\n"))
    return out


def files():
    fx = [(name, tune_blob(parse_checked(text, name))) for name, text in effects_text()]
    return {"snd_freq": freq_words(), "snd_tunes": directory(tunes()), "snd_fx": directory(fx)}


def main():
    total = 0
    for name, data in files().items():
        print(f"{name}: {len(data)} bytes")
        total += len(data)
    for name, data in tunes():
        print(f"  tune {name}: {len(data)}")
    for name, text in effects_text():
        print(f"  effect {name}: {len(tune_blob(parse_checked(text, name)))}")
    print(f"all sound: {total} bytes, limit {LIMIT}")
    if total >= LIMIT:
        raise SystemExit("too big")


if __name__ == "__main__":
    main()
