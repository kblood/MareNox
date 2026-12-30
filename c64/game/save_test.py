#!/usr/bin/env python3
"""Play Save and Continue on the small C64, including a power cycle."""
import struct
import zlib

from test import FIRE, GUARD, NONE, OUT, PICTURE, Player, check, FAULTS, poke, seed_armies

SIDE = ("Quorum", "Mandate", "Remnant")
PAL_HZ = 50 * PICTURE
METADATA = 12
FIELDS = tuple((at, n) for at, n in struct.iter_unpack("<HH", (OUT / "savefields.bin").read_bytes()) if n)


def state(p):
    return b"".join(bytes(p.ram[at:at + n]) for at, n in FIELDS)


def stop(p, name, seconds):
    assert p.m.run(int(seconds * PAL_HZ), p.sym[name]) == 2, f"{name} did not run, PC {p.pc:04x}"


def press_to(p, x, y, name, seconds=4):
    p.to(x, y)
    p.joy(FIRE, 3)
    p.joy(0)
    stop(p, name, seconds)


def clear_radio(p):
    if p.at("radio_time"):
        p.press(100, 184)


def start_save(p):
    clear_radio(p)
    press_to(p, 146, 172, "save_swap")


def guard(p):
    assert bytes(p.ram[GUARD:GUARD + 16]) == b"\xa5" * 16


