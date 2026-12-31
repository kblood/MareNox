# Two at the war

The plan for playing Mare Nox with another person. **It cannot be played yet.** Built so far: the relay (`relay/`, not put up anywhere) and the agreement
between the parts (`core/link.h`, `net/net.h`). Being built: step 0.3.0, see *Steps to the player*. This page says how it will work, who writes what, how it is tested and what the owner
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
| Alone nothing changes | a war alone needs no net and no relay, and a build without `NOX_LINK` has none of the new code (the mended faults are in every build) |
| Friends are believed; nobody guards against cheating | the same, see *What a cheat can do* |

And what went wrong for them that we avoid: lanes that change files outside their part, and work that lies uncommitted for hours while others wait for it.

## What we know already

| Question | Answer |
|---|---|
| Do two machines stay alike? | *Measured:* two processes, 24 wars over 8 maps and 3 pairs of sides, one built without optimising and one with it: no difference in any checksum |
| Also over a relay? | *Measured:* yes, with the WebAssembly core; one fight to a winner at step 752 |
| Can somebody who fell out come back? | *Measured:* yes, in wars without a fight: all orders from the start again, an hour of war in 1.7 s, equal checksums. In a fight it is still to be tried |
| Can a saved war go on alike elsewhere? | *Measured:* 8 saves loaded in a third process went on with the same checksums |
| How big is a save? | *Measured:* 10 243 bytes, 10 402 with the mission's part; 420 to 530 packed |
| Does the order of the orders matter? | *Measured:* very much. Turning them round within a tick changed the war. So there is one order, fixed below |
| What does the relay cost? | *Measured:* 57 MB of memory for Node itself, 0.04 ms a message. Orders kept as text took 190 bytes each; they must be kept as bytes |

### How long an order waits

An order is given now and carried out some steps later, on all machines at the same step. That time hides the trip over the net. A step is 100 ms. Simulated in virtual
time (`trial/lead/lead.py`), two players, 20 minutes, 4 seeds; the numbers are the times a minute the war stands still for a player:

| One way to the relay | 2 steps | 3 steps | 4 steps | 6 steps | finds its own |
|---|---|---|---|---|---|
| 10 ms, same town | 0.8 | 0 | 0 | 0 | 0.5 at 2.6 steps |
| 20 ms, same country | 1.8 | 0.1 | 0 | 0 | 0.9 at 3.0 |
| 40 ms, Europe | 18 | 2.1 | 0.1 | 0 | 1.3 at 4.0 |
| 40 ms and poor wifi | 90 | 25 | 4.0 | 0.1 | 1.2 at 5.4 |
| 30 and 100 ms, over an ocean | 35 | 26 | 5.3 | 0.3 | 1.2 at 6.4 |
| 120 ms, both far off | 207 | 96 | 40 | 9.2 | 3.6 at 7.9 |

So 3 steps to begin with, and between 2 and 8 after that. At double speed (steps of 50 ms) the same rule with 2 to 16 steps comes to the same time, and waits 1.1 to 1.6 times a minute
except on the last line (6). The war must answer a click **at once** (a mark on the ground, the voice, a pale house where it was placed); then 300 ms before the tank turns
is not felt as slow. Age of Empires did it with about 400 ms. What the real line through our server is like has not been measured.

## How it works

### Steps, seats and slots

- A **step** is one round of bundles: the orders are carried out, then `nox_tick()` is called once. While the war is paused it is not called; the round goes on all the same.
  Steps are counted from 0 in 32 bits and go on after the war is won (`nox_ticks()` stops then, so it must not be used for this).
- A **seat** is a person: 0 made the room, 1 joined. A **slot** is a side in the war: 0 begins in the north-west, 1 in the south-east. The start message says which slot
  each seat plays. Two seats may have the same slot: that is sharing a side, and the core needs no change for it.
- Every seat sends exactly one **bundle** for every step, in order, usually an empty one. A step runs when the bundles of all seats for it are here.
- In a step the orders are carried out **by seat (seat 0 first in even steps, seat 1 in odd ones), then in the order they were given**; then comes the one `nox_tick()`. The same on every machine, also on the one that gave them.

### The lead

When its clock says that step *n* is due, a seat sends its bundles up to *n* + *lead*, and then runs step *n* as soon as every seat's bundle for it is here. Each bundle carries
its step number and they are sent in order; the relay passes on only a seat's next one, and a machine drops any other. A seat may change its own lead whenever it likes: two
bundles at once to go up, none this time to go down. Nobody has to agree to anything and no order can be lost by it. The rule used in the table above:

- begin at 3; at a wait of more than 20 ms both go one up (the one that waited says so in its next bundle), at most 8;
- 20 seconds without a wait: one down, at least 2.

That was the first rule, and on the real line it held on to too much: both seats wait a little while the war begins, so the lead stood at 5 for minutes on a line
that needs 2, and an order took 624 ms. **The rule since 2026-12-30** (`net/net.c`, `lead_step`):

- waits are a debt; more than 60 ms of debt and both go one up, at most once in half a second; a step in time pays 2 ms back;
- a calm time of 3 seconds: one down, at least 2. If a raise follows within 15 seconds, going down was wrong, and the next calm time is twice as long, up to 48 seconds.

