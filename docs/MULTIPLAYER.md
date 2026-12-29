# Two at the war

The plan for playing Mare Nox with another person. **Nothing of it is built yet.** It says how it will work, who writes what, how it is tested and what the owner
still has to decide. Numbers marked *measured* come from trials on 2026-12-29; the rest are estimates and say so.

## The short of it

- **Lockstep.** The core already gives the same checksum after every tick on every machine. So nobody sends units, shots or houses. Every machine runs the whole war and
  the players only send each other their **orders**. A war of 80 units takes a few hundred bytes a second at most.
- **A small relay** on our own web server passes the orders on. Nobody opens a port in their router. The relay knows nothing about the game: rooms, seats and bytes.
- **One engine in C89** (`net/`) counts steps, waits and compares, for all machines alike. Only the wire is different: WebSocket in the browser and on Windows and Linux,
  a serial cable on DOS and Amiga.
- **First:** one against one, and two people sharing one side against the computer, in the browser. **Then** Windows and Linux in the same rooms. **Later** DOS and Amiga by
  cable. **The C64** gets two people at one machine, if there is room for it; not the net.

## What OpenCity taught us

OpenCity is getting co-op at the same time (`docs/COOP.md` there). Its game is another kind: every machine runs the streets around its own player and sends what it sees.
That way of doing it does not fit here, and we do not take any of its code. What we do take is how it is worked out:

| From OpenCity | Here |
|---|---|
| The agreement is written before the lanes start, with a table of who writes what | this page |
| The game does not know the network library; one seam between them | the game calls `net/`, `net/` calls "send these bytes" and "here are some bytes" |
| The words on the wire only grow, in commits of their own | the order codes and messages below keep their numbers for ever |
| Versions are compared when joining, and a refusal is said in plain words | protocol number **and** a fingerprint of the rules |
| The first message and the refusal never change their form, so an old game can still read why it was refused | the same |
| Whoever joins gives up after 8 seconds and says why | the same |
| A test link in memory, with delay and loss | the same, but in **both** directions; theirs only delays one |
| A small program without a picture that plays both ends | the same: `net/test/` |
| Alone nothing changes | a war alone goes through no part of this, and a build without `NOX_LINK` has not one byte more |
| Friends are believed; nobody guards against cheating | the same, see *What a cheat can do* |

And what went wrong for them that we avoid: lanes that change files outside their part, and work that lies uncommitted for hours while others wait for it.

## What we know already

| Question | Answer |
|---|---|
| Do two machines stay alike? | *Measured:* two processes, 24 wars over 8 maps and 3 pairs of sides, one built without optimising and one with it: no difference in any checksum |
| Also over a relay? | *Measured:* yes, with the WebAssembly core; one fight to a winner at step 752 |
| Can somebody who fell out come back? | *Measured:* yes. All orders from the start again: an hour of war in 1.7 s, and the checksums are equal. Only tried in wars without a fight; a fight must be tried too |
| Can a saved war go on alike elsewhere? | *Measured:* 8 saves loaded in a third process went on with the same checksums |
| How big is a save? | *Measured:* 10 243 bytes, about 500 packed |
| Does the order of the orders matter? | *Measured:* very much. Turning them round within a tick changed the war. So there is one order, fixed below |
| What does the relay cost? | *Measured:* 57 MB of memory for Node itself, 0.04 ms a message. Orders kept as text took 190 bytes each; they must be kept as bytes |

### How long an order waits

An order is given now and carried out some steps later, on all machines at the same step. That time hides the trip over the net. A step is 100 ms. Simulated in virtual
time (`trial/lead`), two players, 20 minutes, 5 seeds; "waits" are the times a minute the war stands still for a player:

| One way to the relay | 2 steps | 3 steps | 4 steps | 6 steps | finds its own |
|---|---|---|---|---|---|
| 10 ms, same town | 0.9 | 0 | 0 | 0 | 0.5 at 2.7 steps |
| 20 ms, same country | 1.8 | 0.1 | 0 | 0 | 0.9 at 2.9 |
| 40 ms, Europe | 19 | 2.1 | 0.1 | 0 | 1.3 at 3.8 |
| 40 ms and poor wifi | 97 | 26 | 3.9 | 0.1 | 1.2 at 5.4 |
| 30 and 100 ms, over an ocean | 36 | 28 | 5.3 | 0.3 | 1.2 at 6.4 |
| 120 ms, both far off | 234 | 105 | 42 | 9.4 | 3.5 at 7.9 |

