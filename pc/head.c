/* The platform without a window: a script plays, pictures go to files. Usage: <program> <script>
 *   <program> make URL <script>          a war for two over the relay at URL (ws:// to 127.0.0.1 only, for tests; wss:// else): this
 *   <program> join URL CODE <script>     program makes the room or joins it, both are sides of a duel; no title, no menu. The clock is the
 *                                        real one then (a picture is 20 ms, as a war over the wire needs). Only built with PC_MEET.
 *   until own N KIND | until made N KIND   ours only: N finished houses of the kind, N units of the kind
 *   limit S                              from game second S on no until waits any more, but for until time
 *   clip TEXT                            the clipboard has this text (Ctrl+V on the join page puts the code in)
 *   until room seated | here | both | over | chosen   a war for two: we have the code, the other is in, both are ready, it is
 *                                        over, the partner on our side has chosen units
 *   until war                            waits until the war is on (the room has begun it)
 *   show                                 prints the houses (finished) and units of our slot, and our sand: "SHOW houses N units M sand S"
 *   wait N            N pictures (20 ms each)
 *   move X Y          the pointer jumps there
 *   down | up         the left button        rdown | rup   the right one
 *   click X Y         move, down, 2 pictures, up, 2 pictures            rclick X Y
 *   key NAME          pressed and let go: a letter, a digit, ESC, ENTER, SPACE, LEFT, RIGHT, UP, DOWN, TAB, CTRL, SHIFT, PGUP, PGDN
 *   hold NAME | free NAME
 *   shot FILE.png     the picture as it stands
 *   sound FILE.wav N  the next N pictures' sound (22050 Hz) goes to the file
 *   tile X Y          a click on the ground at tile X Y as the view stands (rtile: the right button). A tile off the screen
 *                     first gets a click on the small map, which moves the view there, as a player would do
 *   own KIND          a click on the first of our buildings of kind KIND (a number of core/tables.h, NOX_B_*); own? KIND: none is no error

 *   unit TAG          a click on our unit with the name TAG (0..7, the mission's names in the order of its timetable)
 *   until COND        waits (pictures) until COND holds, at most 900 game seconds, then the script fails:
 *                     time S | helium N | sand N | houses N KIND | units N KIND | gone N MASK (bit i: name i) | queue KIND N
 *                     (houses and units count both sides, as core/mission.c does)
 *                     | free N X,Y (no enemy unit within N tiles) | stand N X,Y (one of our fighters within N tiles)
 *                     (our first building of KIND has fewer than N packs waiting) | over (the war is won or lost)
 *   army MODE X Y     the core's orders (nox_order), not the mouse: every fighter of ours goes to X Y; MODE attack or move
 *   group KIND MODE X Y   the same for every unit of ours of that kind (a number of core/tables.h)
 *   hunt army TAG     the core's nox_hit: every fighter of ours shoots at the thing named TAG
 *   hunt kind K TAG, hunt unit I TAG   the same for every unit of ours of kind K, or for our unit with the name I
 *   me N              (before a free war starts) our slot is N, 0 or 1: our side is slot N, the computer has the other one
 *   own unit KIND     a click on the first of our units of kind KIND, as own does for a building
 *   until near N KIND X,Y   waits until one of ours of that kind is within N tiles of X,Y
 *   until says WORD   waits until a message on the map has WORD in it (the alarm of an attack on us: "Angreb" in Danish)
 *   check chosen N    N of our units are chosen
 *   give enemy        the computer's side gives up (nox_end, a test's shortcut): the war is won by ours
 *   put KIND X Y      a unit of the kind is put on the tile (nox_put_unit; the test's shortcut, as the core puts it: no cost)
 *   check view own KIND   our first building of KIND is on the map's window now (the camera shows it)
 *   ? LINE            LINE only while the war goes on (a repeat of an 'again' list after the war is won is skipped)
 *   sight | sight bld  (until only) an enemy unit, or an enemy building, that is in sight now: its cell is fog 3 for us (core/see.c)
 *   click sight unit | click sight bld   a click on the first such enemy, as tile does: the ground or the thing under it
 *   check hit unit | check hit bld       the script fails unless a fighter of ours is in attack mode, aimed at the last enemy clicked
 *                                        by click sight: the click was an attack (nox_hit), not a walk to the ground
 *   lead N            the engine's lead: an order is carried out N steps after it is given (alone it is 0; tests set it)
 *   set sand N        the core's sand of our side is N (a test's money)
 *   check sand N | check core N | check waits N | check pale N | check says WORD
 *                     the sand shown (the core's less the waits), the core's sand, the orders that wait, the pale houses, a message word
 *   until waits N     waits until at most N orders wait for an answer
 *   quit              (also at the end of the script) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc.h"
#ifdef PC_MEET
#include "meet.h"                         /* a war for two (make, join): the line and the clock */
#include "wire.h"                         /* wire_wait: a picture waits for the line, so a war over the wire is not held up */
#endif
/* the one a fighter was told to attack (the check of click sight); core/nox_int.h says the same */
extern nox_u8 u_prey[NOX_UNITS];