*Measured:* in `net/test/run.py`'s table the waits a minute and the mean lead over 20 minutes are as before (Europe 1.3 waits and 3.5 steps, 2.1 and 3.2 with the
first rule); through the relay on the web server, about 30 ms there and back, the lead is 2 after a few seconds and an order is answered in 360 ms (median; 90 %: 405 ms).

What counts is the sum of the two leads against the way there and back. After a wait a machine goes on from there; it does not run faster to catch up. Only somebody who
comes back into a room runs fast, as many steps a picture as the machine can do without the page or the sound stopping. **No step is ever left out**; the loop in `web/main.js`
that forgets steps above 40 a picture is fine alone and wrong here.

Alone the lead is 0: the bundle for step *n* is closed just before step *n* runs. It is the same code, with one seat and no wire.

### The orders

Bytes, the same on the wire, in the relay's journal and on a serial cable. *Mask* is 5 bytes: one bit for each of the 40 units of the seat's own slot, unit 0 of the slot in
bit 0 of the first byte. Units are taken in rising number.

| Code | Order | After it | Core |
|---|---|---|---|
| 0 | stop | mask | `nox_order(…, NOX_STOP, 0, 0)` |
| 1 | move | mask, x, y | `nox_order(…, NOX_MOVE, x, y)`; a rider sent to its own tile lays a mine, a unit sent to a shaft goes down: the core does that |
| 2 | attack | mask, x, y | `nox_order(…, NOX_ATTACK, x, y)` |
| 3 | hit this one | mask, target, its kind | `nox_hit`; a unit is its number (0 to 79), a building its number with 0x80 added, as in the core |
| 4 | build | kind, x, y | `nox_build` |
| 5 | make | building, its kind, unit kind | `nox_make` |
| 6 | field | building, its kind, x, y | `nox_field` |
| 7 | fire | building, its kind, x, y | `nox_fire` |
| 8 | pause | 1 or 0 | none: `nox_tick()` is not called from this step on |
| 9 | speed | 1 or 2 | none: 10 or 20 steps a second; seat 0 only, and only up to the *pace* in the start message. Four times is for playing alone |
| 10 | give up | | new `nox_end`: the seat's slot has lost, unless another seat still plays it |
| 11 | offer a draw | 1 or 0 | new `nox_end`: a draw when a seat of each slot has it on. Only between people |
| 12 | computer takes a slot | slot, level | `nox_level`, `nox_computer`; only for a slot whose last seat has gone |
| 13 | look here | x, y | none: a ring on the partner's map |
| 14 | my chosen units | mask | none: only drawn, and only for a partner on the same slot |

Orders given during a pause are carried out at their step, as they are today when playing alone.

**Every order is checked on every machine when it is carried out**, by the same C code, against the war as it is at that step. Not on the sender alone: the sender's war is
some steps older. What fails the check does nothing at all, alike everywhere:

- the code, the length, the kind and the values are in range (pause and draw 0 or 1, speed 1 or 2, slot 0 or 1, level 0 to 2);
- the place of orders 1, 2, 4, 6, 7 and 13 is inside the wall ring (1 to 30); stop has no place;
- the unit or building belongs to the seat's slot, is there, and a building is of the kind the sender saw;
- the target belongs to the other slot and is still of the kind the sender saw (its number may have gone to another in the meantime);
- the house or unit kind belongs to the slot's side. In a mission where a slot has things of the third side too, it is the core's own `slot_of` that says so.

A bundle longer than the seat can hold (NET_ORDERS, 64 bytes on every machine, about eight orders) is read up to its last whole order; the rest is dropped, alike everywhere, and written to the report as a bad message (132). The war goes on. A bundle that comes back after a lost line carries its waited flag and its sum again, as it did the first time.

### The start of a war

Seat 0 chooses; the relay keeps the message, and **everything** a war depends on is in it. Nothing comes from a local clock any more:

`kind of war (1 against 1, shared side against the computer, shared mission) · map or mission · side of slot 0 · side of slot 1 · slot of seat 0 · slot of seat 1 · level of
the computer · first row of the night · seed (16 bits) · steps between checksums · pace (the lower of what the two machines promised)`

The relay makes the seed and draws who begins where, unless the host chose it. On a shared side nobody is turned round: both people keep the side the host chose for them, in the north-west, and the computer has the other. It draws the first row of the night too. From the rows 17 to 40 the night reaches the north-west
base (row 3) before the south-east one (row 27), from the other 20 it is the other way round (41 to 43 and 0 to 16; in some of them that base is dark from the first step). So the draw is
first between the corners, then among that corner's rows.

The **fingerprint** of the rules is a CRC-32 over the text of `core/*.c`, `core/*.h`, the maps and the missions, with line ends made alike. A script makes it when the game is
built, so it is the same number in the browser, on DOS and on the Amiga when they come from the same rules.

### Checksums