So 3 steps to begin with, and between 2 and 8 after that. The war must answer a click **at once** (a mark on the ground, the voice, a pale house where it was placed);
then 300 ms before the tank turns is not felt as slow. Age of Empires did it with about 400 ms.

## How it works

### Steps, seats and slots

- A **step** is one `nox_tick()`. Steps are counted from 0 in 32 bits and go on after the war is won (`nox_ticks()` stops then, so it must not be used for this).
- A **seat** is a person: 0 made the room, 1 joined. A **slot** is a side in the war: 0 begins in the north-west, 1 in the south-east. The start message says which slot
  each seat plays. Two seats may have the same slot: that is sharing a side, and the core needs no change for it.
- Every seat sends exactly one **bundle** for every step, in order, usually an empty one. A step runs when the bundles of all seats for it are here.
- In a step the orders are carried out **by seat, then in the order they were given**; then comes the one `nox_tick()`. The same on every machine, also on the one that gave them.

### The lead

A seat sends its bundle for step *s* when it has run step *s* − *lead*. Since a bundle is just "my next one", a seat may change its own lead whenever it likes: two bundles in
one step to go up, none to go down. Nobody has to agree to anything and no order can be lost by it. The rule used in the table above:

- begin at 3; at a wait of more than 20 ms both go one up (the one that waited says so in its next bundle), at most 8;
- 20 seconds without a wait: one down, at least 2.

What counts is the sum of the two leads against the way there and back. After a wait a machine goes on from there; it does not run faster to catch up. Only somebody who
comes back into a room runs fast, at most as many steps a picture as the machine can do without the page or the sound stopping.

### The orders

Bytes, the same on the wire, in the relay's journal and on a serial cable. *Mask* is 5 bytes: one bit for each of the 40 units of the seat's own slot, unit 0 of the slot in
bit 0 of the first byte. Units are taken in rising number.

| Code | Order | After it | Core |
|---|---|---|---|
| 0 | stop | mask | `nox_order(…, NOX_STOP, 0, 0)` |
| 1 | move | mask, x, y | `nox_order(…, NOX_MOVE, x, y)` |
| 2 | attack | mask, x, y | `nox_order(…, NOX_ATTACK, x, y)` |
| 3 | hit this one | mask, target, its kind | `nox_hit` |
| 4 | build | kind, x, y | `nox_build` |
| 5 | make | building, its kind, unit kind | `nox_make` |
| 6 | field | building, its kind, x, y | `nox_field` |
| 7 | fire | building, its kind, x, y | `nox_fire` |
| 8 | pause | 1 or 0 | none: the steps stop, bundles go on |
| 9 | speed | 1, 2 or 4 | none: steps a second; the host's seat only, never over what the slowest machine said it can |
| 10 | give up | | the seat's slot has lost, unless another seat still plays it |
| 11 | offer a draw | 1 or 0 | a draw when both slots have it on |
| 12 | computer takes a slot | slot, level | `nox_level`, `nox_computer`; only for a slot whose last seat has gone |
| 13 | look here | x, y | none: a ring on the partner's map |
| 14 | my chosen units | mask | none: only drawn, and only for a partner on the same slot |

A pause needs care, since a paused war runs no steps: while paused, the bundles go on with steps that run **no** `nox_tick()`. The orders of a paused step are carried out,
as they are today when playing alone.

**Every order is checked on every machine when it is carried out**, by the same C code, against the war as it is at that step. Not on the sender alone: the sender's war is
some steps older. What fails the check does nothing at all, alike everywhere:

- the code, the length, the kind and the place are in range; the place is inside the wall ring (1 to 30);
- the unit or building belongs to the seat's slot, is there, and a building is of the kind the sender saw;
- the target belongs to the other slot and is still of the kind the sender saw (its number may have gone to another in the meantime);
- the house or unit kind belongs to the slot's side.

One order that is too long to read ends its bundle: the rest is dropped, alike everywhere, and written to the report.

### The start of a war

Seat 0 chooses; the relay keeps the message, and **everything** a war depends on is in it. Nothing comes from a local clock any more:

`kind of war (1 against 1, shared side against the computer, shared mission) · map or mission · side of slot 0 · side of slot 1 · slot of seat 0 · slot of seat 1 · level of
the computer · first row of the night · seed (16 bits) · steps between checksums · helpers for each slot`

The relay makes the seed and draws who begins where, unless the host chose it. It draws the first row of the night too. That row decides which corner is dark first: 24 of the 44
rows give it to the north-west and 20 to the south-east, so the draw is first between the corners and then among that corner's rows.

### Checksums

