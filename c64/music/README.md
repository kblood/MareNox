# C64 music player (SID)

`tools/music.py data64` encodes a score for `music.s`. The cartridge puts the player at `$8000` and the tune at `$A000` in each music bank. `tools/music.py sid` uses the same player and encoding in a PAL PSID that loads at `$1000`. The score syntax is in [Music](../../docs/MUSIC.md).

## Player entries

| Entry | Input | Effect |
|---|---|---|
| `music_start` | A, X = tune address, low then high | Clears the voice and filter records and starts the first pattern. |
| `music_change` | A, X = tune address | Switches after the current pattern, or immediately if the tune ended. Ignored after `music_stop`. |
| `music_frame` | None | Advances one PAL frame and updates the SID at `$D400`–`$D418`. |
| `music_stop` | None | Clears the player's gates and volume. Later frame calls leave the SID alone. |
| `music_borrow3` | A = frames | Gives the game voice 3 for that many frames. The voice's music state still advances. The player writes its ADSR again when voice 3 returns. |

At speeds 3 and up, voices 1, 2 and 3 read their track on frames 0, 1 and 2 of the row. At speed 2, all three read on frame 0. Frequency, pulse and control are written every frame, and ADSR is written at note starts and after a borrow.

## Packed tune layout

Words are little-endian byte offsets from the start of the tune.

- The 16-byte header contains speed, rows, volume, flags (bit 0 means once), loop entry and play count at bytes 0–5, and instrument count at byte 7. The words at 10 and 12 point to the instrument address table and play list. Bytes 6, 8–9 and 14–15 are reserved.
- The fine frequency table starts at byte 16 and uses 3,104 bytes. Its 97 × 16 words are indexed by `16 * note + fraction`, where the fraction counts sixteenths of a semitone. The table has the same values as the row format.
- Each play entry contains three words, one offset per voice. Identical encoded tracks share their offset across patterns and voices. Each track represents the number of rows in the header. The player resets its three byte cursors at each pattern boundary.
- A track byte `$80`–`$BF` represents 1–64 empty rows. Byte `$00` releases the voice. Byte `1 + note` starts a note and is followed by twice the instrument index and the gate duration in frames. A track occupies at most 192 bytes.
- The instrument address table has one word per instrument. Each instrument has a 22-byte header followed by wave controls and signed arpeggio offsets. The layout follows the row format with these C64 fields prepared by the encoder:

  | Byte | C64 value |
  |---|---|
  | 2 | Offset just past the wave list, also the first arpeggio offset |
  | 3 | Offset just past the arpeggio list, or zero when absent |
  | 4 | Arpeggio offset to use when the list ends |
  | 6 | Pulse start high byte, with bit 7 set if the first step is downward |
  | 20 | Filter resonance shifted into the upper nibble |
  | 21 | Bit 0 for a round filter walk, bit 7 for a downward first step |

The assembler caches an instrument's parameters in each voice and reads the wave and arpeggio lists from ROM. The last filter instrument to start in a frame controls the filter.

## Memory and verification

The linker reserves 8,192 ROM bytes at `$8000` and 512 RAM bytes at `$0400`. The current player uses 3,699 ROM bytes, 178 RAM bytes and 28 zero-page bytes starting at `$E0` in the cartridge. The title tune uses 6,424 of the 8,192 bytes at `$A000`.

`python tools/music.py --selftest` compares all 25 SID registers against the Python row-format model. It runs each tune for at least 1,500 frames and through its first pass and two further pattern lengths. The feature and stress fixtures cover both note-read schedules and tune changes before and after a once-only tune ends. A separate title run borrows voice 3 across pattern boundaries, crosses the loop and changes tune. The test checks stop and the first frame after stop, and enforces 1,400 mean and 2,200 worst cycles for each run. These checks use the llvm-mos CPU simulator and produce no audio.