`nox_checksum()` has 16 bits and does not see everything: the way fields, the computer's thoughts, the timing of a mission and the aim of the Glass are missing. For playing
together there is `nox_checksum32()` (`save.c`), which goes through the **same list as a save** (`all_state`), without the view's events (`g_nev`, `g_ev`), and takes the
bytes low byte first, as the save does, into a 32-bit number. One list, so the save and the sum cannot disagree; `core/test/coverage.py` (run by `run.py`) finds every variable of
the core and fails it unless it is in that list or named with its reason. The old one stays as it is for the tests that have its numbers.

*Measured:* the list is 10 246 bytes; `nox_checksum32` takes 0.003 ms a call natively at -O2 (mean of 300). For the 68000 at 7 MHz: *estimate, not run*: the loop is about
34 cycles a byte (a byte load, two 32-bit adds, the loop), so about 350 000 cycles, about 50 ms. Over 10 ms: it has to be taken in slices over several steps, which is not written yet.

A field that `nox_start` does not reset makes two machines differ from the first tick. A war that came after another war had left
`g_hx` and `g_hy` (the place of the last call for help) behind, so its checksums differed from those of a fresh program. `nox_start`
clears them now (commit 12c5047). `web/test/newwar.test.mjs` plays a war after another, and a mission after another, and compares
the checksum of every tick with a fresh program's.

The sum is taken after step 0, 10, 20 … (0, 50, 100 … when an Amiga or a DOS machine is in it), when that step's `nox_tick()` is done. It goes with the next bundle the seat
sends, **together with the number of the step it belongs to**: the two seats are never at the same step when they send. If two sums for the same step differ, the war **stops on both
machines** with "The two wars are no longer the same", and both can save a report (`NOXREP01.REP` and so on: the start message, all orders, the sums). With that file the fault can be
played again on our machine. Going on with one machine's save comes later; first we want to see the faults.

### When somebody is gone

1. After 0.3 s without the other's bundle the war stands still; the picture, the pointer and the map do not. After 1 s it says "Waiting for the other player" and the seconds.
2. After 10 s the one who is left may **go on waiting**, **let the computer take over**, or **leave**.
3. The relay keeps the seat for 5 minutes (once the war has started; before the start a leave ends the seat at once, with no hold). Who comes back shows the seat's secret number, gets the start and all orders, runs through them and is in again.
4. "Let the computer take over" is agreed like this, so that all machines do it at the same step. The one who is left asks the relay to close the seat. The relay does so only when that seat
   has sent nothing at all for 10 s (one that only waits for bundles still sends a ping every 2 s, so nobody can push the other out by standing still); its **last bundle** is the last one the relay passed on. The relay says its number to all and drops everything that seat sends afterwards; all later
   bundles of it count as empty. Then the one who is left gives order 12. If the lost player comes back before the relay closed the seat, the closing is refused; if after, the
   coming back is.
5. The pings go in the **waiting room** too, and while a seat is coming back: a host may wait half an hour for a friend, and the relay cuts a line that says nothing for 30 s.
   A line lost in the room is come back to with the secret for five minutes, as in the war; the relay then says again who is ready and who is here. While a guest is away,
   another person with the code may take the place, and the first is told so. Who leaves with Back gives the place up at once (without a line the relay cannot hear it, and the five minutes run); when the host leaves, or is away for five minutes, the room is over.
   The half hour starts again when a guest goes, but no room waits for more than three hours.
6. The relay closes a line that has been silent for too long (refusal 24) or that cannot keep up (22). In the room and in the war both count as a lost line, not as the end:
   the seat comes back, as after any other cut. A seat that has not caught up five minutes after it lost its line stops trying.
7. A side has lost its people when the **last** of its seats gives up or is closed, also when it was closed for another one before that.

A browser stops drawing a page that is hidden, and slows its clocks. The core stays where it is, in the page, for the views read its memory; but the steps are run when a **message**
comes, from the wire or from a small worker that is nothing but a clock. That hidden pages really go on in Chrome, Firefox and Safari is **not measured** and is the first thing the web lane
does. If they do not, the page says to the other "has another window in front".

### What a cheat can do

Every machine has the whole war in its memory, so a changed program can see through the fog. That cannot be helped with lockstep, and we say so. It cannot give orders to
the other side's units, get sand it does not have, or build what it may not: the check above is made on the other machine too. No ranking and no prizes, then; friends play
friends with a room code.

## The relay

`relay/`, a Node program of our own with no npm package at all. The WebSocket framing (RFC 6455: handshake, masks, fragments, ping, close) is written by hand in `relay/ws.js` and tested in `relay/test/ws.test.js`; the `ws` package named earlier was dropped so that every frame rule is ours to test. It listens on the machine itself only; Apache passes `wss://www.dionysus.dk/…/relay` on to it, and
puts the player's address in a header that the relay believes from Apache alone.

**It knows nothing about the war.** It reads the head of a message and never the orders.

