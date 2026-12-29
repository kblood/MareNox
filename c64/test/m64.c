/* A small C64 for the tests: the 6502 with its cycles, memory with the banks of $01 and an EasyFlash cartridge, the VIC's raster
 * interrupt, text and sprites, the joysticks, a 1351 mouse, the keyboard. No sound, no window, no ROM of anybody's: where the KERNAL lies there is only the
 * way of its interrupt to $0314 and $0318. A library that m64.py calls. It is no measure of everything a VIC does: VICE on the
 * CI has the last word. Taken into account: 63 cycles a line, 40 lost on every eighth line of the text, 2 a sprite. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif

API u8 ram[65536], rom[64 * 16384], colour_ram[1024], vic[64], picture[200 * 320], sid[32];
API u64 cycles;
API u16 late_line, late_dot, late_pc;
API u32 prof[65536], late;            /* late: writes to the VIC's colours or letters while a line is shown (the first 3 letters of it are let off) */
API u8 joystick;                      /* port 2, bits pressed: up 1, down 2, left 4, right 8, fire 16 */
API u8 port1;                         /* the same lines of port 1; a mouse's left button is 16, its right one 1 */
API u8 keys[8];                       /* the keyboard: for each column ($DC00's bits) the rows ($DC01's bits) that are down */
API u8 pot_x, pot_y;                  /* what a mouse in port 1 gives the SID; 255: nothing there */
static u8 cia_a, cia_ddr;             /* $DC00, $DC02 as written */
static u64 pot_since;                 /* when the SID's converters were last joined to another port */
API u32 shown;                        /* pictures */
API u16 pc_, trail[256];               /* trail: the last 256 instructions, the oldest at trail_at */
API u8 trail_at;
static u8 bank, mode, kernal[8192];
static u8 A, X, Y, S, P;
static u16 PC;
static int line, dot, irq_line;
static int stall;
static u8 port;                          /* $DD00: which 16 KB the VIC sees */

/* The cartridge's two flash chips, AM29F040 (512 KB: 8 sectors of 64 KB). Chip 0 answers at $8000 (ROML), chip 1 at $A000 when
 * the cartridge is in 16 KB mode and at $E000 in Ultimax. Chip byte i is bank * 8 KB + the low 13 address bits; rom[] holds the
 * same bytes in 16 KB banks: chip 0 is the lower half of each bank, chip 1 the upper half. Commands as the data sheet has them:
 * AA at 555 and 55 at 2AA, then A0 (program: a bit goes from 1 to 0 only), 80 with AA 555 55 2AA and 30 at a sector or 10 (erase),
 * 90 (ID: 01, A4), F0 (back to reading). Commands look at the low 11 address bits, as the chip does. While a byte is programmed or
 * a sector erased, a read gives DQ7 (the inverted bit 7, or 0 while erasing) and DQ6 toggling. A power cut in the middle of a byte
 * leaves it garbled (old AND (new OR 0x0F)); in the middle of an erase the first half of the sector is erased and the rest is as it
 * was (the sector's bytes are kept until the erase is over). Counted: programs and erases. */
enum { CHIP_BYTES = 1 << 19, SECTOR_BYTES = 1 << 16 };
#define PROG_CYCLES 20u
#define SECTOR_CYCLES 1000000u
static u8 fst[2], fauto[2], fbusy_erase[2], fdata[2], ftoggle[2], fback[SECTOR_BYTES];
static u64 fbusy[2];
static u8 fback_chip;                   /* the chip and sector of the last erase: its bytes before it, in fback */
API u32 prog_ops, erase_ops;
static u32 cut_prog, cut_erase;        /* 0: none; else the power is cut with the n-th op counted from the arming */
static int cut_now;
static int nowrite;                     /* 1: the chips ignore writes (a cartridge that cannot write) */

enum { FC = 1, FZ = 2, FI = 4, FD = 8, FB = 16, FU = 32, FV = 64, FN = 128 };

static void line_shown(void);

static u32 rom_of(int c, u32 i) { return (i >> 13) * 16384 + (i & 8191) + (c ? 8192 : 0); }

