/* The mouse and the keyboard (input.h). Plain C89, no operating system: the mouse is read from the counters of port 1
   (JOY0DAT: the low byte moves across, the high byte down), the left button is CIA-A's line 6, the right one is POT bit 10.
   The keyboard sends one byte a key event on CIA-A's serial port: the byte is the key code inverted and rotated, its top bit
   says "released". The keyboard waits for the handshake (CIA-A's SPMODE pulse) before it sends the next one. */
#include "input.h"

#define REG(off) (*(volatile nox_u16 *)(0xDFF000UL + (off)))
#define JOY0DAT 0x00A
#define POTINP 0x016
#define CIAA_PRA (*(volatile nox_u8 *)0xBFE001UL)
#define CIAA_SDR (*(volatile nox_u8 *)0xBFEC01UL)
#define CIAA_ICR (*(volatile nox_u8 *)0xBFED01UL)      /* reading it clears the flags: bit 3 is the serial port's */
#define CIAA_CRA (*(volatile nox_u8 *)0xBFEE01UL)      /* bit 6: SPMODE, 1 the serial line is an output (the handshake) */

#define SCREEN_W 320
#define SCREEN_H 256
#define KEYS 8
#define EVQ 8                          /* button edges kept for the hand (in_event): two clicks in a picture are both there */
#define HANDSHAKE_LOOPS 300            /* about 0.5 ms at 7 MHz (a volatile loop of about 15 cycles a turn); not measured */

static int mx, my;
static nox_u8 prev_jx, prev_jy;
static int left, right;
struct edge {
    int x, y, ready;
};
static struct edge pending[IN_EDGES], current[IN_EDGES];
static int keys[KEYS], keys_n;
static nox_u8 held[16];                /* one bit a key code (0 .. 127): set by its press, cleared by its key-up code (in_held) */

/* Every button edge also goes into a queue of EVQ places, in the order it happened, with its place: two clicks in one picture
   are both kept (the hand takes them one by one, in_event). A full queue drops the newest edge and counts it. */
struct event {
    int kind, x, y;
};
static struct event events[EVQ];
static int ev_head, ev_n, ev_lost;

/* The handshake holds the serial line low for a while. The loop's counter is volatile: GCC at -Os deletes a plain empty loop,
   and then the line was low for only a few microseconds (seen in the assembly listing). */
static void handshake(void)
{
    volatile unsigned long i;
    CIAA_CRA = (nox_u8)(CIAA_CRA | 0x40);
    for (i = 0; i < HANDSHAKE_LOOPS; i++)
        ;
    CIAA_CRA = (nox_u8)(CIAA_CRA & ~0x40);
}

static void key_event(nox_u8 byte)
{
    nox_u8 raw = (nox_u8)~byte;
    nox_u8 code = (nox_u8)((raw >> 1) | (raw << 7));     /* ror.b #1 */
    if (code & 0x80) {                                    /* released: the key-up code is the key's code plus $80 */
        code &= 0x7F;
        if (code < 0x78)
            held[code >> 3] &= (nox_u8)~(1 << (code & 7));
        return;
    }
    code &= 0x7F;
    if (code >= 0x78)                                     /* the keyboard's own messages (power-up and the like) */
        return;
    held[code >> 3] |= (nox_u8)(1 << (code & 7));
    if (keys_n < KEYS) {
        keys[keys_n] = code;
        keys_n++;
    }
}

void in_start(void)
{
    nox_u16 joy = REG(JOY0DAT);
    prev_jx = (nox_u8)(joy & 0xFF);
    prev_jy = (nox_u8)(joy >> 8);
    mx = SCREEN_W / 2;
    my = SCREEN_H / 2;
    left = right = 0;
    in_flush();
}

static void queue_push(int kind, int x, int y)
{
    int at;
    if (ev_n >= EVQ) {
        ev_lost++;
        return;
    }
    at = (ev_head + ev_n) % EVQ;
    events[at].kind = kind;
    events[at].x = x;
    events[at].y = y;
    ev_n++;
}

static void record_edge(int edge)
{
    pending[edge].x = mx;
    pending[edge].y = my;
    pending[edge].ready = 1;
    queue_push(edge, mx, my);
}

void in_poll(void)
{
    nox_u16 joy = REG(JOY0DAT);
    nox_u8 jx = (nox_u8)(joy & 0xFF), jy = (nox_u8)(joy >> 8);
    int dx = (nox_u8)(jx - prev_jx), dy = (nox_u8)(jy - prev_jy);
    int now_left = !(CIAA_PRA & 0x40), now_right = !(REG(POTINP) & 0x0400);
    nox_u8 icr;

    if (dx > 127)
        dx -= 256;
    if (dy > 127)
        dy -= 256;
    prev_jx = jx;
    prev_jy = jy;
    mx += dx;
    my += dy;
    if (mx < 0)
        mx = 0;
    if (mx > SCREEN_W - 1)
        mx = SCREEN_W - 1;
    if (my < 0)
        my = 0;
    if (my > SCREEN_H - 1)
        my = SCREEN_H - 1;

    if (now_left != left)
        record_edge(now_left ? IN_LEFT_DOWN : IN_LEFT_UP);
    if (now_right && !right)
        record_edge(IN_RIGHT_DOWN);
    left = now_left;
    right = now_right;

    icr = CIAA_ICR;
    if (icr & 0x08) {
        nox_u8 byte = CIAA_SDR;
        handshake();
        key_event(byte);
    }
}

void in_frame(void)
{
    int i;
    in_poll();
    for (i = 0; i < IN_EDGES; i++) {
        current[i].x = pending[i].x;
        current[i].y = pending[i].y;
        current[i].ready = pending[i].ready;
        pending[i].ready = 0;
    }
}

int in_x(void)
{
    return mx;
}

int in_y(void)
{
    return my;
}

int in_left(void)
{
    return left;
}

int in_left_press(void)
{
    return current[IN_LEFT_DOWN].ready;
}

int in_left_release(void)
{
    return current[IN_LEFT_UP].ready;
}

int in_right_press(void)
{
    return current[IN_RIGHT_DOWN].ready;
}

int in_edge(int edge, int *x, int *y)
{
    if (!current[edge].ready)
        return 0;
    *x = current[edge].x;
    *y = current[edge].y;
    return 1;
}

/* The next button edge, oldest first: its kind (IN_LEFT_DOWN, IN_LEFT_UP, IN_RIGHT_DOWN) and its place. 0 when none waits. */
int in_event(int *kind, int *x, int *y)
{
    if (!ev_n)
        return 0;
    *kind = events[ev_head].kind;
    *x = events[ev_head].x;
    *y = events[ev_head].y;
    ev_head = (ev_head + 1) % EVQ;
    ev_n--;
    return 1;
}

/* Discard the queued edges only (the hand's start: a click from before the war is not the war's). */
void in_flush_edges(void)
{
    ev_head = ev_n = 0;
}

int in_held(int code)
{
    if (code < 0 || code >= 0x78)
        return 0;
    return (held[code >> 3] >> (code & 7)) & 1;
}

int in_key(void)
{
    int code, i;
    if (!keys_n)
        return -1;
    code = keys[0];
    for (i = 1; i < keys_n; i++)
        keys[i - 1] = keys[i];
    keys_n--;
    return code;
}

void in_cancel(void)
{
    keys[0] = KEY_ESC;
    keys_n = 1;
}

void in_flush(void)
{
    int i;
    for (i = 0; i < IN_EDGES; i++)
        current[i].ready = pending[i].ready = 0;
    keys_n = 0;
    in_flush_edges();
}