| | Message | Holds |
|---|---|---|
| to it | `hello` (1) | protocol (16 bits), fingerprint of the rules (32), make / join / come back, room code, seat's secret when coming back, machine (web, pc, dos, amiga), language, steps a second it promises |
| | `start` (2) | the start of the war, from seat 0, when both seats are taken and both said ready |
| | `bundle` (3) | step (32), flags (I waited; a checksum follows), the checksum's step and sum (32 each) when flagged, length, orders |
| | `ready` (4), `leave` (5), `close seat` (6), `ping` (7) | close seat: which one; only from another seat, and only when that one has sent nothing for 10 s, not even a ping |
| from it | `welcome` (129) | protocol, seat, room code, the seat's secret (16 random bytes) |
| | `refused` (130) | a number and a plain sentence in English; the game shows its own words in the player's language when it knows the number |
| | `start` (131) | the same bytes to all, with the seed |
| | `bundle` (132) | the seat, then as sent |
| | `people` (133) | who is here, ready, gone, back; the last bundle of a closed seat; why a room ends |
| | `journal` (134) | for coming back, in pieces of at most 16 KB: the start, all bundles with orders in them, the seats the relay closed, and how far each seat had come. Sums are compared again from the first live one |
| | `pong` (135) | |
| to it and from it | `pass` (8, 136) | Salt & Glow only: the host's bytes to the guests, or a guest's to the host, as sent. Not in the plan's table before; added when the relay was built |

Message 1 and message 130 never change their form. Numbers have the low byte first.

Byte layouts as built (`relay/proto.js`):

- `hello` body: protocol u16, fingerprint u32, mode u8 (1 make, 2 join, 3 come back), code 6 bytes, secret 16 bytes, machine u8, language u8, pace u8; 32 bytes, or 33 with a game byte at the end (0 Mare Nox, 1 Salt & Glow; missing means 0).
- `start` from seat 0: flags u8 (bit 0: the relay draws seed and draw), seed u16, draw u32, pace u8, then the settings, opaque to the relay. The relay writes the lower pace of the two in the start it passes on, and writes its own seed and draw when bit 0 is set.
- Journal pieces: `journal` (134), piece number u16, last flag u8, then records. A record is one of: start (1, u16 length, body), bundle (2, seat, u16 length, body; only bundles with orders are kept), progress (3, count, then u32 next step per seat), end (4), closed (6, seat u8, u32 step: the seat was closed by the relay at that step; the engine marks it closed and the computer takes it over when it reads the record).

**A room:** *open* (one seat) → *full* → *playing* ⇄ *waiting for a seat* → *over*. A code has 6 letters and digits without 0, O, 1 and I: a thousand million codes, and one address may
guess wrong 10 times a minute. The link `…/play/#room=K7M2QX` opens the game and joins.