def finish_save(p, side, shot=False):
    end = p.sym["__data_start"]
    before = bytes(p.ram[0x800:end])
    start = p.cycles
    p.m.frames(2)
    assert p.text(1).startswith(("Gemmer", "Saving"))
    if shot:
        p.snap("save-saving")
        # Writing a byte holds the interrupts back; the split must still give the panel its letters. Eight lines of slack.
        panel = bytes(p.m.dots)[168 * 320:]
        frames = bad = 0
        while p.m.run(PICTURE, p.sym["save_swap_done"]) != 2:
            frames += 1
            bad += bytes(p.m.dots)[168 * 320:] != panel
            assert frames < 25 * 50, "save_swap_done did not come"
        check(frames > 20 and bad <= frames // 20, f"{side}: the panel is whole while saving ({bad} of {frames} pictures bad)")
    else:
        stop(p, "save_swap_done", 25)
    seconds = (p.cycles - start) / PAL_HZ
    check(bytes(p.ram[0x800:end]) == before, f"{side}: every program byte restored")
    guard(p)
    check(p.wait(lambda: p.at("save_status") == 1 and p.text(1).startswith(("Gemt", "Saved")), 1),
          f"{side}: {p.text(1)[:24].strip()} after {seconds:.2f} s")
    if shot:
        p.snap("save-saved")


def at_tick(p, tick):
    """Take a snapshot after the view, mission and music have processed this rules tick. A war that is won first
    stops its ticks: the snapshot then is taken at that tick, and the reloaded war must stop at the same one."""
    for _ in range(610):
        p.m.run(1)
        stop(p, "tick_done", 2)
        if p.word("g_tick") == tick or p.at("g_won") != NONE:
            return state(p)
    raise AssertionError(f"tick {tick} did not come")


def same_rom(before, after):
    return before[:48 * 16384] == after[:48 * 16384] and all(
        before[i + 8192:i + 16384] == after[i + 8192:i + 16384] for i in range(48 * 16384, len(before), 16384))


def start_mission(side):
    p = Player(side=side, war=0)
    clear_radio(p)
    # Give the Quorum time to raise its hive and hatch a worker.
    if side == 0:
        p.menu(1)
        p.press_tile(7, 23)
        assert p.wait(lambda: bool(p.units()), 45)
    if side == 1:
        p.m.frames(3500)   # nearer to the first timed reinforcements
    clear_radio(p)
    spots = (((6, 24), (7, 24), (8, 24)), ((6, 22), (6, 20), (8, 22)), ((20, 4), (19, 5), (21, 5)))[side]
    for tx, ty in spots:
        x, y = p.tile(tx, ty)
        if not (4 <= x < 156 and 8 <= y < 152):
            continue
        for i in range(p.at("n_items")):
            if p.at("item_do", i) != 1:
                continue
            p.menu(i)
            if p.at("placing") != NONE:
                p.press_tile(tx, ty)
            if any(p.at("b_left", b) for b in p.blds()):
                break
        if any(p.at("b_left", b) for b in p.blds()):
            break
    if not any(p.at("b_left", b) for b in p.blds()):
        # Set the last player building back to its construction state where the map blocked a new one.
        poke(p, "b_left", max(p.blds()), 80)
    clear_radio(p)
    for u in p.units():
        if not p.at("v_on", u):
            continue
        x, y = p.tile(p.at("u_x", u), p.at("u_y", u))
        if 4 <= x < 151 and 8 <= y < 152:
            p.press(x, y)
            p.press(min(x + 40, 154), max(y - 24, 8))
            break
    if not any(p.at("u_mode", u) for u in p.units()):
        u = next(iter(p.units()))
        poke(p, "u_mode", u, 1)
        poke(p, "u_tx", u, p.at("u_x", u) + 6)
        poke(p, "u_ty", u, p.at("u_y", u) - 3)
    return p


def round_trip(side):
    name = SIDE[side]
    p = start_mission(side)
    rom = p.flash
    start_save(p)
    tick, raw = p.word("g_tick"), state(p)
    clock = p.word("sec_left")
    camera = p.at("vx"), p.at("vy")
    mood, tune = p.at("was_war"), p.at("tune_bank")
    fog = bytes(p.ram[p.sym["s_fog"]:p.sym["s_fog"] + 256])
    check(p.at("g_mission") == 1 and p.word("g_limit") and 0 in fog and any(v >= 2 for v in fog)
          and any(p.at("u_mode", u) for u in p.units())
          and any(p.at("b_left", b) for b in p.blds()), f"{name}: timed mission, fog, units under orders and construction")
    finish_save(p, name, shot=side == 0)
    flash = p.flash
    check(same_rom(rom, flash), f"{name}: only the low chip in the save sectors changed")
    after = at_tick(p, tick + 600)
    q = Player(flash=flash)
    check(q.at("save_status") == 1 and "Fortsæt" in q.text(4) and "Opgave 1" in q.text(4),
          f"{name}: title shows {q.text(4)}")
    if side == 0:
        q.snap("save-continue")
    q.to(44, 196)
    q.joy(FIRE, 3)
    q.joy(0)
    t = q.cycles
    stop(q, "resume_done", 6)
    seconds = (q.cycles - t) / PAL_HZ
    check(state(q) == raw and (q.at("vx"), q.at("vy")) == camera and q.word("sec_left") == clock
          and q.at("was_war") == mood and q.at("tune_bank") == tune,
          f"{name}: core, camera, clock and music restored in {seconds:.2f} s")
    resumed = at_tick(q, tick + 600)
    check(resumed == after, f"{name}: after 600 ticks checksum {zlib.crc32(after):08x} / {zlib.crc32(resumed):08x}")
    guard(q)
    if side == 0:
        q.snap("save-resumed")
        for _ in range(2):
            start_save(q)
            finish_save(q, name)
        tick = q.word("g_tick")
        q.m.frames(500)
        check(q.word("g_tick") - tick >= 85, f"{name}: {q.word('g_tick') - tick} ticks in 10 s after two saves")
    return flash, raw


def record(kind, seq, payload):
    data = struct.pack("<BHH", kind, seq, len(payload)) + payload
    total = 0
    for b in data:
        total = (((total << 1) | (total >> 15)) + b) & 0xFFFF
    return data + struct.pack("<H", 0xFFFE if total == 0xFFFF else total)


def plant(flash, num, data):
    for bank, offset in enumerate(range(0, len(data), 8192), 48 + num * 8):
        chunk = data[offset:offset + 8192]
        flash[bank * 16384:bank * 16384 + len(chunk)] = chunk


def failures(flash, raw):
    data = b"".join(flash[b * 16384:b * 16384 + 8192] for b in range(48, 56))
    assert data[0] == 1
    n = int.from_bytes(data[3:5], "little")
    payload = data[5:5 + n]
    damaged = bytearray(flash)
    damaged[48 * 16384 + 100] ^= 1
    p = Player(flash=bytes(damaged))
    assert p.wait(lambda: "Gemt spil er skadet." in p.text(1), 2)
    check(p.at("save_status") == 2, f"damaged record: {p.text(1)}")
    newer = bytearray(payload)
    newer[METADATA + 4] = 2 ^ 0xFF
    image = bytearray(flash)
    plant(image, 0, record(1, 1, newer))
    p = Player(flash=bytes(image))
    p.menu(6)
    assert p.wait(lambda: "Gemt i en anden udgave" in p.text(1), 6)
    check(p.at("demo") == 1 and p.at("save_status") == 3, f"other version: {p.text(1)}")
    p.snap("save-version")
    p = Player(side=0, war=0)
    start_save(p)
    p.m.no_write(True)
    t = p.cycles
    stop(p, "save_swap_done", 2)
    seconds = (p.cycles - t) / PAL_HZ
    ok = p.wait(lambda: "Kassetten svarer ikke." in p.text(1), 2)
    check(ok, f"read-only cartridge in {seconds:.2f} s: {p.text(1)}")
    # Force rollover after a whole war. Then cut in the erase and at points in the streamed replacement.
    image = bytearray(flash)
    past = len(payload) + 7
    plant(image, 0, record(1, 2, payload) + record(3, 3, bytes(61000 - past)))
    plant(image, 1, record(2, 1, bytes([1, 1, 2, 0, 0, 0])))
    p = Player(flash=bytes(image), side=0, war=0)
    start_save(p)
    stop(p, "save_swap_done", 25)
    programs = p.m.programs
    cuts = [(1, 1)] + [(0, n) for n in (1, 3, 7, *(programs * i // 9 for i in range(1, 9)))]
    for kind, at in cuts:
        p = Player(flash=bytes(image), side=0, war=0)
        start_save(p)
        p.m.cut(kind, at)
        assert p.m.run(25 * PAL_HZ, p.sym["save_swap_done"]) == 3, (kind, at)
        p = Player(flash=p.flash)
        assert p.at("comp_level") == 2, (kind, at)
        press_to(p, 44, 196, "resume_done", 6)
        assert state(p) == raw, (kind, at)
    check(True, f"all {len(cuts)} cuts in the erase and the replacement keep the old war and settings")


def progress():
    p = Player()
    p.menu(3)       # English
    p.menu(4)       # free war
    for _ in range(2):
        p.menu(5)
        p.m.frames(30)
    p = Player(flash=p.flash, side=0, war=0)
    poke(p, "g_won", 0, 0)
    p.m.frames(60)  # victory writes before the next button press
    p = Player(flash=p.flash)
    check(p.at("lang") == 0 and p.at("comp_level") == 2 and p.at("progress", 3) == 1,
          "language, free-war level and a victory persist without a save command")


def rejected_eapi():
    p = Player()
    flash = bytearray(p.flash)
    # A replacement EAPIInit that rejects this chip. The game must restore its code window
    # before falling back to the native driver.
    flash[0x3814:0x3817] = b"\xea\x38\x60"  # nop; sec; rts
    p = Player(flash=bytes(flash), side=0, war=0)
    start_save(p)
    finish_save(p, "rejected EasyAPI patch")


def rich_war():
    p = Player()
    p.menu(3)
    p.m.frames(30)
    p.menu(4)
    p.menu(5)
    p.m.frames(30)
    p.menu(1)
    p.m.frames(50)
    poke(p, "g_ai", 0, 1)
    seed_armies(p)
    for _ in range(90):
        for i in (0, 1):
            for name, value in (("g_sand", 3000), ("g_he4", 2000)):
                poke(p, name, 2 * i, value)
                poke(p, name, 2 * i + 1, value >> 8)
        p.m.frames(500)
        units = len(p.units()) + len(p.units(1))
        if units >= 30:
            break
    check(units >= 30 and p.at("g_won") == NONE and p.at("a_level", 1) == 1,
          f"rich free war at normal: {units} units at tick {p.word('g_tick')}")
    start_save(p)
    tick = p.word("g_tick")
    finish_save(p, "rich free war")
    p.snap("save-english")
    flash = p.flash
    after = at_tick(p, tick + 600)
    p = Player(flash=flash)
    assert p.wait(lambda: "Continue" in p.text(4), 2)
    check("Free war" in p.text(4), f"English title shows {p.text(4)}")
    p.snap("save-continue-english")
    press_to(p, 44, 196, "resume_done", 6)
    resumed = at_tick(p, tick + 600)
    check(after == resumed, f"rich free war: after 600 ticks checksum {zlib.crc32(after):08x} / {zlib.crc32(resumed):08x}")
    guard(p)


if __name__ == "__main__":
    for side in range(3):
        flash, raw = round_trip(side)
        if side == 0:
            quorum = flash, raw
    failures(*quorum)
    progress()
    rich_war()
    rejected_eapi()
    print("all well" if not FAULTS else f"{len(FAULTS)} faults")
    raise SystemExit(bool(FAULTS))