#define RATE 22050
static u8 pal[768];
static FILE *script, *wav;
static u32 ms, wav_n;
static int trace = -1;                    /* NOX_TRACE in the environment: every script line goes to stderr with its game second */
static int pause_, wav_left, after;       /* after: what a click still has to do */

static u32 crc_of(const u8 *p, u32 n, u32 c)
{
    int k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c;
}

static void be(u8 *p, u32 v) { p[0] = (u8)(v >> 24), p[1] = (u8)(v >> 16), p[2] = (u8)(v >> 8), p[3] = (u8)v; }

static void chunk(FILE *f, const char *name, const u8 *p, u32 n)
{
    u8 b[4];
    u32 c;
    be(b, n), fwrite(b, 1, 4, f), fwrite(name, 1, 4, f);
    if (n) fwrite(p, 1, n, f);
    c = crc_of(p, n, crc_of((const u8 *)name, 4, 0xFFFFFFFFu)) ^ 0xFFFFFFFFu;
    be(b, c), fwrite(b, 1, 4, f);
}

static void shot(const char *name)
{
    static u8 z[2 + SCR_H * (5 + SCR_W + 1) + 4];
    u8 h[13], *p = z;
    u32 a = 1, b = 0;
    int x, y, n = SCR_W + 1;
    FILE *f = fopen(name, "wb");
    if (!f) { printf("cannot write %s\n", name); exit(1); }
    *p++ = 0x78, *p++ = 1;
    for (y = 0; y < SCR_H; y++) {         /* a row a stored block */
        *p++ = (u8)(y == SCR_H - 1), *p++ = (u8)n, *p++ = (u8)(n >> 8), *p++ = (u8)~n, *p++ = (u8)(~n >> 8);
        *p++ = 0;
        b = (b + a) % 65521;
        for (x = 0; x < SCR_W; x++) {
            *p++ = scr[y * SCR_W + x];
            a = (a + scr[y * SCR_W + x]) % 65521;
            b = (b + a) % 65521;
        }
    }
    be(p, b << 16 | a), p += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be(h, SCR_W), be(h + 4, SCR_H), h[8] = 8, h[9] = 3, h[10] = h[11] = h[12] = 0;
    chunk(f, "IHDR", h, 13), chunk(f, "PLTE", pal, 768), chunk(f, "IDAT", z, (u32)(p - z)), chunk(f, "IEND", z, 0);
    fclose(f);
}

static void le32(u32 v) { fputc(v & 255, wav), fputc(v >> 8 & 255, wav), fputc(v >> 16 & 255, wav), fputc(v >> 24, wav); }

static void wav_head(u32 n)
{
    rewind(wav);
    fwrite("RIFF", 1, 4, wav), le32(36 + 2 * n), fwrite("WAVEfmt ", 1, 8, wav), le32(16), le32(1 | 1 << 16);
    le32(RATE), le32(2 * RATE), le32(2 | 16 << 16), fwrite("data", 1, 4, wav), le32(2 * n);
}

static int key_of(const char *s)
{
    static const struct { const char *name; int k; } NAMES[] = {{"ESC", K_ESC}, {"ENTER", K_ENTER}, {"SPACE", K_SPACE}, {"LEFT", K_LEFT},
        {"RIGHT", K_RIGHT}, {"UP", K_UP}, {"DOWN", K_DOWN}, {"CTRL", K_CTRL}, {"SHIFT", K_SHIFT}, {"TAB", K_TAB},
        {"PGUP", K_PGUP}, {"PGDN", K_PGDN}, {"BACK", K_BACK}, {"ALT", K_ALT}};
    unsigned i;
    for (i = 0; i < sizeof NAMES / sizeof *NAMES; i++) if (!strcmp(NAMES[i].name, s)) return NAMES[i].k;
    if (s[0] && !s[1]) return s[0];
    printf("no key %s\n", s);
    exit(1);
    return 0;
}

