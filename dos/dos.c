/* The platform of pc/pc.h for DOS on a 486: VGA mode 13h, the palette by the DAC ports, the mouse by int 33h,
 * the keyboard by its own interrupt, the clock from the timer at 200 Hz, a Sound Blaster 8 bit by DMA auto-init.
 *
 * Open Watcom v2, flat 32-bit code under DOS/32A. DOS/32A does not page: a linear address is a physical one,
 * so VGA memory is 0xA0000 and the DMA buffer is found by its address. The interrupt code touches only static
 * data and the program's own state, and it touches that only while the main program is stopped by cli, or at
 * plat_sound(0): nothing here needs locking by DPMI.
 *
 * Options (see docs/DOS.md):
 *   -mute              no sound card is used
 *   -script FILE       pc/head.c's script: pictures from video memory to files, a fake clock of 20 ms a picture,
 *                      no timer, keyboard or mouse interrupts; the same pictures as head.c, dot for dot
 *   -bench N           N pictures as fast as the program makes them (no wait for the retrace), then the time */
#include <ctype.h>
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../pc/pc.h"

#define PIT_DIV 5966                      /* 1 193 182 / 5966 = 200 interrupts a second */
#define TIMER_MS 5                        /* the clock counts 5 ms an interrupt */
#define CHAIN_EVERY 11                    /* 200 / 11 = 18.2 a second: the BIOS clock goes on as before */
#define SB_BLK 512                        /* a block is one interrupt of the card; the DMA buffer holds two */
#define SB_RATE 11025
#define SCRIPT_MS 20                      /* the fake clock of -script, as pc/head.c */
#define WAIT_MAX 2000000L                 /* polls of the retrace before we give up on a bad card */

typedef void (__interrupt *ISR)(void);

static u8 pal[768];                       /* as set by plat_palette: the PNG pictures carry it */
static u8 *vga;                           /* 0xA0000 */
static char exe_dir[200];
static int inited, script_on, bench_on, mute_on, mouse_ok, timer_on, key_on, sb_on;
static int danish_keys;                   /* -dk: the keys of a Danish keyboard (the speed keys differ in place) */
static FILE *script;
static unsigned long bench_left, bench_frames, bench_t0, bench_t1;
static volatile unsigned long ms_now;     /* the timer's clock: real */
static volatile unsigned long fake_ms;    /* -script: 20 a picture */
static ISR old_timer, old_key, old_sb;
static int chain_n;
static u8 key_of[128];                    /* scan code (set 1) -> K_* or a capital letter or a digit */
static u8 isr_hit[16];
static volatile int isr_n;                /* keys pressed since the last picture: written by the keyboard interrupt */
static int pause_, after, let_key;        /* the script's state */

/* Sound Blaster: the card's DMA buffer is sb_area; sb_buf is the part of it that lies in one 64 KB page */
static u8 sb_area[4 * SB_BLK];
static u8 *sb_buf;
static int sb_port, sb_irq, sb_dma_ch, sb_vec, sb_major, sb_minor, sb_next;
static unsigned sb_rate;
static volatile int sb_paused;            /* 1: silence, and snd_mix is not called (plat_sound(0)) */
static volatile unsigned long sb_blocks;
static int sb_vec_set;
static int saved_m1, saved_m2;

/* ---- the scan codes of the keys the game uses; letters by their place on the keyboard (US and Danish agree).
   The speed keys are the only keys that differ: on a US keyboard the main minus is at 0x0C and the main equals at
   0x0D; on a Danish one the '+' key is at 0x0C, the acute accent is at 0x0D and the '-' key is at 0x35. The program
   reads scan codes, not characters, so the layout is chosen with -dk. ---- */
