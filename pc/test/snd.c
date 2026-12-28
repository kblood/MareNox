/* The sound's test: no window, no sound card. It includes snd.c so that the player's registers can be read.
 *   regs TUNE FRAMES OUT.txt             the 25 registers of each frame of a tune, as tools/music.py model_frames() makes them
 *   tune NAME RATE SECONDS OUT.wav       the tune through snd_mix, written as a wav (16 bit, mono)
 *   change NAME1 NAME2 RATE OUT.wav      NAME1 for 2 s, then NAME2 (a fade of 0.25 s each way, or a switch at a pattern end)
 *   effect SFX RATE OUT.wav              one effect (an SFX_ number from pc.h) and 0.5 s after it
 *   speed NAME RATE SECONDS              samples a second that snd_mix makes (clock)
 *   dbg TUNE FRAMES                      voice 0 levels per frame (the envelope), for looking at a difference
 *   fxslots                              the effect rules: 80 ms gap for the same effect, three at once, the end
 * Built and run by hand: python pc/build.py test snd; ./pc/built/test-snd.exe regs briefing 500 test-results/x.txt
 * Comparisons with tools/music.py and web/sound-effects.js: test-results/snd/ (not in git). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../snd.c"

static void wav_out(const char *path, const i16 *s, long n, int rate)
{
    FILE *f = fopen(path, "wb");
    long i;
    unsigned long data = (unsigned long)n * 2;
    if (!f) { printf("cannot write %s\n", path); exit(1); }
    fwrite("RIFF", 1, 4, f);
    fputc((int)((36 + data) & 255), f), fputc((int)((36 + data) >> 8 & 255), f);
    fputc((int)((36 + data) >> 16 & 255), f), fputc((int)((36 + data) >> 24 & 255), f);
    fwrite("WAVEfmt \x10\0\0\0\x01\0\x01\0", 1, 16, f);
    fputc(rate & 255, f), fputc(rate >> 8 & 255, f), fputc(rate >> 16 & 255, f), fputc(rate >> 24 & 255, f);
    fputc((rate * 2) & 255, f), fputc((rate * 2) >> 8 & 255, f), fputc((rate * 2) >> 16 & 255, f), fputc((rate * 2) >> 24 & 255, f);
    fputc(2, f), fputc(0, f), fputc(16, f), fputc(0, f);
    fwrite("data", 1, 4, f);
    fputc((int)(data & 255), f), fputc((int)(data >> 8 & 255), f), fputc((int)(data >> 16 & 255), f), fputc((int)(data >> 24 & 255), f);
    for (i = 0; i < n; i++) fputc(s[i] & 255, f), fputc((s[i] >> 8) & 255, f);
    fclose(f);
}

static const u8 *tune_data(const char *name)
{
    u32 len = 0;
    int index = 0;
    const u8 *d;
    tables();
    d = dir_find(tunes_blob, tunes_size, name, &len, &index);
    if (!d) { printf("no tune %s\n", name); exit(1); }
    return d;
}

/* plays `seconds` of the tune as it is now: snd_mix a frame at a time, into the buffer */
static long play(i16 *buf, long cap, double seconds, int rate)
{
    long n = (long)(seconds * rate), done = 0;
    int step = rate / 50;
    if (n > cap) n = cap;
    while (done < n) {
        int k = (int)(n - done < step ? n - done : step);
        snd_mix(buf + done, k);
        done += k;
    }
    return done;
}

