# Amiga sound

The PAL player uses Paula channels 0 through 2 for the three scored voices and channel 3 for effects. All 12 tunes and all 29 recipes from `web/sound-effects.js` are resident. The first 28 effect IDs keep their order and `night_begins` is last.

## Link and call

1. Run `python amiga/sound/convert.py <output-dir>` with NumPy installed. Compile `amiga/sound/music.c` and the generated `sound_data.c` with the game's freestanding C89 flags. Add `amiga/sound` and `<output-dir>` to the include path. Game code includes `music.h`, which includes the generated `sound_ids.h`.
2. Link `.chip.sound` to an even address in chip RAM and load it with the image. `amiga/boot/program.ld` does this at the game's A500 and A1200 boot bases. The other sound code, constants, and state are CPU-only and may be placed in any RAM.
3. With the sound vblank disabled, call `snd_start()` after the game's custom-chip DMA reset. Then call `snd_vblank()` once per PAL field in the vertical blank, or once in a loop synchronized to it. The player owns the four Paula DMA bits and turns off Paula period and volume attachment. It does not install an interrupt handler. Keep audio interrupts masked and acknowledge the game's vertical-blank interrupt through the existing handler.
4. From the main loop, call `snd_tune(SND_TUNE_...)`, `snd_effect(SND_FX_...)`, or `snd_volume(0..8)`. Requests are byte writes and the latest request of each kind takes effect in the next sound call. A new tune waits for the current pattern to finish, or starts on the next frame after a once-only tune ends. Asking for the current tune cancels a queued switch. `SND_NO_TUNE` silences the music at the next sound call. Volume zero mutes both music and effects without pausing playback. Disable the sound vblank before calling `snd_stop()` to release the audio DMA channels.

`python amiga/make.py sound` builds `amiga/built/sound.adf` and `sound-a1200.adf`. These disks run the scores and regularly fire effects without the game. The A500 disk reports per-tune timing to the Amiga CI harness. `python amiga/sound/timing.py <report>` checks the results. The counter reads CIA-A around each sound call, includes counter overhead and DMA restart delays, and converts E-clock counts to CPU cycles at 10 cycles per E-clock. It uses one full pass and one loop pattern or 60 release frames for each tune, with a round-robin effect request every 37 frames. The budgets are 4,250 cycles per frame on average and 11,349 at peak.

## Measured A500 timing

