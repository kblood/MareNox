/* The film player: the story between the wars, from the scenes' commands (pack.py), 50 pictures a second. A program of its own:
 * the cartridge starts it or the game by what lies at $0334 (film.h, ../game/boot.s).
 *
 * A short press shows the rest of a text or goes on from a pause; held half a second it ends the scene.
 *
 * Memory: $4400 the screen, $4800 32 sprites, $5000 the letters, $5400 and $5800 the picture's own colours (what is shown went
 * through one of two tables at $5C00: fades, tints, the shadow), $6000 the dots. */
#include "film.h"
#define FILM
#include "scenes.h"
#include "../game/wish.h"

enum { END, MUSIC, PIC, PART, STARS, SAY, WAIT, FACE, EFFECT, SOUND, CLEAR, CHOOSE, HINT };
enum { CUT, FADE, WIPE, DISSOLVE, SCAN };
enum { GLITCH, FLASH, SHAKE, TINT, SHADOW };

#define SCREEN MEM(0x4400)
#define SPRITES MEM(0x4800)
#define SPRITE_0 0x20
#define LETTERS MEM(0x5000)
#define BASE_S MEM(0x5400)
#define BASE_C MEM(0x5800)
#define PAIRS(t) MEM(0x5C00 + ((u16)(t) << 8))
#define SINGLES(t) MEM(0x5E00 + ((u16)(t) << 8))
#define DOTS MEM(0x6000)
#define COLOUR MEM(0xD800)
#define ROWS 19
#define STAR_S 0xBF                       /* a black cell's colours: dark grey, light grey, */
#define STAR_C 1                          /* white, for the three layers of stars */
#define PARTS 4
#define LONG_PRESS 25

static u16 now, due;                      /* pictures since the scene began; when what goes on now is over */
static u8 last;
static u8 lang;
static const u8 *pc;
static u8 text_bank;

static u8 hold, was_down, pressed, quit;  /* pressed: and let go; quit: held */

static u8 pic_bank;
static const u8 *pic;
static u8 row_tone[ROWS];                 /* which table a row's colours go through */

static u8 face_col, face_bank, face_look; /* face_col 0: none */
static const u8 *face;
static u8 talking;

static struct part {
    u8 n, frames, look, own, first;
    u16 left, x1;
    u8 y1;
    i32 x, y, dx, dy;
} parts[PARTS];
static u8 n_parts, n_looks;
static u8 look_wait;
static u8 off_x, off_y;                   /* the picture is off its place by this (shake) */

#define STARS_MAX 210
static u8 star_x[STARS_MAX], star_y[STARS_MAX], star_wait[60], star_on[60];
static u8 n_far, n_blink, n_near;         /* in this order in the lists */
static u16 star_step;

static u8 seed;

static u8 rnd(void)
{
    seed = (u8)((seed << 1) ^ ((seed & 0x80) ? 0x1D : 0));
    return seed;
}

static void bank(u8 b)
{
    bank_now = b;
    REG(0xDE00) = b;
}

static u16 mul40(u8 r) { return ((u16)r << 5) + ((u16)r << 3); }

/* ---------------------------------------------------------------- colours */
/* table t of 16 colours: also for two in a byte */
static void tone(u8 t, const u8 *of)
{
    u8 a, b, h, *pair = PAIRS(t);
    copy(SINGLES(t), of, 16);
    for (a = 0; a < 16; a++) {
        h = (u8)(of[a] << 4);
        for (b = 0; b < 16; b++) {
            *pair++ = h | of[b];
        }
    }
}