static void keys_table(int danish)
{
    static const char row1[] = "QWERTYUIOP";
    static const char row2[] = "ASDFGHJKL";
    static const char row3[] = "ZXCVBNM";
    int i;
    memset(key_of, 0, sizeof key_of);
    key_of[0x01] = K_ESC;
    for (i = 0; i < 9; i++) key_of[0x02 + i] = (u8)('1' + i);
    key_of[0x0B] = '0';
    /* the war speed (hand.c): '+' and '=' speed up, '-' slows down; the keypad's minus and plus as well */
    if (danish) {
        key_of[0x0C] = '+';
        key_of[0x35] = '-';
    } else {
        key_of[0x0C] = '-';
        key_of[0x0D] = '=';
    }
    key_of[0x4A] = '-';
    key_of[0x4E] = '=';
    key_of[0x0F] = K_TAB;
    key_of[0x1C] = K_ENTER;
    key_of[0x1D] = K_CTRL;
    key_of[0x2A] = K_SHIFT;
    key_of[0x36] = K_SHIFT;
    key_of[0x39] = K_SPACE;
    key_of[0x48] = K_UP;
    key_of[0x4B] = K_LEFT;
    key_of[0x4D] = K_RIGHT;
    key_of[0x50] = K_DOWN;
    key_of[0x49] = K_PGUP;                  /* Page Up, Page Down (the extended keys, as the arrows) */
    key_of[0x51] = K_PGDN;
    for (i = 0; row1[i]; i++) key_of[0x10 + i] = (u8)row1[i];
    for (i = 0; row2[i]; i++) key_of[0x1E + i] = (u8)row2[i];
    for (i = 0; row3[i]; i++) key_of[0x2C + i] = (u8)row3[i];
}

/* ---- interrupts: short, they only read the port and count ---- */
static void __interrupt timer_isr(void)
{
    ms_now += TIMER_MS;
    if (++chain_n >= CHAIN_EVERY) {
        chain_n = 0;
        _chain_intr(old_timer);           /* the BIOS handler sends the end of interrupt itself */
    } else {
        outp(0x20, 0x20);
    }
}

static void __interrupt key_isr(void)
{
    unsigned sc, b;
    u8 k;
    sc = (unsigned)inp(0x60);
    b = (unsigned)inp(0x61);
    outp(0x61, b | 0x80);
    outp(0x61, b);                        /* the keyboard is told it was read */
    outp(0x20, 0x20);
    if (sc & 0x80) {                      /* a key let go; E0 and E1 prefixes give 0 here and are ignored */
        k = key_of[sc & 0x7F];
        if (k) in.held[k & 127] = 0;
    } else {
        k = key_of[sc];
        if (k) {
            in.held[k & 127] = 1;
            if (isr_n < 16) isr_hit[isr_n++] = k;
        }
    }
}

static void sb_fill(int half);

static void __interrupt sb_isr(void)
{
    (void)inp(sb_port + 0xE);             /* the card's interrupt is acknowledged */
    sb_blocks++;
    sb_fill(sb_next);                     /* the half that has just been played */
    sb_next ^= 1;
    if (sb_irq >= 8) outp(0xA0, 0x20);
    outp(0x20, 0x20);
}

/* ---- the sound: one block of snd_mix, 8 bit unsigned ---- */
static void sb_fill(int half)
{
    static i16 mix[SB_BLK];
    u8 *p = sb_buf + half * SB_BLK;
    int i;
    if (sb_paused) {
        memset(p, 128, SB_BLK);
        return;
    }
    snd_mix(mix, SB_BLK);
    for (i = 0; i < SB_BLK; i++) p[i] = (u8)((mix[i] >> 8) + 128);
}

static int dsp_reset(int base)
{
    long i;
    int k;
    outp(base + 6, 1);
    for (k = 0; k < 100; k++) (void)inp(base + 6);      /* about 3 microseconds */
    outp(base + 6, 0);
    for (i = 0; i < WAIT_MAX; i++)
        if ((inp(base + 0xE) & 0x80) && inp(base + 0xA) == 0xAA) return 1;
    return 0;
}