/* the Together page's copy: the code goes to the clipboard of the program (sdl.c); here the test reads it from the line COPIED */
static char clip[120];                    /* what the script's clip command put there, for Ctrl+V */
int plat_paste(char *to, int size) { strncpy(to, clip, (size_t)size - 1), to[size - 1] = 0; return to[0] != 0; }
void plat_copy(const char *utf8) { printf("COPIED %s\n", utf8); fflush(stdout); }

#ifdef PC_MEET
static int real_clock;                    /* a war for two: the clock is the real one (meet_clock), not 20 ms a picture */
#endif

int plat_start(int argc, char **argv)
{
    const char *file;
#ifdef PC_MEET
    if (argc >= 2 && !strcmp(argv[1], "--shared")) {    /* the host's war is the shared side (pc/meet.c meet_want_shared) */
        meet_want_shared();
        argv[1] = argv[0];
        argv++, argc--;
    }
    if (argc >= 3 && !strcmp(argv[1], "--relay")) {    /* the relay for the room's pages: only 127.0.0.1 or localhost is taken (meet.c) */
        meet_relay_option(argv[2]);
        meet_trace_set(1);                             /* the pages of the room: the sums are printed for the test (two.mjs) */
        real_clock = 1;
        argv[2] = argv[0];                             /* argv[0] (the name) is kept for the usage line */
        argv += 2, argc -= 2;
    }
    if (getenv("NOX_RELAY")) meet_relay_option(getenv("NOX_RELAY"));   /* the tests' relay (127.0.0.1 only: a closed port refuses the line) */
    file = argc >= 2 ? argv[1] : 0;
    if (argc >= 4 && !strcmp(argv[1], "make")) {
        meet_want(NET_MAKE, argv[2], 0);
        real_clock = 1;
        file = argv[3];
    } else if (argc >= 5 && !strcmp(argv[1], "join")) {
        meet_want(NET_JOIN, argv[2], argv[3]);
        real_clock = 1;
        file = argv[4];
    }
#else
    file = argc >= 2 ? argv[1] : 0;
#endif
    if (!file || !(script = fopen(file, "r"))) {
        printf("usage: %s <script>, or %s make URL <script>, or %s join URL CODE <script>; see pc/head.c\n", argv[0], argv[0], argv[0]);
        return 1;
    }
    in.x = 160, in.y = 100;
    snd_start(RATE);
    return 0;
}

void plat_end(void)
{
    if (wav) wav_head(wav_n), fclose(wav), wav = 0;
    fflush(stdout);
}

void plat_palette(const u8 *rgb, int first, int n) { memcpy(pal + 3 * first, rgb, (size_t)(3 * n)); }
u32 plat_ms(void)
{
#ifdef PC_MEET
    if (real_clock) return meet_clock();
#endif
    return ms;
}
void plat_sound(int on) { (void)on; }
void plat_alert(const char *text) { printf("%s\n", text); }
static int full_flag;                     /* no window: the setting is kept, nothing is shown */
void plat_full(int on) { full_flag = on != 0; }
int plat_is_full(void) { return full_flag; }

const char *plat_file(const char *name)
{
    static char path[260];
    const char *d = getenv("NOX_DATA");
    sprintf(path, "%.200s/%.40s", d ? d : "pc/built", name);
    return path;
}

const char *plat_save_file(const char *name) { return plat_file(name); }   /* the test's own folder, as the data */

static void press(int k) { in.held[k & 127] = 1; if (in.n_hit < 16) in.hit[in.n_hit++] = (u8)k; }

static int queued_moved;                   /* the queued line comes after a small map click: the view is moved */
static char queued[400];                  /* a line done before the next line of the file: a tile click after the view moved, or a line
                                             that waits for the words of a mission to be read */
static char until_c[120];                 /* the condition an until waits for; waiting: an until is on */
static int waiting, until_pics;
#define UNTIL_MAX 45000                   /* pictures: 900 game seconds (50 pictures a game second at speed 1) */

static void fail_script(const char *why)
{
    printf("the script says: %s\n", why);
    exit(1);
}

/* the dot of the middle of tile tx, ty once the small map has centred the view on it (view_look: the same sums, the view kept on
 * the map). The head does not read the view: the small map click always centres it first */
static void tile_dot(int tx, int ty, int *x, int *y)
{
    int mx = NOX_W * TILE - MAP_WW, my = NOX_W * TILE - MAP_HH;
    int cx = TILE * tx + TILE / 2 - MAP_WW / 2, cy = TILE * ty + TILE / 2 - MAP_HH / 2;
    cx = cx < 0 ? 0 : cx > mx ? mx : cx;
    cy = cy < 0 ? 0 : cy > my ? my : cy;
    *x = TILE * tx + TILE / 2 - cx + MAP_X;
    *y = TILE * ty + TILE / 2 - cy + MAP_Y;
}