static u8 chip_status(int c)
{
    ftoggle[c] ^= 0x40;
    return (u8)((fbusy_erase[c] ? 0 : (~fdata[c] & 0x80)) | ftoggle[c]);
}

/* the cartridge's bytes as the chip gives them: busy, autoselect or the data */
static u8 cart_read(int c, u16 a)
{
    u32 i = (u32)bank << 13 | (a & 0x1FFF);
    if (cycles < fbusy[c]) return chip_status(c);
    if (fauto[c]) return (i & 0x7FF) == 0 ? 0x01 : (i & 0x7FF) == 1 ? 0xA4 : 0x00;
    return rom[rom_of(c, i)];
}

static void sector_erase(int c, u32 chip_i)
{
    u32 s = chip_i >> 16, k, n = SECTOR_BYTES, at = s << 16, cut = 0;
    for (k = 0; k < SECTOR_BYTES; k++) fback[k] = rom[rom_of(c, at + k)];
    fback_chip = (u8)c;
    erase_ops++;
    if (cut_erase && --cut_erase == 0) {
        cut = 1;
        n = SECTOR_BYTES / 2;
        cut_now = 1;
    }
    for (k = 0; k < n; k++) rom[rom_of(c, at + k)] = 0xFF;
    if (cut) for (k = n; k < SECTOR_BYTES; k++) rom[rom_of(c, at + k)] = fback[k];
    fbusy[c] = cycles + SECTOR_CYCLES;
    fbusy_erase[c] = 1;
}

static void chip_write(int c, u32 i, u8 v)
{
    u32 k = i & 0x7FF;
    if (nowrite || cycles < fbusy[c]) return;
    if (v == 0xF0 && fst[c] != 3) {
        fst[c] = 0;
        fauto[c] = 0;
        return;
    }
    switch (fst[c]) {
    case 0:
        if (k == 0x555 && v == 0xAA) fst[c] = 1;
        return;
    case 1:
        fst[c] = (u8)(k == 0x2AA && v == 0x55 ? 2 : 0);
        return;
    case 2:
        fst[c] = 0;
        if (k != 0x555) return;
        if (v == 0xA0) fst[c] = 3;
        else if (v == 0x80) fst[c] = 4;
        else if (v == 0x90) fauto[c] = 1;
        return;
    case 3: {
        u32 at = rom_of(c, i);
        u8 old = rom[at];
        rom[at] = (u8)(old & v);
        prog_ops++;
        fdata[c] = v;
        fbusy[c] = cycles + PROG_CYCLES;
        fbusy_erase[c] = 0;
        fst[c] = 0;
        if (cut_prog && --cut_prog == 0) {
            rom[at] = (u8)(old & (v | 0x0F));
            cut_now = 1;
        }
        return;
    }
    case 4:
        fst[c] = (u8)(k == 0x555 && v == 0xAA ? 5 : 0);
        return;
    case 5:
        fst[c] = (u8)(k == 0x2AA && v == 0x55 ? 6 : 0);
        return;
    case 6:
        fst[c] = 0;
        if (k == 0x555 && v == 0x10) {               /* the whole chip: 8 sectors, all at once */
            u32 s;
            for (s = 0; s < 8; s++) {
                u32 n;
                for (n = 0; n < SECTOR_BYTES; n++) rom[rom_of(c, (s << 16) + n)] = 0xFF;
            }
            erase_ops++;
            fbusy[c] = cycles + 8 * SECTOR_CYCLES;
            fbusy_erase[c] = 1;
        } else if (v == 0x30) {
            sector_erase(c, i);
        }
        return;
    }
}

API void m64_write(u16 a, u8 v);
API u8 m64_read(u16 a);

/* Port A's lines: an input floats high, a joystick pulls down whatever is written there. (A key that joins a pulled row to
 * a column is left out.) */
static u8 cia_pins(void)
{
    return (u8)((cia_a | (u8)~cia_ddr) & (u8)~joystick);
}

static u8 cia_rows(void)
{
    u8 v = (u8)~port1, pins = cia_pins();
    int c;
    for (c = 0; c < 8; c++) {
        if (!(pins >> c & 1)) v &= (u8)~keys[c];
    }
    return v;
}