int main(int argc, char **argv)
{
    static i16 buf[44100 * 12];
    int rate, frames, i, v;
    long n;
    FILE *f;
    if (argc < 2) { printf("usage: see pc/test/snd.c\n"); return 1; }
    if (pak_start()) { printf("no MARENOX.DAT: python pc/pack.py\n"); return 1; }
    if (!strcmp(argv[1], "regs") && argc == 5) {
        const u8 *d = tune_data(argv[2]);
        frames = atoi(argv[3]);
        f = fopen(argv[4], "w");
        if (!f) return 1;
        mod_init(&tune_mod, d);
        for (i = 0; i < frames; i++) {
            mod_frame(&tune_mod);
            for (v = 0; v < 25; v++) fprintf(f, "%d%c", tune_mod.ram[v], v == 24 ? '\n' : ' ');
        }
        fclose(f);
        return 0;
    }
    if (!strcmp(argv[1], "tune") && argc == 6) {
        rate = atoi(argv[3]);
        snd_start(rate);
        snd_tune(argv[2]);
        n = play(buf, 44100 * 12, atof(argv[4]), rate);
        wav_out(argv[5], buf, n, rate);
        printf("%s %d samples at %d\n", argv[2], (int)n, rate);
        return 0;
    }
    if (!strcmp(argv[1], "change") && argc == 6) {
        rate = atoi(argv[4]);
        snd_start(rate);
        snd_tune(argv[2]);
        n = play(buf, 44100 * 12, 2.0, rate);
        snd_tune(argv[3]);
        n += play(buf + n, 44100 * 12 - n, 2.0, rate);
        wav_out(argv[5], buf, n, rate);
        printf("%d samples at %d\n", (int)n, rate);
        return 0;
    }
    if (!strcmp(argv[1], "effect") && argc == 5) {
        rate = atoi(argv[3]);
        snd_start(rate);
        snd_effect(atoi(argv[2]), 255);
        n = play(buf, 44100 * 12, 0.5, rate);
        wav_out(argv[4], buf, n, rate);
        printf("effect %s: %d samples at %d\n", argv[2], (int)n, rate);
        return 0;
    }
    if (!strcmp(argv[1], "speed") && argc == 5) {
        clock_t t0;
        double secs;
        static i16 small[44100 / 50];
        long total = (long)(atof(argv[4]) * atoi(argv[3])), done = 0;
        int step = atoi(argv[3]) / 50;
        rate = atoi(argv[3]);
        snd_start(rate);
        snd_tune(argv[2]);
        t0 = clock();
        while (done < total) {
            snd_mix(small, step);
            done += step;
        }
        n = done;
        secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
        printf("%s at %d: %ld samples in %.3f s of cpu (%.0f samples a second)\n", argv[2], rate, n, secs,
               secs > 0 ? (double)n / secs : 0.0);
        return 0;
    }
    if (!strcmp(argv[1], "dbg") && argc == 4) {
        const u8 *d = tune_data(argv[2]);
        int fr, i, q, r, t, e;
        mod_init(&tune_mod, d);
        for (fr = 0; fr < atoi(argv[3]); fr++) {
            q = FRAME_CLOCKS / 882, r = FRAME_CLOCKS % 882, t = 0, e = 0;
            for (i = 0; i < 882; i++) { tc[i] = t; t += q; e += r; if (e >= 882) e -= 882, t++; }
            flen = 882;
            mod_frame(&tune_mod);
            mod_render(&tune_mod, 882, tmp);
            printf("frame %d ram5 %d ram6 %d ctrl0 %d lvl0 %d %d %d last %d out %d %d\n", fr, tune_mod.ram[5],
                   tune_mod.ram[6], tune_mod.ram[4], lvl[0][0], lvl[0][1], lvl[0][100], lvl[0][881], tmp[0], tmp[400]);
        }
        return 0;
    }
    if (!strcmp(argv[1], "fxslots") && argc == 2) {
        int s2, on;
        rate = 44100;
        snd_start(rate);
        snd_effect(SFX_SHOT0, 255);
        on = 0;
        for (s2 = 0; s2 < FX_SLOTS; s2++) on += fx_mod[s2].on;
        printf("first effect: %d playing\n", on);
        snd_effect(SFX_SHOT0, 255);                 /* the same again at once: the 80 ms gap */
        on = 0;
        for (s2 = 0; s2 < FX_SLOTS; s2++) on += fx_mod[s2].on;
        printf("same again at once: %d playing\n", on);
        play(buf, 44100, 0.1, rate);               /* 100 ms later */
        snd_effect(SFX_SHOT0, 255);
        snd_effect(SFX_BOOM, 255);
        snd_effect(SFX_HIT, 255);
        snd_effect(SFX_ALARM, 255);                 /* a fourth: no slot */
        on = 0;
        for (s2 = 0; s2 < FX_SLOTS; s2++) on += fx_mod[s2].on;
        printf("after 100 ms, three more and one too many: %d playing\n", on);
        play(buf, 44100 * 4, 3.0, rate);            /* all end */
        on = 0;
        for (s2 = 0; s2 < FX_SLOTS; s2++) on += fx_mod[s2].on;
        printf("after 3 s: %d playing\n", on);
        return 0;
    }
    printf("see pc/test/snd.c\n");
    return 1;
}
