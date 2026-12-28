MARE NOX - DOS version
======================

A war for the Moon: three sides, one map, one shadow that moves.

Files in this zip (keep them together in one folder):
  MARENOX.EXE   the program (32-bit code, DOS/32 Advanced DOS Extender)
  MARENOX.DAT   the pictures, the letters, the music and the story; the program needs it beside it
  README.TXT    this file

Licences: Mare Nox is MIT or Apache-2.0, as you like (see the repository). This product uses DOS/32
Advanced DOS Extender technology.

What it needs
  - a 486 with 8 MB of memory; the program is planned to use at most 4 MB (see docs/DOS.md for the figure)
  - VGA, mode 13h (320 x 200, 256 colours)
  - a mouse driver (int 33h): the war is played with the pointer
  - optional: a Sound Blaster 8 bit (BLASTER variable set, for example SET BLASTER=A220 I7 D1 H5 T6);
    without one the game is silent, like -mute

Start
  MARENOX               sound, mouse, the timer at 200 Hz
  MARENOX -mute         no sound card is used
  MARENOX -bench 300    300 pictures as fast as the machine can make them; prints the time of a picture

  Start line for a MiSTer ao486 (see docs/DOS.md): cd to the folder with the files, then run
      MARENOX

Saved games are NOX1.SAV, NOX2.SAV, NOX3.SAV and NOXAUTO.SAV; progress and settings are in MARENOX.SAV.
All of them are written beside the program.

Keys (as in the Windows and Linux program; not yet tried on a real 486 keyboard)
  arrows or W A S D   scroll the map
  p             pause
  + and -       speed of the war
  1 to 9        set a control group (Ctrl + number), recall it (number)
  a             attack: what is ordered next is an attack
  ESC           leave a choice first; with nothing chosen, the war menu (go on, leave the war, give up);
                in the leave box (Save and leave, Leave, Go on) Esc is Go on
  ENTER, arrows in menus, choose and move in a menu

Mouse
  left button   select a unit or a building (drag a box to select several); on the ground: move;
                on an enemy: attack. A building is placed from its panel: pick it, then click the ground.
  right button  order the chosen units there (or cancel a building or aim being placed)
  The mouse is needed to play a war. Without one only the menus can be used; this is not tested yet.

Packages and checks
  The same pictures are checked against the Windows and Linux programs (see the repository, docs/DOS.md).