static void cia_write(u16 a, u8 v)
{
    u8 was = cia_pins() >> 6;
    if (a == 0xDC00) cia_a = v;
    else cia_ddr = v;
    if (cia_pins() >> 6 != was) pot_since = cycles;
}

/* The converters measure in rounds of 512 cycles: a value is good after two rounds at port 1 (bits 7 and 6 of $DC00: 01). */
static u8 pot(u8 v)
{
    return cia_pins() >> 6 == 1 && cycles - pot_since >= 1024 ? v : 0xFF;
}

static u8 io_read(u16 a)
{
    if (a < 0xD400) {
        a &= 63;
        if (a == 0x11) return (u8)((vic[0x11] & 0x7F) | (line > 255 ? 0x80 : 0));
        if (a == 0x12) return (u8)line;
        if (a == 0x19) return (u8)(vic[0x19] | 0x70 | ((vic[0x19] & vic[0x1A] & 15) ? 0x80 : 0));
        return vic[a];
    }
    if (a >= 0xD800 && a < 0xDC00) return (u8)(colour_ram[a & 1023] | 0xF0);
    if (a == 0xD419) return pot(pot_x);
    if (a == 0xD41A) return pot(pot_y);
    if (a == 0xDC00) return cia_pins();
    if (a == 0xDC01) return cia_rows();
    if (a == 0xDD00) return port;
    if (a >= 0xDC00 && a < 0xDE00) return 0;
    return 0xFF;
}

static void io_write(u16 a, u8 v)
{
    if (a < 0xD400) {
        a &= 63;
        if (a == 0x19) {
            vic[0x19] &= (u8)~v;
            return;
        }
        if ((a == 0x18 || (a >= 0x21 && a <= 0x23)) && vic[a] != v && line >= 51 && line < 251 && dot >= 19 && dot < 55 && (vic[0x11] & 16)
            && !(a == 0x23 && line == 211)) {       /* the small map's red on its first line: there is never any */
            late_line = line, late_dot = dot, late_pc = pc_;
            late++;
        }
        vic[a] = v;
        return;
    }
    if (a < 0xD800) sid[a & 31] = v;
    else if (a < 0xDC00) colour_ram[a & 1023] = v & 15;
    else if (a == 0xDC00 || a == 0xDC02) cia_write(a, v);
    else if (a == 0xDD00) port = v;
    else if (a == 0xDE00) bank = v & 63;
    else if (a == 0xDE02) mode = v & 7;
}

/* mode 7: 16 KB at $8000; 4: no cartridge; anything else: as at the start, its upper half at $E000 */
static u8 rd(u16 a)
{
    u8 p = ram[1];
    if (a < 0x8000) return ram[a];
    if (mode != 7 && mode != 4) {
        if (a < 0xA000) return cart_read(0, a);
        if (a >= 0xE000) return cart_read(1, a);
        return a >= 0xD000 && a < 0xE000 ? io_read(a) : 0xFF;
    }
    if (a < 0xA000) return mode == 7 && (p & 3) == 3 ? cart_read(0, a) : ram[a];
    if (a < 0xC000) return mode == 7 && (p & 2) ? cart_read(1, a) : ram[a];
    if (a < 0xD000) return ram[a];
    if (a < 0xE000) return (p & 3) && (p & 4) ? io_read(a) : (p & 3) ? 0 : ram[a];
    return (p & 2) ? kernal[a & 0x1FFF] : ram[a];
}

static void wr(u16 a, u8 v)
{
    if (a >= 0xD000 && a < 0xE000 && ((mode != 7 && mode != 4) || ((ram[1] & 3) && (ram[1] & 4)))) {
        io_write(a, v);
        return;
    }
    /* The chips hear what is written where they are seen. In 16 KB mode the RAM under them is written as well (as on a C64);
     * in Ultimax there is no RAM there. */
    if (mode != 7 && mode != 4) {
        if (a >= 0x8000 && a < 0xA000) { chip_write(0, (u32)bank << 13 | (a & 0x1FFF), v); return; }
        if (a >= 0xE000) { chip_write(1, (u32)bank << 13 | (a & 0x1FFF), v); return; }
    } else if (mode == 7) {
        if (a >= 0x8000 && a < 0xA000 && (ram[1] & 3) == 3) chip_write(0, (u32)bank << 13 | (a & 0x1FFF), v);
        if (a >= 0xA000 && a < 0xC000 && (ram[1] & 2)) chip_write(1, (u32)bank << 13 | (a & 0x1FFF), v);
    }
    ram[a] = v;
}