/* a click (right: the right button) on the ground at a tile: a click on the small map first, which centres the view there, and the
 * tile click is queued and comes after it (queued_moved: the view has been moved already) */
static void tile_click(int right, int tx, int ty, int moved)
{
    int x, y;
    if (tx < 0 || ty < 0 || tx >= NOX_W || ty >= NOX_W) fail_script("a tile outside the map");
    if (nox_winner() != NOX_NONE) fail_script("the war is over before the tile click");
    if (!moved) {
        sprintf(queued, "%s %d %d", right ? "rtile" : "tile", tx, ty);
        queued_moved = 1;
        in.x = SMALL_X + 2 * tx + 1, in.y = SMALL_Y + 2 * ty + 1;
        in.left = in.left_hit = 1, after = 1, pause_ = 3;
        return;
    }
    tile_dot(tx, ty, &x, &y);
    in.x = x, in.y = y;
    if (right) in.right = in.right_hit = 1;
    else in.left = in.left_hit = 1;
    after = 1, pause_ = 1;
}

static int own_bld(int kind)              /* our first building of this kind, or -1 */
{
    int b, lo = (int)me * NOX_BPS;
    for (b = lo; b < lo + NOX_BPS; b++) if (b_kind[b] == kind) return b;
    return -1;
}

/* our first unit of this kind, or -1 */
static int own_unit(int kind)
{
    int u, lo = (int)me * NOX_UPS;
    for (u = lo; u < lo + NOX_UPS; u++) if (u_kind[u] == kind) return u;
    return -1;
}

/* the larger of the two distances in tiles (the one a mission counts a unit near with) */
static int max_d(int x1, int y1, int x2, int y2)
{
    int dx = x1 - x2, dy = y1 - y2;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx > dy ? dx : dy;
}

/* the first enemy unit (bld 0) or building (bld 1) that is in sight now: its cell has fog 3 for us, the value the views must
 * take as seen (pc/hand.c seen()). -1: none */
static int enemy_in_sight(int bld)
{
    int i;
    if (!bld) {
        for (i = 0; i < 2 * NOX_UPS; i++)
            if (u_kind[i] != NOX_NONE && NOX_USLOT(i) != (int)me && s_fog[me][NOX_CELL(u_x[i], u_y[i])] == 3) return i;
    } else {
        for (i = 0; i < NOX_BLDS; i++)
            if (b_kind[i] != NOX_NONE && NOX_BSLOT(i) != (int)me && s_fog[me][NOX_CELL(b_x[i], b_y[i])] == 3) return i;
    }
    return -1;
}

/* the code of the last enemy clicked by "click sight": a unit's number, or a building's with NOX_BLD (as the core's nox_hit takes it) */
static int sight_code;

