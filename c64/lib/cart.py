"""EasyFlash cartridge file (.crt) from 64 banks of 16 KB, as bevy-retro's cart crate writes it.

Port of `Banks::crt` in c64/cart/src/lib.rs of bevy-retro (origin/main 1049ba8, MIT or Apache-2.0).
Bank 0 lower half lies at $8000, its upper half at $E000 (the CRT chip address $A000 is how the file
names it). Each half that is not all $FF is written as one flash chip packet, kind 2."""

BANK = 0x4000
WINDOW = 0x8000
COUNT = 64


def crt(banks, title):
    """banks: a list of up to 64 byte strings, each at most BANK long; the rest are erased ($FF).
    Returns the bytes of the file."""
    if len(banks) > COUNT or any(len(b) > BANK for b in banks):
        raise ValueError("no such cartridge")
    out = bytearray(b"C64 CARTRIDGE   ")
    out += (0x40).to_bytes(4, "big")
    # Version 1.0, hardware 32 (EasyFlash); at the start EXROM is off and GAME on.
    out += bytes([1, 0, 0, 32, 1, 0, 0, 0, 0, 0, 0, 0])
    name = "".join(c.upper() if ord(c) < 128 else "?" for c in title)[:31].encode("ascii")
    out += name
    out += bytes(0x40 - len(out))
    for nr in range(COUNT):
        bank = bytes(banks[nr]) if nr < len(banks) else b""
        bank = bank + b"\xff" * (BANK - len(bank))
        for half in range(2):
            part = bank[half * BANK // 2 : (half + 1) * BANK // 2]
            if part == b"\xff" * len(part):
                continue
            out += b"CHIP"
            out += (0x10 + len(part)).to_bytes(4, "big")
            # Kind 2: flash; bank; load address; size.
            for word in (2, nr, WINDOW + half * 0x2000, len(part)):
                out += word.to_bytes(2, "big")
            out += part
    return bytes(out)