/* time goes on by n cycles; the VIC does what falls into them */
static int sprites_at, sprites_n;

static void go(int n)
{
    while (n--) {
        cycles++;
        dot++;
        if (dot == 12) {
            if ((vic[0x11] & 16) && line >= 48 && line < 248 && (line & 7) == (vic[0x11] & 7)) stall += 40;
        }
        if (dot == 53) {                 /* the sprites' memory: 0 from cycle 55, 7 until cycle 10 of the next line */
            int s, first = -1, last = 0;
            for (s = 0; s < 8; s++) {
                int y = vic[2 * s + 1], h = (vic[0x17] >> s & 1) ? 42 : 21;
                if ((vic[0x15] >> s & 1) && line >= y && line < y + h) {
                    if (first < 0) first = s;
                    last = s;
                }
            }
            if (first >= 0) sprites_at = 2 * first + 1, sprites_n = 2 * (last - first + 1) + 2;
        }
        if (sprites_n && --sprites_at == 0) {
            stall += sprites_n;
            sprites_n = 0;
        }
        if (dot == 16) line_shown();
        if (dot == 63) {
            dot = 0;
            if (++line == 312) {
                line = 0;
                shown++;
            }
            if (line == (vic[0x12] | (vic[0x11] & 0x80) << 1)) vic[0x19] |= 1;
        }
        if (stall) {
            stall--;
            n++;
        }
    }
}

static void line_shown(void)
{
    int y = line - 51, x, i, s;
    u8 *out;
    u8 text[320];
    const u8 *v = ram + ((~port & 3) << 14);
    const u8 *scr = v + ((vic[0x18] >> 4) << 10);
    int ry = line - 48 - (vic[0x11] & 7), xs = vic[0x16] & 7;
    if (y < 0 || y >= 200) return;
    out = picture + y * 320;
    memset(text, 0, sizeof text);
    if (!(vic[0x11] & 16)) {
        memset(out, vic[0x20] & 15, 320);
        return;
    }
    memset(out, vic[0x21] & 15, 320);
    for (i = 0; i < 40 && ry >= 0 && ry < 200; i++) {
        int at = (ry >> 3) * 40 + i, bitmap = vic[0x11] & 32;
        u8 c = scr[at], k = colour_ram[at] & 15;
        u8 b = bitmap ? v[((vic[0x18] & 8) << 10) + at * 8 + (ry & 7)] : v[(((vic[0x18] >> 1) & 7) << 11) + c * 8 + (ry & 7)];
        for (x = 0; x < 8 && i * 8 + x + xs < 320; x++) {
            u8 o, t;
            if ((vic[0x16] & 16) && (bitmap || (k & 8))) {
                t = (u8)(b >> (6 - (x & 6)) & 3);
                if (bitmap) o = t == 0 ? vic[0x21] : t == 1 ? (u8)(c >> 4) : t == 2 ? c : k;
                else o = t == 0 ? vic[0x21] : t == 1 ? vic[0x22] : t == 2 ? vic[0x23] : (u8)(k & 7);
                text[i * 8 + x + xs] = t > 1;
            } else {
                t = (u8)(b >> (7 - x) & 1);
                o = bitmap ? (t ? (u8)(c >> 4) : c) : t ? k : vic[0x21];
                text[i * 8 + x + xs] = t;
            }
            out[i * 8 + x + xs] = o & 15;
        }
    }
    if (!(vic[0x16] & 8)) {               /* 38 columns */
        memset(out, vic[0x20] & 15, 7);
        memset(out + 311, vic[0x20] & 15, 9);
    }
    for (s = 7; s >= 0; s--) {
        int sx = vic[2 * s] | (vic[0x10] >> s & 1) << 8, sy = line - vic[2 * s + 1] - 1, wide = (vic[0x1D] >> s & 1) ? 2 : 1;
        const u8 *d;
        if (!(vic[0x15] >> s & 1)) continue;
        if (vic[0x17] >> s & 1) sy >>= 1;
        if (sy < 0 || sy > 20) continue;
        d = v + scr[1016 + s] * 64 + sy * 3;
        for (x = 0; x < 24 * wide; x++) {
            int q = x / wide, at = sx - 24 + x, t;
            u8 o;
            if (at < 0 || at >= 320) continue;
            if (vic[0x1C] >> s & 1) {
                t = d[q >> 3] >> (6 - (q & 6)) & 3;
                o = t == 1 ? vic[0x25] : t == 3 ? vic[0x26] : vic[0x27 + s];
            } else {
                t = d[q >> 3] >> (7 - (q & 7)) & 1;
                o = vic[0x27 + s];
            }
            if (t && !((vic[0x1B] >> s & 1) && text[at])) out[at] = o & 15;
        }
    }
}