`nox_checksum()` has 16 bits and does not see everything: the way fields, the computer's thoughts, the timing of a mission and the aim of the Glass are missing. For playing
together there is `nox_checksum32()`, which goes through the **same list as a save** (`all_state` in `core/save.c`). One list, so nothing can be forgotten in one of them. The
old one stays as it is for the tests that have its numbers.

Every 10 steps (every 50 when an Amiga or a DOS machine is in it) the sum goes with the bundle. If two differ, the war **stops on both machines** with "The two wars are
no longer the same", and both can save a report: the start message, all orders, the sums. With that file the fault can be played again on our machine. Going on with one machine's
save comes later; first we want to see the faults.

### When somebody is gone

1. After 0.3 s without the other's bundle the war stands still; the picture, the pointer and the map do not. After 1 s it says "Waiting for the other player" and the seconds.
2. After 10 s the one who is left may **go on waiting**, **let the computer take over**, or **leave**.
3. The relay keeps the seat for 5 minutes. Who comes back shows the seat's secret number, gets the start and all orders, runs through them and is in again.
4. "Let the computer take over" is agreed like this, so that all machines do it at the same step: the relay closes the seat and says which bundle was its last. All later
   bundles of that seat count as empty. The one who is left gives order 12. After that the seat does not come back.

A browser stops drawing a page that is hidden, and slows its clock. The steps therefore run from a worker that is woken by the wire and by its own clock, not from the
drawing. That hidden pages really go on in Chrome, Firefox and Safari is **not measured** and is the first thing the web lane does. If they do not, the page says to the
other "has another window in front".

### What a cheat can do

Every machine has the whole war in its memory, so a changed program can see through the fog. That cannot be helped with lockstep, and we say so. It cannot give orders to
the other side's units, get sand it does not have, or build what it may not: the check above is made on the other machine too. No ranking and no prizes, then; friends play
friends with a room code.

## The relay

`relay/`, a Node program of our own with the `ws` package (MIT) and no other. It listens on the machine itself only; Apache passes `wss://www.dionysus.dk/…/relay` on to it.

**It knows nothing about the war.** It reads the head of a message and never the orders.

| | Message | Holds |
|---|---|---|
| to it | `hello` (1) | protocol (16 bits), fingerprint of the rules (32), make / join / come back, room code, seat's secret when coming back, machine (web, pc, dos, amiga), language |
| | `start` (2) | the start of the war, from seat 0, when both seats are taken and both said ready |
| | `bundle` (3) | step (32), flags (I waited; a checksum follows), checksum (32) when flagged, length, orders |
| | `ready` (4), `leave` (5), `close seat` (6), `ping` (7) | |
| from it | `welcome` (129) | protocol, seat, room code, the seat's secret (16 random bytes) |
| | `refused` (130) | a number and a plain sentence in English; the game shows its own words in the player's language when it knows the number |
| | `start` (131) | the same bytes to all, with the seed |
| | `bundle` (132) | the seat, then as sent |
| | `people` (133) | who is here, ready, gone, back; the last step of a closed seat |
| | `journal` (134) | for coming back, in pieces of at most 16 KB: the start, all bundles that were not empty, and how far each seat had come |
| | `pong` (135) | |

Message 1 and message 130 never change their form. Numbers have the low byte first.

**A room:** *open* (one seat) → *full* → *playing* ⇄ *waiting for a seat* → *over*. A code has 6 letters and digits without 0, O, 1 and I: a thousand million codes, and one address may
guess wrong 10 times a minute. The link `…/play/#room=K7M2QX` opens the game and joins.

**Limits**, all in one place at the top of the program: 40 rooms; 30 messages and 4 KB a second for a seat; a message to the relay at most 512 bytes; a room without a second player 30 minutes; a
room where nobody is left 5 minutes; a war at most 3 hours; the orders of a room at most 512 KB, in memory only. An hour of two busy people is 100 to 250 KB (*estimate*: 60 to
150 orders a minute each at 8 to 10 bytes and the head). So 40 rooms full to the brim are 20 MB. The server has one processor, 549 MB of memory with about 290 free and 6 GB of
disk left: enough, and the program is held at 150 MB by its service file.

**Nothing about people is kept.** No names, no accounts, no chat in the first version. The program writes only: a room was made, a war began, ended, and why. Addresses are
in memory for the limits and are forgotten after a minute. Apache has its usual log.

If the relay is started again, the rooms are gone and the games say so. That is all right for now; it is started again only when nobody plays, or in an emergency.

## What changes in the core