static int dsp_write(int base, int v)
{
    long i;
    for (i = 0; i < WAIT_MAX; i++)
        if (!(inp(base + 0xC) & 0x80)) {
            outp(base + 0xC, v);
            return 1;
        }
    return 0;
}

static int dsp_read(int base)
{
    long i;
    for (i = 0; i < WAIT_MAX; i++)
        if (inp(base + 0xE) & 0x80) return inp(base + 0xA);
    return -1;
}

/* BLASTER=A220 I7 D1 H5 T6: the port (hex), the IRQ and the 8 bit DMA channel (0..3) */
static int sb_find(void)
{
    const char *s = getenv("BLASTER");
    char *e;
    int c;
    long v;
    if (!s) return 0;
    sb_port = sb_irq = sb_dma_ch = -1;
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        c = toupper((unsigned char)*s++);
        v = strtol(s, &e, c == 'A' ? 16 : 10);
        if (e == s) continue;
        s = e;
        if (c == 'A') sb_port = (int)v;
        if (c == 'I') sb_irq = (int)v;
        if (c == 'D') sb_dma_ch = (int)v;
    }
    return sb_port > 0 && sb_irq >= 2 && sb_irq <= 15 && sb_dma_ch >= 0 && sb_dma_ch <= 3;
}

/* the 8 bit DMA channel in auto-init, reading memory: a single mode */
static void dma_start(int ch, unsigned long a, unsigned long n)
{
    static const u8 page[4] = {0x87, 0x83, 0x81, 0x82};
    outp(0x0A, 4 | ch);                   /* mask the channel */
    outp(0x0C, 0);                        /* clear the flip-flop */
    outp(0x0B, 0x58 | ch);                /* single, auto-init, memory to the card */
    outp(0x00 + 2 * ch, (int)(a & 255));
    outp(0x00 + 2 * ch, (int)((a >> 8) & 255));
    outp(page[ch], (int)((a >> 16) & 255));
    outp(0x01 + 2 * ch, (int)((n - 1) & 255));
    outp(0x01 + 2 * ch, (int)(((n - 1) >> 8) & 255));
    outp(0x0A, ch);                       /* unmask it */
}

static int sb_start(void)
{
    unsigned long lin;
    int tc = 0;
    if (!sb_find() || !dsp_reset(sb_port)) return 0;
    if (!dsp_write(sb_port, 0xE1)) return 0;
    sb_major = dsp_read(sb_port);
    sb_minor = dsp_read(sb_port);
    if (sb_major < 2) return 0;           /* 1.x has no auto-init */
    /* the buffer: two blocks inside one 64 KB page, the card's DMA cannot cross one */
    sb_buf = sb_area;
    lin = (unsigned long)(size_t)sb_buf;
    if ((lin & 0xFFFFUL) + 2UL * SB_BLK > 0x10000UL) sb_buf += 0x10000UL - (lin & 0xFFFFUL);
    lin = (unsigned long)(size_t)sb_buf;
    if (lin + 2UL * SB_BLK > 0xFFFFFFUL) return 0;     /* the DMA reaches 16 MB only */
    if (sb_major >= 4) {
        sb_rate = SB_RATE;                /* 0x41 sets the rate exactly */
    } else {
        tc = 256 - (int)((1000000L + SB_RATE / 2) / SB_RATE);
        sb_rate = (unsigned)(1000000L / (256 - tc));   /* the nearest the time constant gives */
    }
    snd_start((int)sb_rate);
    sb_fill(0);
    sb_fill(1);
    sb_next = 0;
    dma_start(sb_dma_ch, lin, 2UL * SB_BLK);
    sb_vec = sb_irq < 8 ? 8 + sb_irq : 0x70 + sb_irq - 8;
    old_sb = _dos_getvect(sb_vec);
    _dos_setvect(sb_vec, sb_isr);
    saved_m1 = inp(0x21);
    saved_m2 = inp(0xA1);
    if (sb_irq < 8) {
        outp(0x21, saved_m1 & ~(1 << sb_irq));
    } else {
        outp(0xA1, saved_m2 & ~(1 << (sb_irq - 8)));
        outp(0x21, saved_m1 & ~0x04);      /* the cascade */
    }
    sb_vec_set = 1;
    (void)dsp_write(sb_port, 0xD1);       /* speaker on */
    if (sb_major >= 4) {
        (void)dsp_write(sb_port, 0x41);
        (void)dsp_write(sb_port, SB_RATE >> 8);
        (void)dsp_write(sb_port, SB_RATE & 255);
    } else {
        (void)dsp_write(sb_port, 0x40);
        (void)dsp_write(sb_port, tc & 255);
    }
    (void)dsp_write(sb_port, 0x48);       /* the block size: an interrupt each block */
    (void)dsp_write(sb_port, (SB_BLK - 1) & 255);
    (void)dsp_write(sb_port, (SB_BLK - 1) >> 8);
    (void)dsp_write(sb_port, 0x1C);       /* 8 bit auto-init output: runs until reset */
    return 1;
}