static void push(u8 v) { ram[0x100 + S--] = v; }
static u8 pull(void) { return ram[0x100 + ++S]; }
static void nz(u8 v) { P = (u8)((P & ~(FN | FZ)) | (v & FN) | (v ? 0 : FZ)); }
static void cmp(u8 r, u8 v) { nz((u8)(r - v)); P = (u8)((P & ~FC) | (r >= v)); }
static void adc(u8 v)
{
    unsigned r = A + v + (P & FC);
    P = (u8)((P & ~(FC | FV)) | (r > 255) | ((~(A ^ v) & (A ^ r) & 0x80) >> 1));
    nz(A = (u8)r);
}

static u16 zero_word(u8 z) { return (u16)(ram[z] | ram[(u8)(z + 1)] << 8); }

static void vector(u16 at, u8 b)
{
    push((u8)(PC >> 8));
    push((u8)PC);
    push((u8)((P & ~FB) | FU | b));
    P |= FI;
    PC = (u16)(rd(at) | rd((u16)(at + 1)) << 8);
}

/* one instruction; its cycles */
static int step(void)
{
    static const u8 T[256] = {
        7,6,0,0,0,3,5,0,3,2,2,0,0,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0, 6,6,0,0,3,3,5,0,4,2,2,0,4,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
        6,6,0,0,0,3,5,0,3,2,2,0,3,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0, 6,6,0,0,0,3,5,0,4,2,2,0,5,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0,
        0,6,0,0,3,3,3,0,2,0,2,0,4,4,4,0, 2,6,0,0,4,4,4,0,2,5,2,0,0,5,0,0, 2,6,2,0,3,3,3,0,2,2,2,0,4,4,4,0, 2,5,0,0,4,4,4,0,2,4,2,0,4,4,4,0,
        2,6,0,0,3,3,5,0,2,2,2,0,4,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0, 2,6,0,0,3,3,5,0,2,2,2,0,4,4,6,0, 2,5,0,0,0,4,6,0,2,4,0,0,0,4,7,0};
    u8 op = rd(PC++), v, cc = op & 3, m = (op >> 2) & 7, o = op >> 5;
    int t = T[op];
    u16 a = 0, b;
    if (!t) return -1;
#define W(x) (u16)(rd(x) | rd((u16)((x) + 1)) << 8)
#define OVER(r) (b = a, a = (u16)(a + (r)), (b ^ a) & 0xFF00 ? 1 : 0)
    switch (op) {
    case 0x00: PC++; vector(0xFFFE, FB); return t;
    case 0x20: a = W(PC); PC++; push((u8)(PC >> 8)); push((u8)PC); PC = a; return t;
    case 0x40: P = pull(); PC = pull(); PC |= (u16)(pull() << 8); return t;
    case 0x60: PC = pull(); PC |= (u16)(pull() << 8); PC++; return t;
    case 0x4C: PC = W(PC); return t;
    case 0x6C: a = W(PC); PC = (u16)(rd(a) | rd((u16)((a & 0xFF00) | (u8)(a + 1))) << 8); return t;
    case 0x08: push(P | FB | FU); return t;
    case 0x28: P = pull(); return t;
    case 0x48: push(A); return t;
    case 0x68: nz(A = pull()); return t;
    case 0x18: P &= (u8)~FC; return t;
    case 0x38: P |= FC; return t;
    case 0x58: P &= (u8)~FI; return t;
    case 0x78: P |= FI; return t;
    case 0xB8: P &= (u8)~FV; return t;
    case 0xD8: P &= (u8)~FD; return t;
    case 0xF8: P |= FD; return t;
    case 0x88: nz(--Y); return t;
    case 0xC8: nz(++Y); return t;
    case 0xCA: nz(--X); return t;
    case 0xE8: nz(++X); return t;
    case 0x8A: nz(A = X); return t;
    case 0x98: nz(A = Y); return t;
    case 0xAA: nz(X = A); return t;
    case 0xA8: nz(Y = A); return t;
    case 0xBA: nz(X = S); return t;
    case 0x9A: S = X; return t;
    case 0xEA: return t;
    }
    if ((op & 0x1F) == 0x10) {
        static const u8 F[4] = {FN, FV, FC, FZ};
        int d = (signed char)rd(PC++);
        if (((P & F[op >> 6]) != 0) == ((op >> 5) & 1)) {
            a = PC;
            t += 1 + OVER(d);
            PC = a;
        }
        return t;
    }
    /* where */
    if (cc == 1) {
        switch (m) {
        case 0: a = zero_word((u8)(rd(PC++) + X)); break;
        case 1: a = rd(PC++); break;
        case 2: a = PC++; break;
        case 3: a = W(PC); PC += 2; break;
        case 4: a = zero_word((u8)(rd(PC++))); t += OVER(Y) && o != 4; break;
        case 5: a = (u8)(rd(PC++) + X); break;
        case 6: a = W(PC); PC += 2; t += OVER(Y) && o != 4; break;
        case 7: a = W(PC); PC += 2; t += OVER(X) && o != 4; break;
        }
        if (o == 4) {
            wr(a, A);
            return t;
        }
        v = rd(a);
        switch (o) {
        case 0: nz(A |= v); break;
        case 1: nz(A &= v); break;
        case 2: nz(A ^= v); break;
        case 3: adc(v); break;
        case 5: nz(A = v); break;
        case 6: cmp(A, v); break;
        case 7: adc((u8)~v); break;
        }
        return t;
    }
    if (m == 2 && cc == 2) {               /* on A */
        v = A;
    } else {
        switch (m) {
        case 0: a = PC++; break;
        case 1: a = rd(PC++); break;
        case 3: a = W(PC); PC += 2; break;
        case 5: a = (u8)(rd(PC++) + (cc == 2 && (o == 4 || o == 5) ? Y : X)); break;
        case 7: a = W(PC); PC += 2; if (cc == 2 && o == 5) t += OVER(Y); else { int k = OVER(X); if (cc == 0) t += k; } break;
        default: return -1;
        }
        if (o == 4) {
            wr(a, cc == 2 ? X : Y);
            return t;
        }
        v = rd(a);
    }
    if (cc == 2) {
        u8 c = P & FC, n = 0;
        switch (o) {
        case 0: P = (u8)((P & ~FC) | v >> 7); n = (u8)(v << 1); break;
        case 1: P = (u8)((P & ~FC) | v >> 7); n = (u8)(v << 1 | c); break;
        case 2: P = (u8)((P & ~FC) | (v & 1)); n = v >> 1; break;
        case 3: P = (u8)((P & ~FC) | (v & 1)); n = (u8)(v >> 1 | c << 7); break;
        case 5: nz(X = v); return t;
        case 6: n = (u8)(v - 1); break;
        case 7: n = (u8)(v + 1); break;
        }
        nz(n);
        if (m == 2) A = n; else wr(a, n);
        return t;
    }
    switch (o) {
    case 1: P = (u8)((P & ~(FN | FV | FZ)) | (v & 0xC0) | (v & A ? 0 : FZ)); break;
    case 5: nz(Y = v); break;
    case 6: cmp(Y, v); break;
    case 7: cmp(X, v); break;
    }
    return t;
}