Small things, and all but the last two are faults today, multiplayer or not:

| Where | What |
|---|---|
| `nox.c` `nox_order` | refuse orders to the wall ring: way finding reads outside the map from there (*measured*: an order to 0,0 or 31,31 does it). Refuse an order code above 2 |
| `nox.c` `nox_hit` | refuse a target that is no unit or building |
| `work.c` `nox_can_build`, `ai.c` `nox_level` | refuse a kind or level that does not exist |
| `nox.c`, end of the tick | both sides lose their last house in the same tick: today slot 1 wins. It must be a draw |
| `save.c` | `nox_checksum32()` over the save's list |
| new `core/link.c`, `link.h` | `link_apply(slot, bytes, n)`: read a bundle's orders, check them, carry them out; and the same for writing them. Only with `NOX_LINK`, so the C64 does not pay for it |

What the core cannot do, and what we leave as it is: the same side against itself (`nox_start` refuses it and units find their slot by their side: about ten places), and four
players (two slots, everywhere). Both are bigger jobs than the net itself.

One thing is unfair and must be measured before we say one against one is fair: the turrets of slot 0 fire before those of slot 1 in every tick. The units already take turns.

## What changes in the game

1. **Orders go one way out.** Today `ui.js` and `hand.c` call the core and look at the answer at once ("was it built?"). They must call *order this* and hear the answer
   from the war some steps later. Alone the lead is 0 and the answer comes in the same step, so there is one way through the code and it is tried every time anybody plays.
2. **A pale house** stands where one was placed until it is really begun, and its price is held back from the sand shown. If the war says no, the reason is said then.
3. **"Me" is a number, not slot 0.** The views have it already (`view.js`, `ui.js`, `hand.c`); left are the camera at the start, "we are attacked", the music, the count at the end,
   and who won: 6 places in `web/main.js`, 5 in `pc/game.c`, about 7 on the Amiga.
4. **Not together:** loading, saving, the save by itself every other minute, and the test keys. Pause and speed go as orders and everybody sees who did it.
5. **New pictures in the menu:** *Together* → *Make a room* (code, link, map, sides, who is ready) and *Join* (code). Waiting, gone, given up, draw, not the same version.
6. **Sharing a side:** both see the same sand and may order everything. Two orders to one unit in the same step: the later seat's stands. The partner's chosen units have a thin ring in
   another colour, and a click with a key held says *look here*. The chosen units are not part of the war; they go as order 14, twice a second at most.

## Kinds of war, in order

| | What | Why there |
|---|---|---|
| 1 | One against one, on the maps that are alike from both ends | what most people mean by multiplayer |
| 2 | Two on one side against the computer | costs almost nothing more and needs no balance between people |
| 3 | The 18 missions with two on one side | the same, but every mission has to be tried: some give very little sand and few units to share |
| 4 | Watching, and looking at a war again | the journal is already the film; a third seat that sends nothing |
| later | the same side on both ends; two against two | big changes in the core |

**Maps:** boulders, crater, islands, plain, poor, rims and strait are the same seen from both ends. **Open** is not: 7 sand tiles near the north-west and 16 near the
south-east (*measured*). It is mended, or left out. Only crater, open and rims have dark sand, so what costs helium cannot be had on the others; the menu must say so.

**Balance between people is not known.** All our numbers are against the computer. There the median war is 7 to 8 minutes, and 6 of 100 have no winner after 33. So together
needs *give up* and *draw*, and we count results (side, map, length; nothing about people) only if the owner wants it.

## Machine by machine

| | Wire | What it costs |
|---|---|---|
| **Web** | WebSocket | the engine is in the WebAssembly file; a worker for the clock; the menu |
| **Windows** | WebSocket over TLS from the system's own WinHTTP (Windows 8 and later) | about one file; no library to ship |
| **Linux** | the same over the system's OpenSSL, found when the game starts; mbedTLS (Apache licence) in the package if that proves shaky | one file and a decision |
| **DOS** | serial cable, 16550, 9600 to 57600 baud, to another DOS machine, or to a PC that runs a small bridge to the relay | a serial driver. The game itself is the same C as Windows, so slot 1 and the orders come along |
| **Amiga** | serial, 9600 baud, 8N1 | a driver, 18 or so places in `war.c`, `campaign.c`, `main.c`; with 40 units a side it makes 9.5 steps a second, and the other then does too |
| **C64** | none | see below |

On a cable there is no relay. Each packet has a number, a length and a 16-bit check, and is sent again until the other end says it came. A packet with nothing in it is 6
bytes; ten a second both ways is far under what 9600 baud carries. The bytes inside are the same orders.