**Limits**, all in one place at the top of the program: 40 rooms; 2 open rooms for one address, and 6 new ones an hour; 200 lines in all; 8 lines for one address (our own number, the plan did not set one); 5 s to say hello; only pages from our own site
(the programs send no page name); 60 messages and 4 KB a second for a seat (double speed needs 20 bundles); a message to the relay at most 512 bytes for Mare Nox and before the hello, and 16 KB for a Salt & Glow `pass` (the plan's 512 bytes was too small for the bytes that kind passes on); a room without a second player 30 minutes; a
room where nobody is left 5 minutes; a war at most 3 hours; the orders of a room at most 1.5 MB, in memory only. Who goes over is closed with a plain sentence, never quietly
cut. A room that comes to its end this way ends without a result, and says why. An hour of two busy people is 100 to 250 KB (*estimate*: 60 to 150 orders a minute each, 8 to 10
bytes and as much again for the head). All rooms together get 20 MB; when that is used, the room that keeps most ends. The server has one processor, 549 MB of memory with about 290 free and 6 GB of disk left: enough, and the
program is held at 150 MB by its service file (Node alone takes about 57 MB, the queues 20 MB and the orders 20 MB, so about 100 MB is the sum). The relay cannot see whether bytes are orders, so two people could use a room to send each other something else: slowly, and not worth it.

*Added when the relay was attacked on paper* (`relay/test/attack.test.js`; each test failed first). Our own numbers, all in `relay/limits.js`:

- A queued frame counts its bytes **and 128 more**: measured, a small piece takes about 100 bytes of memory beyond its bytes. The queues of all lines together are **20 MB** (was 60 MB, see above).
- Orders are packed into blocks of 4 KB (*corrected*: counting 128 bytes more for each order ended an honest war of two busy people after 20 to 60 minutes). Measured: 967 000 small orders take 20.8 MB and are counted as 20.0.
- A connection that has not upgraded yet: at most 40 at a time, cut after the hello time (5 s). Before this a crowd of silent connections was not counted at all.
- Addresses for the limits: an IPv6 address counts as its /64 network. The table of addresses holds 10 000 at most; a new address is refused with "The relay is full" when it is full.
- Wrong codes: 10 a minute per address (per /64), and **300 a minute from all addresses together**.
- A room of two people that does not start its war within 30 minutes ends (new reason 7). A Salt and Glow room ends after three hours, as a war does.
- Refusal 5 reads "Too many wrong codes" (the number is unchanged; the words no longer say "from this place", since the limit may be the global one).

**The relay keeps nothing about people.** No names, no accounts, no chat in the first version. It writes only: a room was made, a war began, ended, and why. Addresses are in memory
for the limits and are forgotten after an hour. Apache writes its usual log with addresses and times, as for every page there; the room code is never in it.

### A second kind of room, for Salt & Glow

Our other war game, Salt & Glow (RtsBevy), plans its own multiplayer (`docs/MULTIPLAYER.md` there) and can use the same relay. It works in another way: one of the players is the host, puts all
orders in one row and can send the whole war to somebody who comes back. So it needs less from the relay, and nothing above changes for Mare Nox:

- The `hello` gets one more number at its end: which game it is (Mare Nox 0, also when it is missing). One game cannot join the other's room.
- A room of this kind has one host and up to three guests. When the host leaves, it ends.
- One more message each way, `pass` (message 8 to the relay, 136 from it): a seat (1 byte), then bytes. A guest's go to the host whatever seat it names; the host's go to the seat named, or to all.
  There is no `start`, no `bundle`, no journal and no closing of seats; the relay keeps nothing of what it passes on.
- Its own limits in place of those for messages and bytes above: 16 KB a message, all of it counted, and the game cuts what is bigger; 16 KB a second for a guest; for the host 64 KB a second, and
  256 KB at once now and then, because a whole war is 13 to 67 KB packed (*measured*). What a slow receiver has not taken yet is memory of ours: above 256 KB its line is closed, and all lines
  together get 20 MB (*corrected* from 60 MB, see above). With the 20 MB of Mare Nox's orders that is 40 MB, and with Node's 57 MB about 100 MB, under the 150 MB of the service file.

Built first for whichever of the two games comes first; the room codes, the limits for an address, the service file and Apache's two lines are the same work for both.

If the relay is started again, also for a new version, the rooms are gone and the games say so. That is all right for now; it is started again only when nobody plays, or in an emergency.

## What changes in the core

Small things, and the first four are faults today, multiplayer or not:

| Where | What |
|---|---|
| `nox.c` `nox_order` | after the branch for stop (which is called with 0,0): refuse orders to the wall ring: way finding reads outside the map from there (*measured*: an order to 0,0 or 31,31 does it). Refuse an order code above 2 |
| `nox.c` `nox_hit` | refuse a target that is no unit or building |
| `work.c` `nox_can_build`, `ai.c` `nox_level` | refuse a kind or level that does not exist |
| `nox.c`, end of the tick | done on this branch: both sides losing their last building in one tick is `NOX_DRAW` (`nox_winner()`); see `core/README.md` |
| `nox.c` `nox_end()` | done: `nox_end(slot)` under `NOX_LINK`: a slot gives up (the other side wins), `NOX_NONE` agrees on a draw; nothing once the war is over |
| `save.c` `nox_checksum32()` | done: over `all_state` without `g_nev`/`g_ev`; `nox_checksum()` is unchanged. Numbers above |
| `nox.c` `nox_start` | done: clears the mission tags, `g_seeks`, `g_busy` and the mission state (`mission_reset`, `mission.c`); a war after another, or after a mission, gives the sums of a fresh program |
| new `core/link.c`, `link.h` | done: `link_read`, `link_write`, `link_sane`, `link_do`, `link_apply(slot, bytes, n)`, and mask helpers. Only with `NOX_LINK`, so the C64 does not get it. The checks of "The orders" are made in `link_do`, before the engine is called; a refused order changes nothing |
| `amiga/make.py` | not changed: the Amiga builds without `core/save.c` today, and the sum needs it. The 68000 estimate above says the sum must come in slices |

What the core cannot do, and what we leave as it is: the same side against itself (`nox_start` refuses it and units find their slot by their side: about ten places), and four
players (two slots, everywhere). Both are bigger jobs than the net itself.

The turrets of slot 0 fire before those of slot 1 in every tick. *Measured* (docs/BALANCE.md, round 10): the same wars with the turn order changed give the same checksum in all 9600 wars, and the duels give the same winners, so the order is left as it is. The computer's wars still favour the north-west corner (55 % of the decided ones, not the night), and that is not from the turrets nor the buildings' order either: the cause is open.

## What changes in the game

1. **Orders go one way out.** Today `ui.js` and `hand.c` call the core and look at the answer at once ("was it built?", "is it queued?", "did it fire?"). They must call *order this*
   and hear the answer from the war when the step has run. Alone the lead is 0, so the answer is at most one step away, and there is one way through the code that is tried every time
   anybody plays. During a pause the rounds go on, so a house can still be placed then.
2. **A pale house** stands where one was placed until it is really begun, and its price is held back from the sand shown. If the war says no, the reason is said then. It has no number
   before that step, so it takes no orders until it stands there really.
3. **"Me" is a number, not slot 0.** The views have it already (`view.js`, `ui.js`, `hand.c`); left are the camera at the start, "we are attacked", the music, the count at the end,
   and who won: about 9 places in `web/main.js`, 5 in `pc/game.c`, about 11 on the Amiga (`war.c`, `campaign.c`, `sfx.c`).
4. **Not together:** loading, saving, the save by itself (every other minute and when a page is hidden), *Again* and *Next* in the last box, and the page's test hooks. Pause and speed go as orders and everybody sees who did it.
5. **New pictures in the menu:** *Together* → *Make a room* (code, link, map, sides, who is ready) and *Join* (code). Waiting, gone, given up, draw, not the same version.
6. **Sharing a side:** both see the same sand and may order everything. Two orders to one unit in the same step: the later
   seat's stands; two that cost the last sand: the first one gets it. So the seats take turns at being first, by even and odd steps. The partner's chosen units have a thin ring in
   another colour, and a click with a key held says *look here*. The chosen units are not part of the war; they go as order 14, twice a second at most.

## Kinds of war, in order

| | What | Why there |
|---|---|---|
| 1 | One against one, on the maps that are alike from both ends | what most people mean by multiplayer |
| 2 | Two on one side against the computer | costs almost nothing more and needs no balance between people |
| 3 | The 18 missions with two on one side | the same, but every mission has to be tried: some give very little sand and few units to share |
| 4 | Watching, and looking at a war again | the journal is already the film; a third seat that sends nothing |
| later | the same side on both ends; two against two | big changes in the core |

**Maps:** boulders, crater, islands, plain, poor, rims and strait are the same seen from both ends. **Open** was not: 7 sand tiles near the north-west and 16 near the
south-east (*measured*). It is mended now: nine letters in the north-west changed, and the check in `core/maps/mapgen.py` fails a map that is not the same from both ends (docs/BALANCE.md, round 10). Only crater, open and rims have dark sand, so what costs helium cannot be had on the others; the menu must say so.

**Balance between people is not known.** All our numbers are against the computer. There the median war is 7 to 8 minutes, and 4 to 5 of 100 have no winner after 33. So together
needs *give up* and *draw*, and we count results (side, map, length; nothing about people) only if the owner wants it.

## Machine by machine

| | Wire | What it costs |
|---|---|---|
| **Web** | WebSocket | the engine is in the WebAssembly file; a worker as a clock, made inside the one page as the sound's is; the menu |
| **Windows** | WebSocket over TLS from the system's own WinHTTP (Windows 8 and later) | about one file; no library to ship |
| **Linux** | the same over the system's OpenSSL, found when the game starts; mbedTLS (Apache licence, its text then goes into the package) if that proves shaky | one file and a decision |
| **DOS** | serial cable, 16550, 9600 to 57600 baud, to another DOS machine, or to a PC that runs a small bridge to the relay | a serial driver. The game itself is the same C as Windows, so slot 1 and the orders come along |
| **Amiga** | serial, 9600 baud, 8N1 | a driver, and orders one way out in `panel.c`; with 40 units a side it makes 9.5 to 9.8 steps a second (*measured*), and the other then does too |
| **C64** | none | see below |

On a cable there is no relay. Each packet has a number (1 byte), a length (1) and a check (CRC-16, 2), and is sent again until the other end says it came. With the head of an empty bundle that
is 10 bytes; ten a second is 100 of the 960 bytes 9600 baud carries in a second. A bundle on a cable holds at most 64 bytes (67 ms); what does not fit goes into the next step's. The orders
inside are the same bytes.

**The slowest machine sets the pace.** Each says in its hello how many steps a second it can promise, and the relay puts the lower number in the start message.
Double speed is only offered when both can.

**C64.** There are 200 to 500 bytes left in the program (it changes with every mended fault), big wars run at 7 to 9 steps a second in the simulator, and our cartridge uses the addresses that the usual network and serial cartridges
want. So no net. What can be done is two people at **one** C64 on one side: one with the mouse, one with the joystick, and a second pointer. That needs no lockstep and no wire, only
memory, which has to be found first. It is not promised.

## Who writes what

Written so that lanes can work at the same time. `core/link.h`, `net/net.h`, `pc/pc.h` and this page belong to everybody: change them only by adding, in a commit of its own. DOS is built
from `pc/` too, so every commit of lane E must also pass the DOS build.

| Part | Files | Does | Done when |
|---|---|---|---|
| **A Core** | `core/` | the table above; `link.c`; the 32-bit sum | the checks give the same answer in C, WebAssembly, DOS and 68000 for the same million random bytes, and a sanitizer finds nothing |
| **B Engine** | `net/` (C89, no memory asked for, no clock, no sockets) | bundles, lead, waiting, leaving, coming back, sums, reports | two engines in one test program with delay, jitter and loss both ways; 1000 wars in virtual time |
| **C Relay** | `relay/` | as above | its own tests, a program that sends nonsense for a minute, and 40 rooms of made-up players under 150 MB |
| **D Web** | `web/` | worker, wire, one way for orders, "me", menu | two pages without a head play a whole war through a real relay in CI |
| **E PC** | `pc/` | WinHTTP, OpenSSL, one way for orders, "me", menu | Windows against Linux in CI, and either against web |
| **F Rules together** | `docs/`, `core/maps/open.txt`, `balance/` | the start lots, turret order, maps, missions for two, words in English and Danish | tables in `docs/BALANCE.md` |
| **G Wires for old machines** | `dos/`, `amiga/game/` | serial | two DOSBox-X joined in CI; two FS-UAE joined in CI; then real machines |

A and B first, together, with `link.h` and `net.h` agreed on the first day. C can start at once; it needs only the message table. D and E begin with orders one way out, which needs only A; the wire needs B, and E takes its menu from D. F can
start at once. G waits until D and E work.

## What is built now

*Measured on 2026-12-30 by the `two` job of `web.yml` (GitHub: Chromium, Firefox and WebKit; the relay on 127.0.0.1 in the same job).*

- **The relay** (`relay/`): rooms by a six-letter code, the seats, the orders passed on, the room's end. Its limits (rooms made per hour,
  open rooms and lines per address, wrong codes per minute, the seats and rooms at once) are set in `relay/limits.js`. Two versions meet
  only by the fingerprint: an old page is refused with reason 3.