API void m64_reset(const u8 *cart)
{
    static const u8 IRQ[] = {0x48, 0x8A, 0x48, 0x98, 0x48, 0xBA, 0xBD, 0x04, 0x01, 0x29, 0x10, 0xF0, 3, 0x6C, 0x16, 0x03, 0x6C, 0x14, 0x03};
    static const u8 NMI[] = {0x78, 0x6C, 0x18, 0x03};
    unsigned i;
    for (i = 0; i < 65536; i++) ram[i] = (u8)(i >> 6 & 1 ? 0xFF : 0);   /* as memory looks when the power comes */
    memcpy(rom, cart, sizeof rom);
    memset(vic, 0, sizeof vic);
    memset(prof, 0, sizeof prof);
    memcpy(kernal + 0x1F48, IRQ, sizeof IRQ);
    memcpy(kernal + 0x1E43, NMI, sizeof NMI);
    kernal[0x1FFA] = 0x43; kernal[0x1FFB] = 0xFE;
    kernal[0x1FFE] = 0x48; kernal[0x1FFF] = 0xFF;
    ram[0] = 0x2F;
    ram[1] = 0x37;
    bank = mode = 0;
    port = 3;
    cycles = shown = late = 0;
    memset(fst, 0, sizeof fst);
    memset(fauto, 0, sizeof fauto);
    memset(fbusy_erase, 0, sizeof fbusy_erase);
    memset(fbusy, 0, sizeof fbusy);
    prog_ops = erase_ops = 0;
    cut_prog = cut_erase = 0;
    cut_now = 0;
    nowrite = 0;
    line = dot = stall = 0;
    joystick = port1 = cia_a = cia_ddr = 0;
    memset(keys, 0, sizeof keys);
    pot_x = pot_y = 0xFF;
    pot_since = 0;
    S = 0xFF;
    P = FI | FU;
    PC = (u16)(rd(0xFFFC) | rd(0xFFFD) << 8);
}

