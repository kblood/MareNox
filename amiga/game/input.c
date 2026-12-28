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
#define HANDSHAKE_LOOPS 300            /* about 0.5 ms at 7 MHz (a volatile loop of about 15 cycles a turn); not measured */

static int mx, my;
static nox_u8 prev_jx, prev_jy;
static int left, right, left_hit, left_up, right_hit;
static int keys[KEYS], keys_n;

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
    if (code & 0x80)                                      /* released */
        return;
    code &= 0x7F;
    if (code >= 0x78)                                     /* the keyboard's own messages (power-up and the like) */
        return;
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
    left = right = left_hit = left_up = right_hit = 0;
    keys_n = 0;
}

void in_frame(void)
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

    left_hit = now_left && !left;
    left_up = !now_left && left;
    right_hit = now_right && !right;
    left = now_left;
    right = now_right;

    icr = CIAA_ICR;
    if (icr & 0x08) {
        nox_u8 byte = CIAA_SDR;
        handshake();
        key_event(byte);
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
    return left_hit;
}

int in_left_release(void)
{
    return left_up;
}

int in_right_press(void)
{
    return right_hit;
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

void in_flush(void)
{
    keys_n = 0;
}