/* 1 when an until's condition holds (the words after until: see the usage at the top) */
static int holds(const char *c)
{
    int n = 0, k = 0, b, u, i, cnt = 0, x, y, lo;
    if (sscanf(c, "time %d", &n) == 1) return nox_ticks() >= 10 * n;
    if (!strcmp(c, "war")) return game_in_war();
#ifdef PC_MEET
    if (!strcmp(c, "waitbox")) return game_wait_box();      /* the war for two's choice box (pc/game.c) */
#endif
    if (sscanf(c, "helium %d", &n) == 1) return g_he4[me] / 4 >= n;
    if (sscanf(c, "sand %d", &n) == 1) return g_sand[me] >= n;
    if (sscanf(c, "near %d %d %d,%d", &n, &k, &x, &y) == 4) {   /* one of ours of kind k within n tiles of x,y */
        for (u = (int)me * NOX_UPS; u < (int)me * NOX_UPS + NOX_UPS; u++)
            if (u_kind[u] == k && max_d(u_x[u], u_y[u], x, y) <= n) return 1;
        return 0;
    }
    if (!strncmp(c, "says ", 5)) return hand_says(c + 5);
    if (sscanf(c, "houses %d %d", &n, &k) == 2) {
        for (b = 0; b < NOX_BLDS; b++) if (b_kind[b] == k && !b_left[b]) cnt++;     /* both sides, as the core's mission counts */
        return cnt >= n;
    }
    if (sscanf(c, "own %d %d", &n, &k) == 2) {                  /* ours only: n finished houses of kind k */
        lo = (int)me * NOX_BPS;
        for (b = lo; b < lo + NOX_BPS; b++) if (b_kind[b] == k && !b_left[b]) cnt++;
        return cnt >= n;
    }
    if (sscanf(c, "made %d %d", &n, &k) == 2) {                 /* ours only: n units of kind k */
        lo = (int)me * NOX_UPS;
        for (u = lo; u < lo + NOX_UPS; u++) if (u_kind[u] == k) cnt++;
        return cnt >= n;
    }
    if (sscanf(c, "units %d %d", &n, &k) == 2) {
        for (u = 0; u < NOX_UNITS; u++) if (u_kind[u] == k) cnt++;
        return cnt >= n;
    }
    if (sscanf(c, "gone %d %d", &n, &k) == 2) {
        for (i = 0; i < 8; i++) if (k >> i & 1 && g_tag[i] == NOX_GONE) cnt++;
        return cnt >= n;
    }
    if (sscanf(c, "queue %d %d", &k, &n) == 2) {
        b = own_bld(k);
        return b >= 0 && b_qn[b] < n;
    }
    if (sscanf(c, "free %d %d,%d", &n, &k, &b) == 3) {          /* no unit of the enemy within n tiles of k,b */
        lo = (1 - (int)me) * NOX_UPS;
        for (u = lo; u < lo + NOX_UPS; u++)
            if (u_kind[u] != NOX_NONE && max_d(u_x[u], u_y[u], k, b) <= n) return 0;
        return 1;
    }
    if (sscanf(c, "stand %d %d,%d", &n, &k, &b) == 3) {         /* one of our fighters within n tiles of k,b */
        lo = (int)me * NOX_UPS;
        for (u = lo; u < lo + NOX_UPS; u++)
            if (u_kind[u] != NOX_NONE && nox_u_damage[u_kind[u]] && max_d(u_x[u], u_y[u], k, b) <= n) return 1;
        return 0;
    }
#ifdef PC_MEET                      /* the room's waits: the war for two is in the program only with PC_MEET (head-dump is not) */
    if (!strcmp(c, "room seated")) return meet_seated();      /* the seat has the room's code (meet.c) */
    if (!strcmp(c, "room here")) return meet_here(1);         /* the other seat is in the room */
    if (!strcmp(c, "room both")) return meet_both_ready();    /* both seats are ready: the host may start */
    if (!strcmp(c, "room chosen")) return game_in_war() && game_partner_chosen() > 0;   /* the partner on our side has chosen units */
    if (!strcmp(c, "room over")) return meet_state() == MEET_OVER;   /* the relay could not be reached, refused or closed the room */
#endif
    if (!strcmp(c, "over")) return nox_winner() != NOX_NONE;
    if (!strcmp(c, "won")) {                /* a lost war ends the script at once: it cannot be won then */
        if (nox_winner() == NOX_NONE) return 0;
        if (nox_winner() == g_side[me]) return 1;
        fail_script("the war is lost");
    }
    if (sscanf(c, "waits %d", &n) == 1) return hand_waiting() <= n;     /* our orders that wait for an answer: at most n */
    if (!strcmp(c, "sight")) return enemy_in_sight(0) >= 0;
    if (!strcmp(c, "sight bld")) return enemy_in_sight(1) >= 0;
    if (!strcmp(c, "reading")) return !hand_saying();   /* the words of a mission are up: a click or a key would only close them */
    fail_script(c);
    return 0;
}

/* 1 when an until may go on: its condition holds, or the war is over (then only won and over look at the war; a finished war has no
 * more of the plan to wait for) */
static int limit_s;                       /* limit S: from this game second on no until waits (a war for two: the sand or the house may never come) */
static int passes(const char *c)
{
    if (!strcmp(c, "war") || !strcmp(c, "waitbox") || (!strncmp(c, "room ", 5) && strcmp(c, "room chosen"))) return holds(c);   /* before a war the core has a winner (0) */
    if (nox_winner() != NOX_NONE && strcmp(c, "won") && strcmp(c, "over")) return 1;
    if (limit_s && nox_ticks() >= 10 * limit_s && strncmp(c, "time ", 5)) return 1;
    return holds(c);
}

/* the core's orders: every fighter of ours (it has a damage) goes to the tile, or attacks what it meets there; kind >= 0: every unit of
 * that kind instead */
static void army(int kind, int attack, int x, int y)
{
    int u, lo = (int)me * NOX_UPS;
    for (u = lo; u < lo + NOX_UPS; u++) {
        if (u_kind[u] == NOX_NONE || u_mode[u] == NOX_UNDER || u_mode[u] == NOX_FLY) continue;
        if (kind < 0 ? !nox_u_damage[u_kind[u]] : u_kind[u] != kind) continue;
        nox_order((nox_u8)u, (nox_u8)(attack ? NOX_ATTACK : NOX_MOVE), (nox_u8)x, (nox_u8)y);
    }
}

