# c64/lib: parts of bevy-retro for the Mare Nox C64 view

Copied on 2026-12-28 from bevy-retro, origin/main at commit 1049ba8, read with `git show origin/main:<path>`. bevy-retro is ours
(kblood); it is MIT or Apache-2.0, as is Mare Nox. The licence texts are the ones in this repository's root (`LICENSE-MIT`,
`LICENSE-APACHE`).

| Here | From bevy-retro | Change |
|---|---|---|
| `start/boot.s` | `c64/run/start/boot.s` | none: EasyFlash start, copies the banks to $0800 and jumps to `begin` |
| `copy/copy.s` | `c64/run/copy/copy.s` | none: `cart_copy(to, bank, at, n)`, bytes out of any bank |
| `run.h` | `c64/run/run.h` | the declarations of the parts not copied here are left out (`cart_mapped`, `cart_people`, `cart_cells`, `cart_restore`, `put_letter`, `mul16`, `div32`, `flash_erase`, `flash_write`); what is left is the types, `REG`, `BANK`, `SEE`, `bank_now` and `cart_copy` |
| `mos.py` | `c64/test/mos.py` | none: builds with llvm-mos and reads its symbols |
| `vice.py` | `c64/test/vice.py` | a stand-in KERNAL (`roms`) gets a CHROUT at $FFD2 that returns: llvm-mos's start prints through it |
| `cart.py` | `c64/cart/src/lib.rs`, `Banks::crt` | ported to Python: writes the .crt file from 64 banks |

What the view does not take: the sprite, sound, input, scroll, flash and figure parts of bevy-retro (the view has its own
raster interrupt in `c64/game/low.s`).