static void sb_stop(void)
{
    if (sb_vec_set) {
        if (sb_irq < 8) {
            outp(0x21, saved_m1);
        } else {
            outp(0xA1, saved_m2);
            outp(0x21, saved_m1);
        }
        sb_vec_set = 0;
    }
    outp(0x0A, 4 | sb_dma_ch);
    (void)dsp_write(sb_port, 0xD3);       /* speaker off */
    (void)dsp_reset(sb_port);             /* stops the auto-init */
    _dos_setvect(sb_vec, old_sb);
}

/* ---- the clock, the keyboard ---- */
static void timer_start(void)
{
    old_timer = _dos_getvect(8);
    _dos_setvect(8, timer_isr);
    outp(0x43, 0x36);
    outp(0x40, PIT_DIV & 255);
    outp(0x40, PIT_DIV >> 8);
    timer_on = 1;
}

static void timer_stop(void)
{
    outp(0x43, 0x36);
    outp(0x40, 0);                        /* 65536: the BIOS rate of 18.2 a second */
    outp(0x40, 0);
    _dos_setvect(8, old_timer);
}

static void key_start(void)
{
    keys_table(danish_keys);
    old_key = _dos_getvect(9);
    _dos_setvect(9, key_isr);
    key_on = 1;
}

static void key_stop(void)
{
    _dos_setvect(9, old_key);
}

/* ---- the mouse: int 33h, the driver's range set to the 320 x 200 picture ---- */
static int mouse_start(void)
{
    union REGS r;
    r.x.eax = 0;
    int386(0x33, &r, &r);
    if (r.x.eax == 0) return 0;            /* no driver */
    r.x.eax = 7;
    r.x.ecx = 0;
    r.x.edx = SCR_W - 1;
    int386(0x33, &r, &r);
    r.x.eax = 8;
    r.x.ecx = 0;
    r.x.edx = SCR_H - 1;
    int386(0x33, &r, &r);
    r.x.eax = 2;                           /* hide the driver's pointer: hand.c draws its own */
    int386(0x33, &r, &r);
    return 1;
}

static void read_input(void)
{
    union REGS r;
    unsigned b = 0, n, i;
    u8 l, rt;
    in.left_hit = in.right_hit = in.left_up = 0;
    in.wheel = 0;
    if (mouse_ok) {
        r.x.eax = 3;
        int386(0x33, &r, &r);
        b = (unsigned)r.x.ebx;
        in.x = (int)r.x.ecx;
        in.y = (int)r.x.edx;
    }
    l = (u8)(b & 1), rt = (u8)(b >> 1 & 1);
    if (l && !in.left) in.left_hit = 1;
    if (!l && in.left) in.left_up = 1;
    if (rt && !in.right) in.right_hit = 1;
    in.left = l, in.right = rt;
    _disable();                           /* the keys the interrupt took since the last picture */
    n = (unsigned)isr_n;
    for (i = 0; i < n; i++) in.hit[i] = isr_hit[i];
    isr_n = 0;
    _enable();
    in.n_hit = (u8)n;
}