void plat_frame(void)
{
    static i16 s[RATE / 50];
    static int let_key;
    char line[400], w[5][256], c[120];
    int i, n, k, t, moved;
    ms += 20;
#ifdef PC_MEET
    if (real_clock) {                   /* a picture is 20 ms of the real clock, however many messages wake it; a program that never
                                           opened the line has nothing that wakes it, and sleeps */
        static u32 next_at;
        u32 now = meet_clock();
        if (!next_at || now - next_at < 0x80000000u) {
            next_at = now + 20;         /* the script's next word; a machine that is late does not hurry */
        } else {
            wire_wait(next_at - now);   /* a message from the line is read at once: the game's picture, not the script's */
            now = meet_clock();
            if (next_at - now < 0x80000000u && next_at != now) {
                in.left_hit = in.right_hit = in.left_up = in.n_hit = 0, in.wheel = 0;
                return;
            }
            next_at += 20;
        }
    }
#endif
    snd_mix(s, RATE / 50);
    if (wav_left) {
        for (i = 0; i < RATE / 50; i++) fputc(s[i] & 255, wav), fputc(s[i] >> 8 & 255, wav);
        wav_n += RATE / 50;
        if (!--wav_left) wav_head(wav_n), fclose(wav), wav = 0;
    }
    in.left_hit = in.right_hit = in.left_up = in.n_hit = 0, in.wheel = 0;
    if (let_key) in.held[let_key] = 0, let_key = 0;
    if (trace < 0) trace = getenv("NOX_TRACE") != 0;
    if (pause_ > 0) { pause_--; return; }
    if (after) {
        if (in.left) in.left = 0, in.left_up = 1;
        in.right = 0, after = 0, pause_ = 1;
        return;
    }
    if (waiting) {
        if (!passes(until_c)) {
            if (++until_pics > UNTIL_MAX) {
                printf("the script says: until %s did not hold in 900 game seconds\n", until_c);
                exit(1);
            }
            return;
        }
        waiting = 0;
    }
    for (;;) {
        if (queued[0]) {
            strcpy(line, queued);
            queued[0] = 0;
            moved = queued_moved;
            queued_moved = 0;
        } else {
            if (!fgets(line, sizeof line, script)) break;
            if (!strchr(line, '\n') && !feof(script)) { printf("the script says: a line is longer than 399 bytes: %.40s\n", line); exit(1); }
            moved = 0;
        }
        if (trace) fprintf(stderr, "%6lu %s", (unsigned long)(nox_ticks() / 10), line);   /* NOX_TRACE set: each line with its game second */
        if (line[0] == '?' && line[1] == ' ') {       /* a line that only counts while the war goes on (the repeats of an 'again' list) */
            if (nox_winner() != NOX_NONE) continue;
            memmove(line, line + 2, strlen(line + 2) + 1);
        }
        n = sscanf(line, "%255s %255s %255s %255s %255s", w[0], w[1], w[2], w[3], w[4]);
        if (n < 1 || w[0][0] == '#') continue;
        if (hand_saying() && nox_winner() == NOX_NONE && (!strcmp(w[0], "click") || !strcmp(w[0], "rclick") || !strcmp(w[0], "tile") || !strcmp(w[0], "rtile") ||
                              !strcmp(w[0], "own") || !strcmp(w[0], "own?") || !strcmp(w[0], "unit") || (!strcmp(w[0], "key") && strcmp(w[1], "ENTER")) ||
                              !strcmp(w[0], "hold"))) {       /* ENTER is never held: it is what closes the words of a won war */
            strcpy(queued, line);            /* the words of the mission are up: the line waits until they are read */
            strcpy(until_c, "reading");
            until_pics = 0;
            waiting = 1;
            return;
        }
        if (!strcmp(w[0], "wait") && n > 1) { pause_ = atoi(w[1]) - 1; return; }
        if (!strcmp(w[0], "move") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]); return; }
        if (!strcmp(w[0], "down")) { in.left = in.left_hit = 1; return; }
        if (!strcmp(w[0], "up")) { in.left = 0, in.left_up = 1; return; }
        if (!strcmp(w[0], "rdown")) { in.right = in.right_hit = 1; return; }
        if (!strcmp(w[0], "rup")) { in.right = 0; return; }
        if (!strcmp(w[0], "click") && n > 2 && !strcmp(w[1], "sight")) {   /* click sight unit | bld: the first enemy in sight now */
            int bld = !strcmp(w[2], "bld");
            k = enemy_in_sight(bld);
            if (k < 0) fail_script(line);
            sight_code = bld ? (k | NOX_BLD) : k;
            tile_click(0, bld ? b_x[k] : u_x[k], bld ? b_y[k] : u_y[k], 0);
            return;
        }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "hit")) {     /* check hit unit | bld: the click was an attack */
            int ok = 0;
            for (i = (int)me * NOX_UPS; i < (int)me * NOX_UPS + NOX_UPS; i++)
                if (u_kind[i] != NOX_NONE && u_mode[i] == NOX_ATTACK && (int)u_prey[i] == sight_code) ok = 1;
            if (!ok) { printf("the script says: %s", line); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "click") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]), in.left = in.left_hit = 1, after = 1, pause_ = 1; return; }
        if (!strcmp(w[0], "rclick") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]), in.right = in.right_hit = 1, after = 1, pause_ = 1; return; }
        if (!strcmp(w[0], "tile") && n > 2) { tile_click(0, atoi(w[1]), atoi(w[2]), moved); return; }
        if (!strcmp(w[0], "rtile") && n > 2) { tile_click(1, atoi(w[1]), atoi(w[2]), moved); return; }
        if (!strcmp(w[0], "me") && n > 1) { game_me(atoi(w[1])); continue; }      /* the slot of the player in the free war begun next */
        if (!strcmp(w[0], "own") && n > 2 && !strcmp(w[1], "unit")) {          /* own unit KIND: our first unit of that kind */
            k = own_unit(atoi(w[2]));
            if (k < 0) fail_script(line);
            tile_click(0, u_x[k], u_y[k], 0);
            return;
        }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "chosen")) {
            if (hand_sel_n() != atoi(w[2])) { printf("the script says: %s (%d chosen)\n", line, hand_sel_n()); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "check") && n > 3 && !strcmp(w[1], "view") && !strcmp(w[2], "own")) {   /* our first building of the kind is on the window */
            int bx, by;
            k = own_bld(atoi(w[3]));
            if (k < 0) fail_script(line);
            bx = TILE * b_x[k], by = TILE * b_y[k];
            if (bx < cam_x || bx >= cam_x + MAP_WW || by < cam_y || by >= cam_y + MAP_HH) { printf("the script says: %s (not on the window)\n", line); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "own") && n > 1) {
            k = own_bld(atoi(w[1]));
            if (k < 0) fail_script(line);
            tile_click(0, b_x[k], b_y[k], 0);
            return;
        }
        if (!strcmp(w[0], "own?") && n > 1) {     /* as own, but nothing happens when we have none of that kind */
            k = own_bld(atoi(w[1]));
            if (k >= 0) tile_click(0, b_x[k], b_y[k], 0);
            if (k >= 0) return;
            continue;
        }
        if (!strcmp(w[0], "unit") && n > 1) {
            t = g_tag[atoi(w[1]) & 7];
            if (t == NOX_GONE || t == NOX_NONE) fail_script(line);
            if (t & NOX_BLD) tile_click(0, b_x[t & 127], b_y[t & 127], 0);
            else tile_click(0, u_x[t], u_y[t], 0);
            return;
        }
        if (!strcmp(w[0], "until") && n > 1) {
            strcpy(c, line + 6);
            c[strcspn(c, "\r\n")] = 0;
            strcpy(until_c, c);
            until_pics = 0;
            if (passes(c)) continue;
            waiting = 1;
            return;
        }
        if (!strcmp(w[0], "army") && n > 3) { army(-1, !strcmp(w[1], "attack"), atoi(w[2]), atoi(w[3])); continue; }
        if (!strcmp(w[0], "group") && n > 4) { army(atoi(w[1]), !strcmp(w[2], "attack"), atoi(w[3]), atoi(w[4])); continue; }
        if (!strcmp(w[0], "hunt") && n > 2) {    /* hunt army TAG | hunt kind K TAG | hunt unit I TAG: they shoot at the named one */
            t = g_tag[atoi(w[n - 1]) & 7];
            if (t != NOX_GONE && t != NOX_NONE)
                for (i = (int)me * NOX_UPS; i < (int)me * NOX_UPS + NOX_UPS; i++) {
                    if (u_kind[i] == NOX_NONE) continue;
                    if (!strcmp(w[1], "army")) {
                        if (!nox_u_damage[u_kind[i]] || u_mode[i] == NOX_UNDER || u_mode[i] == NOX_FLY) continue;
                    } else if (!strcmp(w[1], "kind")) {
                        if (n < 4 || u_kind[i] != atoi(w[2])) continue;
                    } else if (n < 4 || i != g_tag[atoi(w[2]) & 7]) continue;
                    nox_hit((nox_u8)i, (nox_u8)t);
                }
            continue;
        }
        if (!strcmp(w[0], "limit") && n > 1) { limit_s = atoi(w[1]); continue; }
        if (!strcmp(w[0], "clip")) {            /* clip TEXT: the clipboard has this text (Ctrl+V on the join page) */
            strncpy(clip, line + 5, sizeof clip - 1), clip[strcspn(clip, "\r\n")] = 0;
            continue;
        }
        if (!strcmp(w[0], "key") && n > 1) { press(let_key = key_of(w[1])); return; }
        if (!strcmp(w[0], "hold") && n > 1) { press(key_of(w[1])); return; }
        if (!strcmp(w[0], "free") && n > 1) { in.held[key_of(w[1]) & 127] = 0; return; }
        if (!strcmp(w[0], "shot") && n > 1) { shot(w[1]); continue; }
        if (!strcmp(w[0], "sound") && n > 2) { if (!(wav = fopen(w[1], "wb"))) exit(1); wav_n = 0, wav_head(0), wav_left = atoi(w[2]); continue; }
        if (!strcmp(w[0], "close")) { in.quit = in.closed = 1; continue; }     /* the window's close: a war asks first */
        if (!strcmp(w[0], "expect") && n > 1) {                            /* expect war | title: the script fails when it is not so */
            if ((!strcmp(w[1], "war")) != (game_in_war() != 0)) { printf("the script says: %s", line); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "put") && n > 3) {
            if (nox_put_unit((nox_u8)atoi(w[1]), (nox_u8)atoi(w[2]), (nox_u8)atoi(w[3])) == NOX_NONE) fail_script(line);
            continue;
        }
        if (!strcmp(w[0], "give") && n > 1 && !strcmp(w[1], "enemy")) { nox_end((nox_u8)(1 - me)); continue; }
        if (!strcmp(w[0], "lead") && n > 1) { game_lead(atoi(w[1])); continue; }      /* the engine's lead: an order waits that many steps */
        if (!strcmp(w[0], "set") && n > 2 && !strcmp(w[1], "sand")) { g_sand[me] = (nox_u16)atoi(w[2]); continue; }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "sand")) {    /* the sand shown: the core's less what waits */
            if (hand_sand_shown() != atoi(w[2])) { printf("the script says: %s (the sand shown is %d)\n", line, hand_sand_shown()); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "core")) {    /* the core's own sand */
            if (g_sand[me] != atoi(w[2])) { printf("the script says: %s (the core has %d)\n", line, (int)g_sand[me]); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "waits")) {   /* orders that wait for an answer */
            if (hand_waiting() != atoi(w[2])) { printf("the script says: %s (%d wait)\n", line, hand_waiting()); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "pale")) {    /* houses drawn pale */
            if (hand_pale() != atoi(w[2])) { printf("the script says: %s (%d pale)\n", line, hand_pale()); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "check") && n > 2 && !strcmp(w[1], "says")) {    /* a message on the map has this word in it */
            if (!hand_says(w[2])) { printf("the script says: %s", line); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "show")) {         /* our houses (finished), our units and sand: for the tests of a war for two */
            int houses = 0, units = 0, bi, ui;
            long n_orders, n_shots, n_deaths;
            for (bi = (int)me * NOX_BPS; bi < (int)me * NOX_BPS + NOX_BPS; bi++) if (b_kind[bi] != NOX_NONE && !b_left[bi]) houses++;
            for (ui = (int)me * NOX_UPS; ui < (int)me * NOX_UPS + NOX_UPS; ui++) if (u_kind[ui] != NOX_NONE) units++;
            printf("SHOW houses %d units %d sand %d\n", houses, units, (int)g_sand[me]);
            game_counts(&n_orders, &n_shots, &n_deaths);
            printf("ORDERS %ld shots %ld deaths %ld\n", n_orders, n_shots, n_deaths);
#ifdef PC_MEET
            printf("PARTNER %d\n", real_clock ? game_partner_chosen() : 0);     /* the units the partner on our side has chosen */
#endif
            fflush(stdout);
            continue;
        }
        if (!strcmp(w[0], "quit")) break;
        printf("the script says: %s", line);
        exit(1);
    }
    in.quit = 1;
}