- **The engine** (`net/net.c`): steps of 100 ms (50 ms at double speed), a checksum of the war at every step, orders one way out (0.3.0),
  a seat that goes silent is closed after ten seconds, and a line that comes back is caught up at full speed.
- **Two in the browser** (`web/`): the title's Together menu, the room page, the war for two, the wait line, pause, draw and give up, the
  report of a war that stopped being the same. The guest page on a phone and the host on a desk both run the same war.
- **The wire on Windows and Linux** (`pc/wire*.c`, `pc/meet.c`): a WebSocket over TLS from the system (WinHTTP on Windows; OpenSSL 3 or 1.1
  on Linux, opened when the game starts). The wire tests run on both (`pc/test/wire/run.mjs`). Details: docs/PC.md, "The wire" and "Together".
- **Every machine against every machine** (`pc/test/cross.mjs`, step 0.3.0 in `pc.yml`): the PC program and the page's engine in node play
  one war through the local relay, both ways, duel and shared side, 1000 steps at double speed. The sums are compared every tenth step.
  Measured on 2026-12-31 on this PC and on GitHub: the sums of both ends were the same in all four scenarios (98 or 99 steps compared in
  each, 0 different), and both duels had shots and losses on both ends.
- **The same war on Linux and Windows** (`pc/test/war_sums.py`, job `same-machines` of `pc.yml`): the smoke scripts' dumps must be the same bytes.