/* ---- the picture: video memory after the vertical retrace ---- */
static void wait_retrace(void)
{
    long n = 0;
    while ((inp(0x3DA) & 8) && n++ < WAIT_MAX) { }
    n = 0;
    while (!(inp(0x3DA) & 8) && n++ < WAIT_MAX) { }
}

static void be(u8 *p, u32 v) { p[0] = (u8)(v >> 24), p[1] = (u8)(v >> 16), p[2] = (u8)(v >> 8), p[3] = (u8)v; }

static u32 crc_of(const u8 *p, u32 n, u32 c)
{
    int k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c;
}

static void chunk(FILE *f, const char *name, const u8 *p, u32 n)
{
    u8 b[4];
    u32 c;
    be(b, n), fwrite(b, 1, 4, f), fwrite(name, 1, 4, f);
    if (n) fwrite(p, 1, n, f);
    c = crc_of(p, n, crc_of((const u8 *)name, 4, 0xFFFFFFFFu)) ^ 0xFFFFFFFFu;
    be(b, c), fwrite(b, 1, 4, f);
}

/* the same PNG as pc/head.c writes: stored blocks, one row a block, filter 0; the picture is read from video memory */
static void shot(const char *name)
{
    static u8 z[2 + SCR_H * (5 + SCR_W + 1) + 4];
    u8 h[13], *p = z;
    u32 a = 1, b = 0;
    int x, y, n = SCR_W + 1;
    FILE *f = fopen(name, "wb");
    if (!f) {
        printf("cannot write %s\n", name);
        exit(1);
    }
    *p++ = 0x78, *p++ = 1;
    for (y = 0; y < SCR_H; y++) {
        *p++ = (u8)(y == SCR_H - 1), *p++ = (u8)n, *p++ = (u8)(n >> 8), *p++ = (u8)~n, *p++ = (u8)(~n >> 8);
        *p++ = 0;
        b = (b + a) % 65521;
        for (x = 0; x < SCR_W; x++) {
            *p++ = vga[y * SCR_W + x];
            a = (a + vga[y * SCR_W + x]) % 65521;
            b = (b + a) % 65521;
        }
    }
    be(p, b << 16 | a), p += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be(h, SCR_W), be(h + 4, SCR_H), h[8] = 8, h[9] = 3, h[10] = h[11] = h[12] = 0;
    chunk(f, "IHDR", h, 13), chunk(f, "PLTE", pal, 768), chunk(f, "IDAT", z, (u32)(p - z)), chunk(f, "IEND", z, 0);
    fclose(f);
}

static void press(int k)
{
    in.held[k & 127] = 1;
    if (in.n_hit < 16) in.hit[in.n_hit++] = (u8)k;
}

static int key_of_name(const char *s)
{
    static const struct { const char *name; int k; } NAMES[] = {{"ESC", K_ESC}, {"ENTER", K_ENTER}, {"SPACE", K_SPACE}, {"LEFT", K_LEFT},
        {"RIGHT", K_RIGHT}, {"UP", K_UP}, {"DOWN", K_DOWN}, {"CTRL", K_CTRL}, {"SHIFT", K_SHIFT}, {"TAB", K_TAB}};
    unsigned i;
    for (i = 0; i < sizeof NAMES / sizeof *NAMES; i++) if (!strcmp(NAMES[i].name, s)) return NAMES[i].k;
    if (s[0] && !s[1]) return s[0];
    printf("no key %s\n", s);
    exit(1);
    return 0;
}