/* the reset line: memory stays */
API void m64_restart(void)
{
    ram[0] = 0x2F;
    ram[1] = 0x37;
    bank = mode = 0;
    vic[0x1A] = 0;
    S = 0xFF;
    P = FI | FU;
    PC = (u16)(rd(0xFFFC) | rd(0xFFFD) << 8);
}

/* runs for n cycles; 0, or 1 when it met what is no instruction (pc_ says where), or 2 when it reached address stop */
API int m64_run(u32 n, int stop)
{
    u64 end = cycles + n;
    while (cycles < end) {
        u16 at = PC;
        u64 before = cycles;
        int t;
        if (stop >= 0 && PC == stop) {
            pc_ = PC;
            return 2;
        }
        if ((vic[0x19] & vic[0x1A] & 1) && !(P & FI)) {
            vector(0xFFFE, 0);
            go(7);
            continue;
        }
        trail[trail_at++] = at;
        t = step();
        if (t < 0) {
            pc_ = at;
            return 1;
        }
        go(t);
        prof[at] += (u32)(cycles - before);
        if (cut_now) {
            cut_now = 0;
            pc_ = PC;
            return 3;
        }
    }
    pc_ = PC;
    return 0;
}

/* For the flash tests: the bus from outside (as the CPU sees it), time without the CPU, a power cut as the n-th op from now on
 * (kind 0: program, 1: sector erase), and the counts. A power cut stops m64_run with 3; the chips keep what they had. */
API void m64_write(u16 a, u8 v)
{
    wr(a, v);
}

API u8 m64_read(u16 a)
{
    return rd(a);
}

API void m64_wait(u32 n)
{
    cycles += n;
}

/* For the flash tests: an interrupt of the NMI kind now (the vector is read as the CPU reads it: from the cartridge in Ultimax) */
API void m64_nmi(void)
{
    vector(0xFFFA, 0);
}

API void m64_nowrite(int on)
{
    nowrite = on;
}

API void m64_cut(int kind, u32 n)
{
    if (kind == 0) cut_prog = n;
    else cut_erase = n;
}