Numbers from the run of 2026-12-31 (`web/two.mjs`, run 52865784096, the report `two-report.txt` in the job's artifact). The duel's line goes
through a delay of 40 ms each way with 0 to 15 ms of jitter:

| What | Measured | Note |
|---|---|---|
| From an order to the engine's answer, at double speed | median 170 ms, 90 % under 198 ms | 44 orders of both pages, each one answered |
| Waits over 100 ms | none on either page in 91 s | |
| Lead between the two pages while they play | median 0 steps, largest 1 (the duel and the shared war) | counted in steps of the war, sampled while both play |
| Sums of both pages at the same step | 36, 42 and 24 steps compared, 0 different | every 50th step: the duel, the duel after a cut line, the shared war |
| Steps a second, the guest's page as if hidden | 20.0 over 30 s in Chromium, as the host | the page is told it is hidden and its timers run once a second; **not a really hidden tab**, which the test browsers do not make. Firefox and WebKit: 20.0 in an open tab |
| Bytes a second on the host's line | 177 out, 393 in (91 s) | the guest's line 16237 out and 36144 in in total |
| Actions in the run | 610 (builds 47, makes 178, orders 109, keys 83), 0 missed | |
| Time of the run | 347 s for the whole test | inside the job's limit of 12 minutes |

**Not measured yet:** a hidden tab that really is hidden; delay and loss between two real machines (the relay here is on loopback);
a war that runs for hours. The relay through Apache and TLS is measured with two engines on one machine (`web/live-relay.mjs`).

## Steps to the player

1. **0.3.0:** the core's faults mended, orders one way out, everything still alone. The player should see nothing but this: a click on the outermost ring does nothing, and a war that both lose
   at once is a draw. Proof: a new check in CI plays the old scripts with 0.2 and with this and compares the checksums; where they differ on purpose, it is written down why.
2. **0.3.0 (the browser part):** two in the browser, one against one and one side shared, by code or link, measured in CI. Not yet on the web server: the page says it is not to be had until the relay runs there. The PC part (Windows and Linux in the same rooms, `pc/test/cross.mjs`) is built; see "What is built now".
3. **0.3.1:** the relay on our web server beside the game (the two lines in Apache), and the first real line between two machines measured.
4. **0.3.2:** Windows and Linux in the same rooms. Coming back after falling out.
5. **0.4:** missions for two, watching, wars looked at again.
6. **0.5:** DOS and Amiga by cable; the C64 for two if there is room.

## How it is tested

- **No browser and no emulator on the owner's PC.** CI on GitHub does those; the engine's tests are plain C and Python.
- **Both ends, always:** delay, jitter and loss in both directions. Two processes for two wars, since the core has one war in a process.
- **Every kind of machine against every other** in CI, as recorded bundles: one machine writes the journal of a war, all others play it and must get the same sums. This runs from
  0.3.0 on, before there is any net.
- **Falling out in the middle of a fight** at a hundred different steps, also with a pause, a closed seat and a changed lead on the way.
- **Two processes through the real relay:** `net/test/relay_two.mjs` starts `relay/server.js` on a free loopback port and runs two `peer` engine processes over WebSockets (create, join, ready, start, random orders, a line cut and back in a new process, a seat closed after silence and the computer taking over). `net/test/run.py` runs it as `relay-two`; it takes about 40 seconds and all its processes end when it ends or fails.
- **Nonsense:** random bytes as orders, orders for the other's units, late, doubled and cut messages. The war goes on or ends with a message; it never crashes and never differs.
- **The release against this tree (step 0.3.0):** `tools/same_war.py` plays the same scripts with v0.2.0 and with this tree, and compares
  the dumps tick by tick (checksums, winner, orders with their ticks). A difference that is wanted is written in
  `core/test/wars/differs.txt` with the commit and the reason; anything else fails. "Same orders, n ticks later" is its own word there.
- **Recorded wars:** `core/test/wars/*.war` are journals (net/net.h) of nine skirmish wars, written by `tools/war_file.py record`. `rec.c` plays each
  one the way a player's program does: every order goes through `link_do` (core/link.c), and the bytes of each order it gave are written
  down, so a computer's own orders (made inside the tick) are never recorded; a computer that takes a slot is order 12, and the replay
  makes the computer's orders the same way. Three of the wars have a computer (one side, or both). The recorder stops if the core refuses
  an order it gave. Every journal carries the rules' fingerprint (`tools/rules_print.py`) and the 32-bit sums (`nox_checksum32`) after
  step 0, 10, 20 …; `play.c` (native at -O0 and -O2, and -m32 in CI) and `play.js` (WebAssembly in node) carry the orders out through
  `link_do`, check the 32-bit sums and print the 16-bit checksums. A journal with another fingerprint plays with a warning. `same.yml` plays
  them every time. Three recorded missions (`core/test/wars/msn-*.war`, one per side and one with two seats, played to their end) are in the same set.
  **Two 60-minute wars** (`core/test/wars/long-*.war`, 36000 steps each, seeded "good person" orders from both slots, `core/test/wars/rate.c`) are
  recorded and played by C at -O0 and -O2 and by WebAssembly; the whole `long` run takes about 6 seconds, so it runs in `same.yml` on every push.
  **Fault tests** (`core/test/wars_faults.py`, run by `core/test/run.py`): the same war with one order a step late, two orders of a step swapped, or a
  wrong side must each say NOT the same and at which step; the unchanged war must say same.
  **6502:** `core/test/wars/play6502.c` plays the first 100 steps of two journals in llvm-mos's simulator (`tools/war_file.py mos`, job `mos6502` in `same.yml`), and the 16-bit checksums must match the recorder's. *Measured in CI on 2026-12-30:* 300 steps of `qm-open` matched all 31 checksums; 300 steps of `mr-strait` did not finish in 40 minutes, so the window is 100 steps.
- **Same war on the plan's programs, every push:** `same.yml` builds the release and this tree once (job `build`), hands them on, and
  compares the 98 scripts of `pc/test/play.py` that play a war in 14 shards (`compare`); the other 15 (menus, pages, saves) are listed by
  `tools/same_war.py --list` and not compared. The release is v0.2.0 with this tree's map open (the one mended file of the map), so the
  rules are compared on the same map. *Measured on 2026-12-30 on this PC:* 98 scripts, 0 failures, every one "same".
- **DOS:** `WARPLAY.EXE` (dos/build.py `wars`, Open Watcom) plays the recorded wars in DOSBox-X (`dos.yml`, `dos/run.py wars`) and must print the recorder's
  checksums line for line. **Not done:** the 68000. The amiga build has no 32-bit sums, so a 68000 player would need the sums in slices first; `amiga.yml` runs no journal yet.
- **On the real line:** `web/live-relay.mjs` plays two engines on one machine through the relay on the web server, Apache and TLS (the numbers are under
  "The lead"). Two machines in two places are not tried yet.

## What can go wrong

| | |
|---|---|
| A difference between machines that only shows after half an hour | the report file, journals played by all machines in CI, the wide sum over the save's list |
| Orders one way out breaks the game alone | it is a version of its own (0.3.0), with all old play scripts |
| 300 ms feel slow | mark, voice and pale house at once; tried by a person before the menu is made |
| A hidden browser page stands still | measured first; else said to the other player |
| Apache closes a quiet line | a ping every 2 s when nothing else is sent; and bundles go on in a pause too |
| Two versions on the net after a new one is put up | the fingerprint refuses with "Load the page again"; only a new *relay* ends the rooms, a new game does not |
| Somebody fills the relay | the limits; and it can be switched off without the game alone noticing |

## For the owner to decide

1. **Shall it be built**, after 0.2 is finished?
2. **The relay on the web server:** a small program that runs all the time, and two lines in Apache's setup. Salt & Glow would use the same one.
3. **Fog that can be cheated:** all right between friends? The other way is a server that runs the war and hides things: far more work, and DOS, Amiga and cables fall out.
4. **Which first,** if not both at once: one against one, or two against the computer?
5. **The C64:** is two at one machine worth the memory it takes from something else?

The rest is settled as written here unless the owner says otherwise: no counting of results, the map *open* is mended, a war stopped after three hours has no result.