The headless PAL A500 run used 512 KB of chip RAM, 512 KB of slow RAM and AROS. It kept the display DMA off. The calibration loop took 1,029 E-clock ticks including the timer reads. The highest measured average was 3,815.4 cycles and the highest peak was 9,090 cycles. Score sizes below exclude shared phrases and waves, which are counted once in the resident total. [GitHub Actions run 52272750591](https://github.com/kblood/MareNox/actions/runs/52272750591).

| Tune | Score bytes | Mean cycles | Peak cycles | Reference test |
|---|---:|---:|---:|---|
| briefing | 814 | 3,140.2 | 8,780 | Pass |
| defeat | 482 | 2,997.9 | 8,760 | Pass |
| mandate-battle | 774 | 3,313.1 | 8,780 | Pass |
| mandate-calm | 806 | 3,213.3 | 8,780 | Pass |
| mandate-victory | 356 | 3,149.2 | 8,770 | Pass |
| quorum-battle | 982 | 3,815.4 | 9,070 | Pass |
| quorum-calm | 806 | 3,111.7 | 8,780 | Pass |
| quorum-victory | 590 | 3,644.1 | 8,900 | Pass |
| remnant-battle | 1,058 | 3,532.0 | 8,770 | Pass |
| remnant-calm | 1,098 | 3,196.2 | 8,770 | Pass |
| remnant-victory | 334 | 3,129.9 | 8,760 | Pass |
| title | 3,310 | 3,450.4 | 9,090 | Pass |

## Memory in the game

Only `.chip.sound` (11,508 bytes) needs chip RAM. The A500 war program reserves 226,736 bytes starting at `$40000`. Adding the entire resident sound bank there would exceed the 512 KB chip ceiling. Link and load the CPU-only constants from `sound_data.o` (`.rodata`) in slow RAM at `$C00000`. The A1200 boot image starts at `$100000` in its 2 MB of chip RAM.

## Bank format

The converter runs the score's three voices against the PAL SID registers and resolves each frame to Paula's wave address, sample length, period and volume. The foreground code sends song and effect requests and the vblank code decodes those register commands. Preparing the commands at build time keeps ADSR, pulse width, filter movement, arpeggio, slide and vibrato calculations out of the vblank. The converter keeps each instrument's cycle length stable where it can and selects longer samples at low pitches to cap the Paula period at 511. The player writes pitch changes every frame and counts the time spent programming the other channels toward the DMA restart delay. Four pulse widths and four low-pass bands use Fourier-prepared waves. Noise uses a two-cycle prepared table and triangle ring uses a bell-like sample.

Each song has a six-byte header of big-endian offsets to the end of its pattern directory, the repeat entry and the first tail entry. A zero tail offset denotes a looping tune. Each entry begins with its frame count, followed by three track offsets for a tune or one for an effect. A track is a list of offsets into the shared command bank. Each offset selects up to sixteen frames for one voice. Identical command phrases are stored once across all scores, and identical track lists are stored once per score. The playback order preserves the scored pattern boundaries. The compiler runs looping scores through the loop point to preserve carryover from the intro. A once-only score's tail encodes release or the held chord.

In a phrase, byte `0..64` sets volume for this frame, `65..127` holds for 1 to 63 frames, and `$80..$9F` is a change mask. Bits 0 through 3 carry an even wave offset (word), the base-2 exponent of the length in words (byte), a period (word), and a volume (byte), in that order. Bit 4 marks a score note start. The first command of a pattern supplies enough state to enter it after loading another tune. The sound bank stores the full-volume envelopes, and the player scales those levels when the game sets volume `0..8`.

The sound build uses 56,088 resident bytes, including 11,508 bytes of chip waves and 42,644 bytes of CPU-only generated data. The link needs no C library or compiler runtime helpers. The disk builder checks allocated ELF sections against the 60,000-byte budget, including a 256-byte stack allowance.

## Reference comparison

Run `python amiga/sound/paula.py` with NumPy, SciPy and a host C89 compiler. Add `--wav --out <dir>` to save both renders without opening a player. The test compares decoded note events with the reference row schedule. It reads the actual DMA enable, sample offset, length, volume and period writes. It checks every volume register against the prepared gain applied to the reference renderer's in-frame RMS envelope. Each audible frame's period is checked against the SID frequency register, including arpeggios, slides, vibrato, releases and noise clock changes. Notes whose gates leave the reference envelope at zero are checked for silence. The audio check compares per-voice RMS over 100 ms in the same 20 Hz–3.3 kHz band, with the original 3 dB mean and 6 dB 95th-percentile contour limits after per-voice gain alignment. It also requires the absolute gain difference of each voice to stay within 3 dB.

The SID models sample-rate ADSR, pulse width, oscillator ring and per-voice routing into one global filter. Paula holds one volume per frame, and its DMA sample reload takes effect at the loop boundary. The filter movement selects prepared low-pass variants and adjusts gain. The bank uses four duty steps, AC-coupled pulse shapes and prepared ring and noise. A tune switch starts with the new score's voice state at the pattern boundary. The shipped recipes use low-pass filtering. The converter rejects oscillator sync and other filter modes. The Amiga uses all three tune voices during effects. Physical output uses Paula's fixed stereo channels and the machine's analog output path, while the comparison WAV is mono.

Paula DMA timing and the minimum period follow the *Amiga Hardware Reference Manual*, [Audio Hardware](https://www.theflatnet.de/pub/cbm/amiga/AmigaDevDocs/hard_5.html). The host model follows its block reload and restart timing. CI measures time in vAmiga. Physical-machine listening and timing require an Amiga.
