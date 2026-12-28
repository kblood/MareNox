MARE NOX - DOS version. Licences: MIT or Apache-2.0, see the repository (LICENSE-MIT, LICENSE-APACHE).
Contents: MARENOX.EXE (the program, flat 32-bit code), MARENOX.DAT (the pictures, sounds, words and story:
keep it in the same folder as the program).
This product uses DOS/32 Advanced DOS Extender technology.

Needs a 486 with 8 MB and VGA (mode 13h). A mouse driver (int 33h) and a Sound Blaster (BLASTER variable
set) are optional.

Run:    MARENOX               sound, mouse, the timer at 200 Hz
        MARENOX -mute         no sound card is used
        MARENOX -bench 300    300 pictures as fast as the machine can make them; prints the time
        MARENOX -script FILE  plays a script and writes PNG pictures (for tests, see docs/DOS.md)

Keys: arrows, ENTER, SPACE, ESC, TAB, CTRL, SHIFT, letters and digits.
