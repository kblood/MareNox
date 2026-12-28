"""Builds the store's test firmware (store_test.c with c64/game/store.c and the flash driver) as a cartridge:
python c64/test/store_cart.py. Built into c64/test/built: store_test.crt and store_test.sym. store_test.py tests it."""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
GAME = HERE.parent / "game"
OUT = HERE / "built"
sys.path[:0] = [str(GAME), str(HERE.parent / "lib")]
import build  # noqa: E402
from cart import crt  # noqa: E402

BANK = 0x4000


def make():
    """Returns the cartridge's path and the firmware's symbols."""
    OUT.mkdir(exist_ok=True)
    build.OUT = OUT
    image, sym = build.program("store_test", {}, GAME / "link.ld",
                               [HERE / "store_test.c", GAME / "store.c", GAME / "flash.c", GAME / "flash.s", HERE / "store_low.s"],
                               "-Os", "-fdata-sections", "-I", GAME, "-I", GAME.parent / "core")
    full = image.ljust(0xB800, b"\0")
    if len(full) != 0xB800:
        raise SystemExit(f"the firmware has {len(image)} bytes: it must lie in $0800 to $BFFF")
    boot = build.boot(begin=sym["_start"], begin_film=sym["_start"], BANK_FILM=0)
    banks = [full[:0x2000] + boot, full[0x2000:0x6000], full[0x6000:0xA000], full[0xA000:]]
    banks += [b"\xff" * BANK] * (build.FLASH_DRV_BANK - len(banks))
    banks.append(build.flash_driver().ljust(BANK, b"\xff"))
    banks += [build.save_bank()] * (64 - len(banks))
    path = OUT / "store_test.crt"
    path.write_bytes(crt(banks, "STORE TEST"))
    print(f"store test: firmware {len(image)} bytes, memory to ${sym['__bss_end']:04x}")
    return path, sym


if __name__ == "__main__":
    make()