/* pc/head.c's script, line for line: the same words, the same pictures */
static void script_frame(void)
{
    char line[200], w[4][64];
    int n;
    in.left_hit = in.right_hit = in.left_up = 0, in.n_hit = 0, in.wheel = 0;
    if (let_key) in.held[let_key] = 0, let_key = 0;
    if (pause_ > 0) {
        pause_--;
        return;
    }
    if (after) {
        if (in.left) in.left = 0, in.left_up = 1;
        in.right = 0, after = 0, pause_ = 1;
        return;
    }
    while (fgets(line, sizeof line, script)) {
        n = sscanf(line, "%63s %63s %63s %63s", w[0], w[1], w[2], w[3]);
        if (n < 1 || w[0][0] == '#') continue;
        if (!strcmp(w[0], "wait") && n > 1) { pause_ = atoi(w[1]) - 1; return; }
        if (!strcmp(w[0], "move") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]); return; }
        if (!strcmp(w[0], "down")) { in.left = in.left_hit = 1; return; }
        if (!strcmp(w[0], "up")) { in.left = 0, in.left_up = 1; return; }
        if (!strcmp(w[0], "rdown")) { in.right = in.right_hit = 1; return; }
        if (!strcmp(w[0], "rup")) { in.right = 0; return; }
        if (!strcmp(w[0], "click") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]), in.left = in.left_hit = 1, after = 1, pause_ = 1; return; }
        if (!strcmp(w[0], "rclick") && n > 2) { in.x = atoi(w[1]), in.y = atoi(w[2]), in.right = in.right_hit = 1, after = 1, pause_ = 1; return; }
        if (!strcmp(w[0], "key") && n > 1) { press(let_key = key_of_name(w[1])); return; }
        if (!strcmp(w[0], "hold") && n > 1) { press(key_of_name(w[1])); return; }
        if (!strcmp(w[0], "free") && n > 1) { in.held[key_of_name(w[1]) & 127] = 0; return; }
        if (!strcmp(w[0], "shot") && n > 1) { shot(w[1]); continue; }
        if (!strcmp(w[0], "sound") && n > 2) { printf("sound files are not made under DOS: %s", line); continue; }
        if (!strcmp(w[0], "quit")) break;
        printf("the script says: %s", line);
        exit(1);
    }
    in.quit = 1;
}

/* ---- the platform of pc/pc.h ---- */
static void set_exe_dir(const char *arg0)
{
    const char *p, *last = 0;
    size_t n;
    exe_dir[0] = 0;
    if (!arg0) return;
    for (p = arg0; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') last = p + 1;
    if (last) {
        n = (size_t)(last - arg0);
        if (n >= sizeof exe_dir) n = sizeof exe_dir - 1;
        memcpy(exe_dir, arg0, n);
        exe_dir[n] = 0;
    }
}

int plat_start(int argc, char **argv)
{
    union REGS r;
    int i;
    set_exe_dir(argc > 0 ? argv[0] : 0);
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-mute")) {
            mute_on = 1;
        } else if (!strcmp(argv[i], "-dk")) {
            danish_keys = 1;
        } else if (!strcmp(argv[i], "-script") && i + 1 < argc) {
            script = fopen(argv[++i], "r");
            if (!script) {
                printf("cannot read %s\n", argv[i]);
                return 1;
            }
            script_on = 1;
        } else if (!strcmp(argv[i], "-bench") && i + 1 < argc) {
            bench_left = (unsigned long)atol(argv[++i]);
            bench_on = 1;
        } else {
            printf("usage: MARENOX [-mute] [-dk] [-script FILE] [-bench N]\n");
            return 1;
        }
    }
    if (script_on) bench_on = 0;
    if (bench_on && bench_left == 0) bench_left = 1;
    in.x = 160, in.y = 100;
    atexit(plat_end);
    r.x.eax = 0x13;                        /* mode 13h: 320 x 200, 256 colours */
    int386(0x10, &r, &r);
    vga = (u8 *)(size_t)0xA0000UL;
    inited = 1;
    if (!script_on) {
        timer_start();
        key_start();
        mouse_ok = mouse_start();
    }
    if (!mute_on) sb_on = sb_start();
    if (!sb_on) snd_start(SB_RATE);
    printf("This product uses DOS/32 Advanced DOS Extender technology.\n");
    printf("marenox dos: mode 13h, clock %s, mouse %s, sound %s\n",
           script_on ? "fake, 20 ms a picture" : "timer 200 Hz", mouse_ok ? "yes" : "none",
           sb_on ? "Sound Blaster" : "none");
    if (sb_on) printf("sound: sb at %x irq %d dma %d, dsp %d.%d, rate %u\n", sb_port, sb_irq, sb_dma_ch, sb_major, sb_minor, sb_rate);
    if (bench_on) bench_t0 = (unsigned long)ms_now;
    return 0;
}