static const u8 PLAIN[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static u8 flat[16];

static const u8 *all_of(u8 colour)
{
    u8 i;
    for (i = 0; i < 16; i++) {
        flat[i] = colour;
    }
    return flat;
}

static void paint(void)
{
    u8 r;
    for (r = 0; r < ROWS; r++) {
        paint_row(r, row_tone[r]);
    }
}

static void rows_through(u8 t)
{
    u8 r;
    for (r = 0; r < ROWS; r++) {
        row_tone[r] = t;
    }
    paint();
}

/* a cell's colours, kept and shown */
static void cell(u16 at, u8 row, u8 s, u8 c)
{
    BASE_S[at] = s;
    BASE_C[at] = c;
    SCREEN[at] = PAIRS(row_tone[row])[s];
    COLOUR[at] = SINGLES(row_tone[row])[c];
}

/* ---------------------------------------------------------------- stars */
static void star(u8 i, u8 on)
{
    static const u8 MASK[4] = {0x3F, 0xCF, 0xF3, 0xFC};
    u8 x = star_x[i], y = star_y[i], row = y >> 3, col = x >> 2, bits;
    u16 at = mul40(row) + col;
    u8 *d = DOTS + (at << 3) + (y & 7);
    if (BASE_S[at] != STAR_S || BASE_C[at] != STAR_C) {
        if (!on || BASE_S[at] || BASE_C[at]) {
            return;                        /* no black cell */
        }
        cell(at, row, STAR_S, STAR_C);
    }
    if (face_col && row >= 11 && col >= face_col && col < face_col + 8) {
        return;
    }
    bits = i < n_far ? 0x55 : i < n_far + n_blink ? 0xAA : 0xFF;
    *d = (*d & MASK[x & 3]) | (on ? bits & (u8)~MASK[x & 3] : 0);
}

static u8 star_shows(u8 i)
{
    return i < n_far || i >= n_far + n_blink || star_on[i - n_far];
}

static void stars_all(void)
{
    u8 i, n = n_far + n_blink + n_near;
    for (i = 0; i < n; i++) {
        if (star_shows(i)) {
            star(i, 1);
        }
    }
}

static void stars_off(void)
{
    u8 i, n = n_far + n_blink + n_near;
    for (i = 0; i < n; i++) {
        star(i, 0);
    }
    n_far = n_blink = n_near = 0;
}

static void stars_step(u8 d)
{
    u8 i;
    for (i = 0; i < n_blink; i++) {
        if (star_wait[i] > d) {
            star_wait[i] -= d;
        } else {
            star_wait[i] += 40 - d;
            star_on[i] ^= 1;
            star(n_far + i, star_on[i]);
        }
    }
    if (n_near) {
        star_step += d;
        if (star_step >= 160) {
            star_step -= 160;
            for (i = n_far + n_blink; i < n_far + n_blink + n_near; i++) {
                star(i, 0);
                star_x[i] = star_x[i] ? star_x[i] - 1 : 159;
                star(i, 1);
            }
        }
    }
}

static void stars_new(void)
{
    u8 i, n, v;
    stars_off();
    n_far = pc[0];
    n_blink = pc[1];
    n_near = pc[2];
    pc += 3;
    n = n_far + n_blink + n_near;
    for (i = 0; i < n; i++) {
        star_x[i] = *pc++;
        star_y[i] = *pc++;
    }
    v = (u8)(now % 80);                    /* 40 on, 40 off */
    for (i = 0; i < n_blink; i++) {
        star_on[i] = v < 40;
        star_wait[i] = (v < 40 ? 40 : 80) - v;
        v += i & 1 ? 7 : 6;
        if (v >= 80) {
            v -= 80;
        }
    }
    star_step = now % 160;
    stars_all();
}

/* ---------------------------------------------------------------- the picture */
/* n of its cells */
static void pic_cells(u16 at, u8 n)
{
    copy(DOTS + (at << 3), pic + (at << 3), (u8)(n << 3));
    copy(BASE_S + at, pic + 6080 + at, n);
    copy(BASE_C + at, pic + 6840 + at, n);
}

static void face_show(u8 look)
{
    const u8 *f = face + ((u16)look << 9) + ((u16)look << 7);
    u8 r;
    u16 at = mul40(11) + face_col;
    face_look = look;
    bank(face_bank);
    for (r = 0; r < 8; r++, at += 40) {
        copy(DOTS + (at << 3), f + ((u16)r << 6), 64);
        copy(BASE_S + at, f + 512 + ((u16)r << 3), 8);
        copy(BASE_C + at, f + 576 + ((u16)r << 3), 8);
        paint_row((u8)(11 + r), row_tone[11 + r]);
    }
    bank(text_bank);
}

static void face_step(void)
{
    static const u8 MOUTH[4] = {0, 1, 2, 1};
    u8 look = talking ? MOUTH[now >> 3 & 3] : now % 185 < 6 ? 3 : 0;
    if (look != face_look) {
        face_show(look);
    }
}

/* ---------------------------------------------------------------- moving parts: sprites */
static void parts_show(void)
{
    u8 i, k, s = 0, on = 0, high = 0, bit = 1, y;
    u16 x, sx;
    struct part *p = parts;
    for (i = 0; i < n_parts; i++, p++) {
        x = (u16)(p->x >> 16) + 24 + off_x;
        y = (u8)(p->y >> 16) + 50 - off_y;
        for (k = 0; k < p->n; k++, s++, bit <<= 1) {
            sx = k & 1 ? x + 24 : x;
            REG(0xD000 + 2 * s) = (u8)sx;
            REG(0xD001 + 2 * s) = k & 2 ? y + 21 : y;
            if (sx >> 8) {
                high |= bit;
            }
            on |= bit;
            REG(0x47F8 + s) = (u8)(SPRITE_0 + p->first + p->look * p->n + k);
        }
    }
    REG(0xD010) = high;
    REG(0xD015) = on;
}

static void parts_colours(u8 t)
{
    static u8 m1, m2;
    const u8 *of = SINGLES(t);
    u8 i, k, s = 0;
    if (t == 0xFF) {                      /* new ones, at pc */
        m1 = pc[0];
        m2 = pc[1];
        of = PLAIN;
    }
    REG(0xD025) = of[m1];
    REG(0xD026) = of[m2];
    for (i = 0; i < n_parts; i++) {
        for (k = 0; k < parts[i].n; k++) {
            REG(0xD027 + s++) = of[parts[i].own];
        }
    }
}

static void parts_step(u8 d)
{
    u8 i, looks = 0;
    struct part *p = parts;
    look_wait += d;
    if (look_wait >= 8) {                 /* 6 a second */
        look_wait -= 8;
        looks = 1;
    }
    for (i = 0; i < n_parts; i++, p++) {
        if (looks && ++p->look >= p->frames) {
            p->look = 0;
        }
        if (p->left > d) {
            p->left -= d;
            for (u8 k = d; k; k--) {
                p->x += p->dx;
                p->y += p->dy;
            }
        } else if (p->left) {
            p->left = 0;
            p->x = (i32)p->x1 << 16;
            p->y = (i32)p->y1 << 16;
        }
    }
    parts_show();
}

static u16 get16(void)
{
    u16 v = pc[0] | (u16)pc[1] << 8;
    pc += 2;
    return v;
}

static i32 get32(void)
{
    u16 v = get16();
    return (i32)((u32)get16() << 16 | v);
}

static void part_new(void)
{
    struct part *p = &parts[n_parts++];
    u8 b;
    const u8 *from;
    p->n = pc[0];
    p->frames = pc[1];
    p->own = pc[2];
    pc += 3;
    parts_colours(0xFF);
    b = pc[2];
    pc += 3;
    from = (const u8 *)get16();
    p->x = get32();
    p->dx = get32();
    p->y = get32();
    p->dy = get32();
    p->left = get16();
    p->look = 0;
    p->first = n_looks;
    p->x1 = *pc | (u16)pc[1] << 8;
    p->y1 = pc[2];
    pc += 3;
    bank(b);
    for (b = p->n * p->frames; b; b--) {
        copy(SPRITES + ((u16)n_looks++ << 6), from, 64);
        from += 64;
    }
    bank(text_bank);
    parts_show();
}

/* ---------------------------------------------------------------- time */
/* The lines that nothing pulls, of both ports. A push of port 2's stick joins a column of the keyboard to ground, and its keys look
 * like port 1: then port 2 counts alone. */
static u8 lines(void)
{
    u8 a = REG(0xDC00);
    return (a & 15) == 15 ? a & REG(0xDC01) : a;
}

/* The button: of the joystick in port 2, or in port 1 that of a joystick or a mouse; and Space, which lies in the one column of
 * the keyboard that is chosen all the time (main: $DC00 is $7F, only bit 7 is an output). */
static void buttons(u8 d)
{
    if (lines() & 0x10) {
        pressed |= was_down == 1 && !quit;
        was_down = 0;
    } else if (!was_down) {
        was_down = 1;
        hold = 0;
    } else if (was_down == 1) {            /* 2: held since before the scene, which is no press */
        hold += d;
        if (hold >= LONG_PRESS) {
            quit = 1;
        }
    }
}

static void step(void)
{
    u8 d;
    while (frames == last) {
    }
    d = (u8)(frames - last);
    last += d;
    now += d;
    parts_step(d);
    buttons(d);
    stars_step(d);
    if (face_col) {
        face_step();
    }
}

static void until_due(void)
{
    while ((i16)(due - now) > 0) {
        step();
    }
}

static void take(u16 n)
{
    due += n;
    until_due();
}

/* ---------------------------------------------------------------- pictures one after the other */
static void fade(u8 out)
{
    u8 k;
    for (k = 1; k < 8 && !(quit && !out); k++) {
        tone(1, FADES[out ? 8 - k : k]);
        paint();
        parts_colours(1);
        take(3);
    }
}

static void picture(u8 how, u8 b, u8 page)
{
    u8 r, c, k, had = face_col;
    u16 at, i;
    const u8 *order = MEM(ORDER_AT);
    pic_bank = b;
    pic = MEM((u16)page << 8);
    face_col = 0;                          /* it is drawn again when the picture is there */
    if (how == FADE || how == CUT) {
        if (how == FADE) {
            for (r = 0; r < ROWS; r++) {
                row_tone[r] = 1;
            }
            fade(1);
        }
        tone(1, all_of(0));
        rows_through(1);
        bank(b);
        copy_pages(DOTS, pic, 23);
        copy(DOTS + 5888, pic + 5888, 192);
        for (r = 0; r < ROWS; r++) {
            at = mul40(r);
            copy(BASE_S + at, pic + 6080 + at, 40);
            copy(BASE_C + at, pic + 6840 + at, 40);
        }
        bank(text_bank);
        if (how == FADE) {
            take(8);
            fade(0);
        }
        rows_through(0);
        parts_colours(0);
    } else if (how == WIPE) {
        for (c = 0; c < 40; c++) {
            bank(b);
            for (r = 0, at = c; r < ROWS; r++, at += 40) {
                pic_cells(at, 1);
                cell(at, r, BASE_S[at], BASE_C[at]);
            }
            bank(text_bank);
            due += c & 3 ? 1 : 0;           /* 30 pictures */
            until_due();
        }
    } else if (how == SCAN) {
        for (r = 0; r < ROWS; r++) {
            bank(b);
            pic_cells(mul40(r), 20);
            pic_cells(mul40(r) + 20, 20);
            bank(text_bank);
            paint_row(r, row_tone[r]);
            v_line_paper[0] = 1;
            v_one = 1;
            v_line[0] = (u8)(51 + 6 + 8 * r);
            take(r & 1 ? 3 : 2);
        }
        v_line[0] = 0;
        v_one = 0;
    } else {
        for (i = 0, k = 0; i < 760; i++) {
            bank(ORDER_BANK);
            r = *order++;
            c = *order++;                  /* the row in its upper five bits */
            at = (u16)(c & 3) << 8 | r;
            r = c >> 3;
            bank(b);
            pic_cells(at, 1);
            cell(at, r, BASE_S[at], BASE_C[at]);
            if (++k == 19) {
                k = 0;
                bank(text_bank);
                take(1);
            }
        }
        bank(text_bank);
    }
    stars_all();
    if (had) {
        face_col = had;
        face_show(0);
    }
}

/* ---------------------------------------------------------------- effects */
static void glitch(u16 n)
{
    u8 i, k, y, h, v;
    for (; n && !quit; n = n > 4 ? n - 4 : 0) {
        for (i = 0; i < 152; i++) {
            wobble[i] = 0x18;
        }
        for (k = 0; k < 5; k++) {
            y = rnd() % 145;
            h = (rnd() & 7) + 1;
            v = 0x18 | (rnd() & 7);
            for (; h; h--) {
                wobble[y++] = v;
            }
        }
        v_wobble = 1;
        take(n > 4 ? 4 : n);
    }
    v_wobble = 0;
}

static void shake(u16 n)
{
    u16 left;
    for (left = n; left && !quit; left = left > 4 ? left - 4 : 0) {
        off_x = (u8)((rnd() & 7) * left / n);
        off_y = (u8)((rnd() & 3) * left / n);
        v_d016 = 0x18 | off_x;
        v_d011 = 0x3B - off_y;
        take(left > 4 ? 4 : left);
    }
    off_x = off_y = 0;
    v_d016 = 0x18;
    v_d011 = 0x3B;
}

/* A band of shadow, 61 lines, goes up over the picture: blue paper to the line, the other colours a row at a time. */
static u8 good_line(u8 y)                  /* a line of the picture where the paper may change; 0: outside */
{
    if (y == 0 || y >= 143) {
        return 0;
    }
    y += 51;
    return (y & 7) == 4 ? y + 1 : y;
}

static void shadow(u16 n)
{
    i32 top = (i32)152 << 16, by = ((i32)213 << 16) / (i16)n;
    u16 end;
    i16 t, mid;
    u8 r, w;
    tone(1, SHADED);
    end = due + n;
    while ((i16)(end - now) > 0 && !quit) {
        due++;
        step();
        top = ((i32)152 << 16) - by * (i16)(n - (end - now));
        t = (i16)(top >> 16);
        v_paper = t <= 0 && t + 61 > 0 ? 6 : 0;
        v_line_paper[0] = 6;
        v_line_paper[1] = 0;
        v_line[0] = t > 0 ? good_line((u8)t) : 0;
        v_line[1] = t + 61 > 0 && t + 61 < 152 ? good_line((u8)(t + 61)) : 0;
        for (r = 0; r < ROWS; r++) {
            mid = (i16)(r << 3) + 4;
            w = mid >= t && mid < t + 61;
            if (w != row_tone[r]) {
                row_tone[r] = w;
                paint_row(r, w);
            }
        }
    }
    due = end;
    v_line[0] = v_line[1] = v_paper = 0;
    rows_through(0);
}

static void effect(u8 what, u8 arg, u16 n)
{
    switch (what) {
    case GLITCH:
        glitch(n);
        break;
    case SHAKE:
        shake(n);
        break;
    case SHADOW:
        shadow(n);
        break;
    default:
        tone(1, what == TINT ? TINTS[arg] : all_of(1));
        parts_colours(1);
        v_paper = SINGLES(1)[0];
        rows_through(1);
        take(n);
        v_paper = 0;
        rows_through(0);
        parts_colours(0);
    }
}

/* ---------------------------------------------------------------- words */
static void words_clear(void)
{
    u16 i;
    for (i = 0; i < 240; i++) {
        SCREEN[760 + i] = 0;
        COLOUR[760 + i] = 1;
    }
}

/* a line at pc: row, column, how many letters, the letters. slow: letter for letter */
static void words(u8 colour, u8 slow)
{
    u16 at = mul40(pc[0]) + pc[1];
    u8 n = pc[2];
    pc += 3;
    for (; n; n--, at++, pc++) {
        COLOUR[at] = colour;
        SCREEN[at] = *pc;
        if (slow && !pressed && !quit) {
            take(2);
        }
    }
}

static void say(void)
{
    u8 n = *pc++;
    words_clear();
    talking = 1;
    pressed = 0;
    for (; n; n--) {
        words(1, 1);
    }
    if (pressed) {
        due = now;
        pressed = 0;
    }
    talking = 0;
}

static void choose(void)
{
    u8 row[2], col[2], sel = 0, shown = 0xFF, i, k, j, my = REG(0xD41A);
    u16 waited = 0;
    words_clear();
    for (i = 0; i < 2; i++) {
        row[i] = pc[0];
        col[i] = pc[1];
        words(15, 0);
    }
    pressed = 0;
    while (!pressed && !quit && waited < 1500) {
        if (sel != shown) {
            shown = sel;
            for (i = 0; i < 2; i++) {
                SCREEN[mul40(row[i]) + col[i] - 2] = i == sel ? '>' - ' ' : 0;
                for (k = 0; k < 40; k++) {
                    COLOUR[mul40(row[i]) + k] = i == sel ? 3 : 15;
                }
            }
        }
        take(1);
        waited++;
        j = (u8)~lines();                         /* port 1 too: a joystick, or the keys 1 and 2, which lie on its up and right */
        i = (u8)(REG(0xD41A) - my) & 0x7F;         /* a mouse: up or down by 8 steps or more */
        if (i >= 16 && i < 112) {
            my = REG(0xD41A);
            j |= i < 64 ? 1 : 2;
        }
        if (j & 5) {
            sel = 0;
        } else if (j & 10) {
            sel = 1;
        }
    }
    pressed = 0;
    pc = (const u8 *)(pc[2 * sel] | (u16)pc[2 * sel + 1] << 8);
    words_clear();
}

/* ---------------------------------------------------------------- a scene */
static void face_off(void)
{
    u8 r, c = face_col;
    if (c) {
        face_col = 0;
        bank(pic_bank);
        for (r = 11; r < 19; r++) {
            pic_cells(mul40(r) + c, 8);
        }
        bank(text_bank);
        for (r = 11; r < 19; r++) {
            paint_row(r, row_tone[r]);
        }
        stars_all();
    }
}

static void clear(void)
{
    n_parts = n_looks = 0;
    parts_show();
    face_off();
}

static void tune(u8 b)
{
    tune_bank = b;
    tune_start = 1;
}

static void play(u8 nr)
{
    u8 i, op;
    i = lang ? (u8)(nr + N_SCENES) : nr;
    text_bank = SC_BANK[i];
    pc = (const u8 *)SC_AT[i];
    bank(text_bank);
    now = due = 0;
    last = frames;
    quit = pressed = 0;
    was_down = 2;
    while (!quit && (op = *pc++) != END) {
        switch (op) {
        case MUSIC:
            tune(*pc++);
            break;
        case PIC:
            pc += 3;
            picture(pc[-3], pc[-2], pc[-1]);
            break;
        case PART:
            part_new();
            break;
        case STARS:
            stars_new();
            break;
        case SAY:
            say();
            break;
        case WAIT:
            due += get16();
            pressed = 0;
            while ((i16)(due - now) > 0 && !pressed && !quit) {
                step();
            }
            if (pressed) {
                due = now;
                pressed = 0;
            }
            break;
        case FACE:
            if (*pc != face_col) {
                face_off();
            }
            face_col = pc[0];
            face_bank = pc[1];
            pc += 2;
            face = (const u8 *)get16();
            face_show(0);
            break;
        case EFFECT:
            pc += 4;
            effect(pc[-4], pc[-3], pc[-2] | (u16)pc[-1] << 8);
            break;
        case SOUND:
            sfx = *pc++;
            break;
        case CLEAR:
            clear();
            break;
        case CHOOSE:
            choose();
            break;
        case HINT:
            words(11, 0);
            break;
        }
    }
    if (!quit) {
        take(50);
    }
    due = now;
    words_clear();
    for (i = 0; i < ROWS; i++) {
        row_tone[i] = 1;
    }
    fade(1);
    tone(1, all_of(0));
    rows_through(1);
    stars_off();
    clear();
    rows_through(0);
}

int main(void)
{
    u8 i;
    u16 k;
    REG(0x01) = 0x37;
    REG(0xD011) = 0x0B;
    REG(0xD01A) = 0;
    REG(0xD015) = 0;
    for (k = 0; k < 0x400; k++) {          /* what the music and the interrupt keep */
        MEM(0x0400)[k] = 0;
    }
    for (k = 0x4400; k < 0x8000; k++) {
        *MEM(k) = 0;
    }
    REG(0xDC00) = 0x7F;                    /* port 1's mouse to the SID, and the column of Space, 1 and 2 */
    REG(0xDC02) = 0x80;
    REG(0xDC03) = 0;
    REG(0xDD02) |= 3;
    REG(0xDD00) = (REG(0xDD00) & 0xFC) | 2;    /* the VIC sees $4000 to $7FFF */
    REG(0xD020) = 0;
    REG(0xD021) = 0;
    REG(0xD017) = REG(0xD01D) = REG(0xD01B) = 0;
    REG(0xD01C) = 0xFF;
    bank(FONT_BANK);
    for (k = 0; k < FONT_N; k++) {
        LETTERS[k] = MEM(FONT_AT)[k];
    }
    tone(0, PLAIN);
    tone(1, all_of(0));
    words_clear();
    rows_through(0);
    v_d011 = 0x3B;
    v_d016 = 0x18;
    seed = 0x5A;
    lang = WISH[W_LANG] == 0 ? 0 : 1;
    irq_start();
    REG(0x0340) = 9;                       /* for the tests: how far the start has come */
    if (WISH[W_SCENE] == 0xFF) {
        WISH[W_SCENE] = SC_INTRO;
    }
    for (i = 0; i < W_SCENES; i++) {
        if (WISH[W_SCENE + i] < N_SCENES) {
            play(WISH[W_SCENE + i]);
        }
    }
    WISH[W_PROGRAM] = PROGRAM_GAME;
    leave();
}
