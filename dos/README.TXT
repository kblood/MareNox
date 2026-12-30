MARE NOX 0.2.1 - DOS
====================

ENGLISH

A war for the Moon: three sides and a shadow that never stops.

Files (keep them together in one folder):
  MARENOX.EXE  the program (32-bit code, DOS/32 Advanced DOS Extender)
  MARENOX.DAT  pictures, letters, tunes and story; beside the program
  README.TXT   this file
  LICENCES\    the licences, with 8.3 names:
               WATCOM.TXT (Open Watcom), DOS32A.TXT (DOS/32A),
               MIT.TXT and APACHE.TXT (Mare Nox)

This product uses DOS/32 Advanced DOS Extender technology.
Mare Nox is MIT or Apache-2.0, as you like.

What it needs
  - a 486 with 8 MB of memory. The program plans to use at most 4 MB;
    that is not measured on a real 486 yet.
  - VGA, mode 13h (320 x 200, 256 colours)
  - a mouse driver (int 33h). The war is played with the mouse.
  - optional: a Sound Blaster 8 bit (BLASTER set, for example
    SET BLASTER=A220 I7 D1 H5 T6). Without a card the game is silent.
  Run on a MiSTer FPGA (its 486 core), without its mouse and sound. Not
  run on a real 486 yet.

Start
  MARENOX               with sound, mouse and the timer
  MARENOX -mute         without sound
  MARENOX -dk           the keys of a Danish keyboard (see Keys)
  MARENOX -bench 300    times 300 pictures and prints the time of one
  Esc in a war gives the war menu: go on, the task (in a mission), save,
  load, leave, give up.

Saving
  Saves are written beside the program: NOX1.SAV, NOX2.SAV and NOX3.SAV
  by hand, and NOXAUTO.SAV, which the game writes every 2 minutes in a
  war and when the war is closed. The settings (language, volume) are in
  MARENOX.SAV. A damaged save is refused with a message.

Keys (a US keyboard; with -dk the speed keys of a Danish one; the letters
are by their place on the keyboard; not yet tried on a real 486 keyboard)
  Arrows or W A S D   scroll the map
  P                   pause
  + and -             speed of the war (the = key on a US keyboard, and the
                      keypad's + and -; with -dk the + key of a Danish one and
                      the - key beside the right Shift)
  1 to 9              call a control group; Ctrl with a number sets it
  A                   attack orders on or off
  S                   stop the chosen units
  M                   a rider lays a mine under itself
  T                   the mission's words again
  Space               look at the last alarm
  Enter               choose in a menu
  Esc                 let go of a choice first; with nothing chosen, the
                      war menu

Mouse
  left button         choose a unit or a building (drag a box for
                      several); on the ground: move; on an enemy: attack.
                      To build: pick it in the panel, then click the ground.
  right button        send the chosen units there; cancels a placing

Sound
  The tunes are made as notes by the program and played by the card.
  Without a card, or with -mute, nothing is played.

Packages and checks
  The pictures are checked against a headless build of the same PC sources
  (pc/build.py head), not against the Windows or Linux programs; the
  repository has the details (docs/DOS.md).

The project
  Mare Nox is open source. The code, rules, documentation and changelog
  are in the public repository MareNox on GitHub. The release page you
  took this file from names its address.

--------------------------------------------------------------------------

DANSK

Krig om Maanen: tre sider og en skygge, der aldrig standser.

Filer (hold dem sammen i en mappe):
  MARENOX.EXE  programmet (32-bit kode, DOS/32 Advanced DOS Extender)
  MARENOX.DAT  billeder, bogstaver, melodier og historie; ved siden af
  README.TXT   denne fil
  LICENCES\    licenserne, med 8.3-navne:
               WATCOM.TXT (Open Watcom), DOS32A.TXT (DOS/32A),
               MIT.TXT og APACHE.TXT (Mare Nox)

Dette produkt bruger DOS/32 Advanced DOS Extender-teknologi.
Mare Nox er MIT eller Apache-2.0, som du vil.

Hvad det kraever
  - en 486 med 8 MB hukommelse. Programmet planlaegger hoejst at bruge
    4 MB; det er ikke maalt paa en rigtig 486 endnu.
  - VGA, tilstand 13h (320 x 200, 256 farver)
  - en musedriver (int 33h). Krigen spilles med musen.
  - valgfrit: et Sound Blaster 8 bit (BLASTER sat, fx
    SET BLASTER=A220 I7 D1 H5 T6). Uden kort er spillet stumt.
  Koert paa en MiSTer FPGA (dens 486-kerne), uden mus og lyd. Ikke koert
  paa en rigtig 486 endnu.

Start
  MARENOX               med lyd, mus og timeren
  MARENOX -mute         uden lyd
  MARENOX -dk           tasterne paa et dansk tastatur (se Taster)
  MARENOX -bench 300    tager 300 billeder og skriver tiden for et
  Esc i en krig giver krigsmenuen: fortsaet, opgaven (i en mission), gem,
  hent, forlad, giv op.

Gemme
  Gemmer skrives ved siden af programmet: NOX1.SAV, NOX2.SAV og
  NOX3.SAV i haanden, og NOXAUTO.SAV, som spillet skriver hvert 2. minut
  i en krig og naar krigen lukkes. Indstillingerne (sprog, lydstyrke)
  ligger i MARENOX.SAV. En oedelagt gemmefil afvises med en besked.

Taster (paa et US-tastatur; med -dk paa et dansk; bogstaverne efter plads;
ikke proevet paa et rigtigt 486-tastatur)
  Piletaster eller W A S D   flytter kortet
  P                          pause
  + og -                     krigens fart (med -dk: + tasten, og - tasten
                             ved hoejre Shift)
  1 til 9                    kalder en gruppe; Ctrl og et tal gemmer den
  A                          angrebsordrer til eller fra
  S                          stopper de valgte enheder
  T                          missionens ord igen
  Mellemrum                  ser paa det sidste alarm
  Enter                      vaelger i en menu
  Esc                        slipper foerst et valg; er intet valgt, aabnes
                             krigsmenuen

Mus
  venstre knap       vaelg en enhed eller en bygning (traek en boks for
                     flere); paa jorden: flyt; paa en fjende: angreb.
                     Vil du bygge: vaelg den i panelet, og klik paa jorden.
  hoejre knap       send de valgte derhen; afbryder en placering

Lyd
  Melodierne laves af programmet som noder og spilles af kortet.
  Uden kort, eller med -mute, spilles intet.

Pakker og kontroller
  Billederne er kontrolleret mod et build uden vindue af de samme
  pc-kildefiler (pc/build.py head), ikke mod Windows- eller
  Linux-programmerne; lageret har detaljerne (docs/DOS.md).

Projektet
  Mare Nox er open source. Koden, reglerne, dokumentationen og
  aendringsloggen ligger i det offentlige lager MareNox paa GitHub. Siden
  med udgivelsen, du har hentet denne fil fra, angiver adressen.