void plat_alert(const char *text)     /* a message at the start: text mode, the message, and a key to go on */
{
    union REGS r;
    if (inited) plat_end();           /* graphics mode and the handlers go first, so the message is not wiped */
    printf("%s\n", text);
    r.x.eax = 0;                       /* the BIOS keyboard: wait for a key (the handler is back by now) */
    int386(0x16, &r, &r);
}

void plat_end(void)
{
    union REGS r;
    unsigned long ms;
    if (!inited) return;
    inited = 0;
    if (sb_on) sb_stop(), sb_on = 0;
    if (key_on) key_stop(), key_on = 0;
    if (timer_on) timer_stop(), timer_on = 0;
    r.x.eax = 3;                           /* text mode again */
    int386(0x10, &r, &r);
    if (mouse_ok) {                        /* mouse_start hid the pointer and set the 320 x 200 ranges: undo both */
        r.x.eax = 1;                       /* show (one hide, one show) */
        int386(0x33, &r, &r);
        r.x.eax = 7;                       /* the text mode's range, as the driver has it at start-up */
        r.x.ecx = 0;
        r.x.edx = 639;
        int386(0x33, &r, &r);
        r.x.eax = 8;
        r.x.ecx = 0;
        r.x.edx = 199;
        int386(0x33, &r, &r);
        mouse_ok = 0;
    }
    if (bench_on) {
        ms = bench_t1 - bench_t0;
        printf("dos bench pictures %lu ms %lu a picture %lu.%lu ms\n", bench_frames, ms,
               bench_frames ? ms * 10UL / bench_frames / 10UL : 0UL, bench_frames ? ms * 10UL / bench_frames % 10UL : 0UL);
    }
    if (sb_blocks) printf("sound blocks %lu\n", (unsigned long)sb_blocks);
    if (script) fclose(script), script = 0;
    fflush(stdout);
}

void plat_palette(const u8 *rgb, int first, int n)
{
    int i;
    memcpy(pal + 3 * first, rgb, (size_t)(3 * n));
    outp(0x3C8, first);
    for (i = 0; i < 3 * n; i++) outp(0x3C9, pal[3 * first + i] >> 2);     /* the DAC takes 6 bits */
}

void plat_frame(void)
{
    if (script_on) fake_ms += SCRIPT_MS;
    else if (!bench_on) wait_retrace();
    memcpy(vga, scr, SCR_W * SCR_H);      /* the picture, after the vertical retrace */
    if (script_on) {
        script_frame();
        return;
    }
    if (bench_on) {
        bench_frames++;
        if (bench_left && !--bench_left) {
            bench_t1 = (unsigned long)ms_now;
            in.quit = 1;
        }
    }
    read_input();
}

u32 plat_ms(void)
{
    return script_on ? (u32)fake_ms : (u32)ms_now;
}

void plat_sound(int on)
{
    /* the interrupt is not in the middle of snd_mix when this runs: it cannot be, on one processor, and
     * it does not mix while sb_paused is set, so snd.c may change its state between the two calls */
    sb_paused = !on;
}

const char *plat_file(const char *name)
{
    static char path[260];
    sprintf(path, "%s%.40s", exe_dir, name);
    return path;
}

/* saves and settings: beside the program, with 8.3 names (save.c) */
const char *plat_save_file(const char *name) { return plat_file(name); }
void plat_full(int on) { (void)on; }      /* DOS has no window */
int plat_is_full(void) { return 0; }