**The slowest machine sets the pace.** Each says in its hello how many steps a second it can promise. Speed 2 and 4 are only offered when all can.

**C64.** There are 200 to 300 bytes left in the program, big wars run at 7 to 9 steps a second, and our cartridge uses the addresses that the usual network and serial cartridges
want. So no net. What can be done is two people at **one** C64 on one side: one with the mouse, one with the joystick, and a second pointer. That needs no lockstep and no wire, only
memory, which has to be found first. It is not promised.

## Who writes what

Written so that lanes can work at the same time. `core/link.h`, `net/net.h` and this page belong to everybody: change them only by adding, in a commit of its own.

| Part | Files | Does | Done when |
|---|---|---|---|
| **A Core** | `core/` | the table above; `link.c`; the 32-bit sum | the checks give the same answer in C, WebAssembly, DOS and 68000 for the same million random bytes, and a sanitizer finds nothing |
| **B Engine** | `net/` (C89, no memory asked for, no clock, no sockets) | bundles, lead, waiting, leaving, coming back, sums, reports | two engines in one test program with delay, jitter and loss both ways; 1000 wars in virtual time |
| **C Relay** | `relay/` | as above | its own tests, a program that sends nonsense for a minute, and 40 rooms of made-up players under 150 MB |
| **D Web** | `web/` | worker, wire, one way for orders, "me", menu | two pages without a head play a whole war through a real relay in CI |
| **E PC** | `pc/`, not `game.c`'s tick loop while B is being joined | WinHTTP, OpenSSL, one way for orders, "me", menu | Windows against Linux in CI, and either against web |
| **F Rules together** | `docs/`, `core/maps/open.txt`, `balance/` | the start lots, turret order, maps, missions for two, words in English and Danish | tables in `docs/BALANCE.md` |
| **G Wires for old machines** | `dos/`, `amiga/game/` | serial | two DOSBox-X joined in CI; two FS-UAE joined in CI; then real machines |

A and B first, together, with `link.h` and `net.h` agreed on the first day. C can start at once; it needs only the message table. D needs B. E needs B, and takes its menu from D. F can
start at once. G waits until D and E work.

## Steps to the player

1. **0.3.0:** the core's faults mended, orders one way out, everything still alone. The player sees no difference; the tests prove it: all old checksums the same.
2. **0.3.1:** two in the browser, one against one and one side shared, by code or link. Relay on our server.
3. **0.3.2:** Windows and Linux in the same rooms. Coming back after falling out.
4. **0.4:** missions for two, watching, wars looked at again.
5. **0.5:** DOS and Amiga by cable; the C64 for two if there is room.

## How it is tested

- **No browser and no emulator on the owner's PC.** CI on GitHub does those; the engine's tests are plain C and Python.
- **Both ends, always:** delay, jitter and loss in both directions. Two processes for two wars, since the core has one war in a process.
- **Every kind of machine against every other** in CI, as recorded bundles: one machine writes the journal of a war, all others play it and must get the same sums. This runs from
  0.3.0 on, before there is any net.
- **Falling out in the middle of a fight** at a hundred different steps.
- **Nonsense:** random bytes as orders, orders for the other's units, late, doubled and cut messages. The war goes on or ends with a message; it never crashes and never differs.
- **On the real line:** delay through Apache and TLS is not measured. First thing when the relay is up, and the table above is filled in again with it.

## What can go wrong

| | |
|---|---|
| A difference between machines that only shows after half an hour | the report file, journals played by all machines in CI, the wide sum over the save's list |
| Orders one way out breaks the game alone | it is a version of its own (0.3.0), with all old play scripts |
| 300 ms feel slow | mark, voice and pale house at once; tried by a person before the menu is made |
| A hidden browser page stands still | measured first; else said to the other player |
| Apache closes a quiet line | a ping every 15 s; bundles come ten a second anyway |
| Two versions on the net after a new one is put up | the fingerprint refuses with "Load the page again"; rooms already playing go on |
| Somebody fills the relay | the limits; and it can be switched off without the game alone noticing |

## For the owner to decide

1. **Shall it be built**, after 0.2 is finished?
2. **The relay on the web server:** a small program that runs all the time, and two lines in Apache's setup.
3. **Fog that can be cheated:** all right between friends? The other way is a server that runs the war and hides things: far more work, and DOS, Amiga and cables fall out.
4. **Which first,** if not both at once: one against one, or two against the computer?
5. **The C64:** is two at one machine worth the memory it takes from something else?
