/* The platform with a window, SDL2 (zlib licence), for Windows and Linux: what pc/pc.h asks of a platform.
 *   window   3 x 320 x 200 dots, whole multiples only, black round it, resizable; F11 or Alt+Enter: full screen
 *   pointer  hidden; in game dots, clamped to the picture; the wheel
 *   keys     K_* names, letters as capitals, digits as digits; keys that come in and go out in one picture are still seen
 *   sound    44100 stereo 16 bit: snd_mix (effects and notes) and the recorded tunes (music.c, a thread of its own) in SDL's
 *            callback; plat_sound(0) locks it (the callback stands still)
 *   frame    the picture is shown, the program waits for the vertical blank and never runs above 70 a second
 *   window closed: in.quit
 * Options:
 *   --script FILE    plays a script as pc/head.c does (same commands, 20 ms a picture, sound goes to a file for sound FILE.wav N);
 *                    no waiting, no sound device, the pointer and keys are the script's only
 *   --shot FILE.png  the picture as it stands when the program ends
 *   --mute           no sound device
 *   --relay URL      the relay for Together (ws:// to 127.0.0.1 or localhost only; else the game's own relay)
 * C89, whole numbers: the only float is none. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "SDL.h"
#include "pc.h"
#include "winsize.h"
#include "music.h"
#ifdef PC_MEET
#include "meet.h"                         /* the room for two: --relay (127.0.0.1 or localhost only) */
#endif

#define RATE 44100                        /* the window's sound; a script's sound is the same */
#define FRAME_MS 20                       /* a script's clock: 20 ms a picture */
#define MAX_FPS 70

static u32 argb[SCR_W * SCR_H];           /* the picture as the texture wants it */
static u32 pal32[256];
static u8 pal[768];                       /* the same colours as RGB, for the picture file */
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static SDL_AudioDeviceID dev;
static int rate = RATE;
static int chans = 1;                     /* the device's channels: 2 with music (stereo), else the effects alone */
#define MIX_CHUNK 2048                    /* frames mixed at a time in the callback */
static i16 mono_mix[MIX_CHUNK];
extern int (*snd_music)(const char *name);   /* snd.c: the recorded tunes (music.c) */
static int scripted, muted, full, shot_done;
static const char *script_name, *shot_name;
static FILE *script, *wav;
static u32 script_ms, wav_n;
static int pause_, wav_left, after, let_key;
static Uint64 last_t, per_frame;
static char dir[400];                     /* where the program lies, with a separator at the end */

static int fail(const char *what)
{
    printf("%s: %s\n", what, SDL_GetError());
    SDL_Quit();
    return 1;
}

/* ---- the picture file (PNG, stored blocks, no compression: the same bytes on every machine) ---- */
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

static u8 zbuf[2 + SCR_H * (6 + SCR_W) + 4];
static u8 *zp;
static u32 za, zb;

static void zput(u8 c)
{
    *zp++ = c;
    za = (za + c) % 65521;
    zb = (zb + za) % 65521;
}

static void png(const char *name)
{
    FILE *f = fopen(name, "wb");
    u8 h[13];
    u32 n = SCR_W + 1;
    int x, y;
    if (!f) { printf("cannot write %s\n", name); return; }
    zp = zbuf, za = 1, zb = 0;
    *zp++ = 0x78, *zp++ = 1;
    for (y = 0; y < SCR_H; y++) {         /* one row: a stored block with its filter byte */
        *zp++ = (u8)(y == SCR_H - 1), *zp++ = (u8)n, *zp++ = (u8)(n >> 8), *zp++ = (u8)~n, *zp++ = (u8)(~n >> 8);
        zput(0);
        for (x = 0; x < SCR_W; x++) zput(scr[y * SCR_W + x]);
    }
    be(zp, zb << 16 | za), zp += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    be(h, SCR_W), be(h + 4, SCR_H), h[8] = 8, h[9] = 3, h[10] = h[11] = h[12] = 0;
    chunk(f, "IHDR", h, 13), chunk(f, "PLTE", pal, 768), chunk(f, "IDAT", zbuf, (u32)(zp - zbuf)), chunk(f, "IEND", zbuf, 0);
    fclose(f);
}

/* ---- a script's sound file: 16 bit mono, as many samples as the frames it is asked for ---- */
static void le32(u32 v) { fputc(v & 255, wav), fputc(v >> 8 & 255, wav), fputc(v >> 16 & 255, wav), fputc(v >> 24, wav); }

static void wav_head(u32 n)
{
    rewind(wav);
    fwrite("RIFF", 1, 4, wav), le32(36 + 2 * n), fwrite("WAVEfmt ", 1, 8, wav), le32(16), le32(1 | 1 << 16);
    le32(RATE), le32(2 * RATE), le32(2 | 16 << 16), fwrite("data", 1, 4, wav), le32(2 * n);
}

/* ---- the sound device: the callback is SDL's thread; plat_sound(0) keeps it from running ---- */
static void audio_cb(void *ud, Uint8 *stream, int len)
{
    i16 *out = (i16 *)stream;
    int n, k;
    (void)ud;
    if (chans != 2) {
        snd_mix(out, len / 2);
        return;
    }
    n = len / 4;                          /* stereo frames */
    while (n > 0) {
        k = n < MIX_CHUNK ? n : MIX_CHUNK;
        snd_mix(mono_mix, k);             /* the effects and the notes */
        music_mix(out, mono_mix, k, vol_tune);
        out += 2 * k, n -= k;
    }
}

static void open_sound(void)
{
    SDL_AudioSpec want, have;
    if (scripted || muted) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) { printf("no sound: %s\n", SDL_GetError()); return; }
    memset(&want, 0, sizeof want);
    want.freq = RATE, want.format = AUDIO_S16SYS, want.channels = 2, want.samples = 1024, want.callback = audio_cb;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!dev) { printf("no sound: %s\n", SDL_GetError()); return; }
    rate = have.freq;
    chans = have.channels == 2 ? 2 : 1;
}

/* ---- the program's start and end ---- */
/* the recorded tunes: music/full beside the program (pc/music.c reads its music.json and the MP3s there) */
static const char *folder_of_tunes(void)
{
    static char f[480];
    strcpy(f, dir);
    strcat(f, "music/full");
    return f;
}

/* the Together pages' copy and paste (pc.h): the room's code to and from the system clipboard */
int plat_paste(char *to, int size)
{
    char *t = SDL_HasClipboardText() ? SDL_GetClipboardText() : 0;
    to[0] = 0;
    if (!t) return 0;
    strncpy(to, t, (size_t)size - 1), to[size - 1] = 0;
    SDL_free(t);
    return to[0] != 0;
}

void plat_copy(const char *utf8)
{
    SDL_SetClipboardText(utf8);
}

int plat_start(int argc, char **argv)
{
    int i;
    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--mute")) muted = 1;
        else if (!strcmp(argv[i], "--script") && i + 1 < argc) script_name = argv[++i];
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_name = argv[++i];
#ifdef PC_MEET
        else if (!strcmp(argv[i], "--relay") && i + 1 < argc) meet_relay_option(argv[++i]);
#endif
        else {
            printf("usage: %s [--script FILE] [--shot FILE.png] [--mute]; see pc/sdl.c\n", argv[0]);
            return 1;
        }
    }
    if (script_name) {
        if (!(script = fopen(script_name, "r"))) { printf("cannot read %s\n", script_name); return 1; }
        scripted = 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO)) { printf("no video: %s\n", SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");                 /* nearest: no smoothing */
    {
        /* the largest whole multiple of the picture that fits the screen's usable part (the title bar is kept clear) */
        SDL_Rect usable;
        int scale = 3;
        if (SDL_GetDisplayUsableBounds(0, &usable) == 0) scale = win_scale(usable.w, usable.h, SCR_W, SCR_H);
        win = SDL_CreateWindow("Mare Nox", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, scale * SCR_W, scale * SCR_H, SDL_WINDOW_RESIZABLE);
    }
    if (!win) return fail("window");
    SDL_SetWindowMinimumSize(win, SCR_W, SCR_H);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) return fail("renderer");
    SDL_RenderSetLogicalSize(ren, SCR_W, SCR_H);
    SDL_RenderSetIntegerScale(ren, SDL_TRUE);                        /* whole multiples only; the rest is black */
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SCR_W, SCR_H);
    if (!tex) return fail("texture");
    SDL_ShowCursor(SDL_DISABLE);
    {
        char *base = SDL_GetBasePath();
        strcpy(dir, "");
        if (base) strncpy(dir, base, sizeof dir - 1), dir[sizeof dir - 1] = 0, SDL_free(base);
    }
    per_frame = SDL_GetPerformanceFrequency() / MAX_FPS;
    last_t = SDL_GetPerformanceCounter();
    in.x = 160, in.y = 100;
    open_sound();
    snd_start(rate);
    if (dev && music_start(folder_of_tunes(), rate)) snd_music = music_tune;
    if (dev) SDL_PauseAudioDevice(dev, 0);
    return 0;
}

/* a message for the player: a box over the window, and the console too when there is one */
void plat_alert(const char *text)
{
    printf("%s\n", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Mare Nox", text, win);
}

void plat_end(void)
{
    snd_music = 0;
    music_stop();
    if (wav) wav_head(wav_n), fclose(wav), wav = 0;
    if (shot_name && !shot_done) png(shot_name), shot_done = 1;
    if (script) fclose(script), script = 0;
    if (dev) SDL_CloseAudioDevice(dev), dev = 0;
    if (tex) SDL_DestroyTexture(tex), tex = 0;
    if (ren) SDL_DestroyRenderer(ren), ren = 0;
    if (win) SDL_DestroyWindow(win), win = 0;
    SDL_Quit();
    fflush(stdout);
}

void plat_palette(const u8 *rgb, int first, int n)
{
    int i;
    for (i = 0; i < n && first + i < 256; i++) {
        memcpy(pal + 3 * (first + i), rgb + 3 * i, 3);
        pal32[first + i] = 0xFF000000u | (u32)rgb[3 * i] << 16 | (u32)rgb[3 * i + 1] << 8 | rgb[3 * i + 2];
    }
}

u32 plat_ms(void) { return scripted ? script_ms : SDL_GetTicks(); }

void plat_sound(int on)
{
    if (!dev) return;
    if (on) SDL_UnlockAudioDevice(dev);
    else SDL_LockAudioDevice(dev);
}

const char *plat_file(const char *name)
{
    static char path[480];
    if (strlen(dir) + strlen(name) >= sizeof path) return name;
    strcpy(path, dir);
    strcat(path, name);
    return path;
}

/* saves and settings: the user's preferences folder (SDL_GetPrefPath), else the program's folder */
static char prefs[480];
const char *plat_save_file(const char *name)
{
    static char path[520];
    char *p;
    if (!prefs[0]) {
        p = SDL_GetPrefPath("MareNox", "MareNox");
        strcpy(prefs, dir);
        if (p) {
            strncpy(prefs, p, sizeof prefs - 1);
            prefs[sizeof prefs - 1] = 0;
            SDL_free(p);
        }
    }
    if (strlen(prefs) + strlen(name) >= sizeof path) return name;
    strcpy(path, prefs);
    strcat(path, name);
    return path;
}

/* ---- the picture to the window, and the wait ---- */
static void present(void)
{
    int i;
    for (i = 0; i < SCR_W * SCR_H; i++) argb[i] = pal32[scr[i]];
    SDL_UpdateTexture(tex, NULL, argb, SCR_W * (int)sizeof(u32));
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

static void pace(void)
{
    Uint64 now;
    do {
        now = SDL_GetPerformanceCounter();
        if (now - last_t < per_frame) SDL_Delay(1);
    } while (now - last_t < per_frame);
    last_t = now;
}

/* ---- the input: the window's dots, the keys ---- */
/* the pointer's place in the picture: clamped to the picture for the hover; 1 when the window's dot is in the picture itself */
static int pointer(int wx, int wy)
{
    int w = 0, h = 0, s, ox, oy, x, y;
    SDL_GetRendererOutputSize(ren, &w, &h);
    s = w / SCR_W < h / SCR_H ? w / SCR_W : h / SCR_H;
    if (s < 1) s = 1;
    ox = (w - SCR_W * s) / 2, oy = (h - SCR_H * s) / 2;
    x = wx >= ox ? (wx - ox) / s : 0, y = wy >= oy ? (wy - oy) / s : 0;
    in.x = x > SCR_W - 1 ? SCR_W - 1 : x;
    in.y = y > SCR_H - 1 ? SCR_H - 1 : y;
    return wx >= ox && wy >= oy && wx < ox + SCR_W * s && wy < oy + SCR_H * s;
}

static void button(Uint8 b, int down)
{
    if (b == SDL_BUTTON_LEFT) {
        if (down) in.left = in.left_hit = 1;
        else in.left = 0, in.left_up = 1;
    } else if (b == SDL_BUTTON_RIGHT) {
        if (down) in.right = in.right_hit = 1;
        else in.right = 0;
    } else if (b == SDL_BUTTON_MIDDLE) {
        in.middle = (u8)(down != 0);
    }
}

static int code_of(SDL_Keycode k)
{
    switch (k) {
    case SDLK_ESCAPE: return K_ESC;
    case SDLK_LALT: case SDLK_RALT: return K_ALT;
    case SDLK_RETURN: case SDLK_KP_ENTER: return K_ENTER;
    case SDLK_SPACE: return K_SPACE;
    case SDLK_LEFT: return K_LEFT;
    case SDLK_RIGHT: return K_RIGHT;
    case SDLK_UP: return K_UP;
    case SDLK_DOWN: return K_DOWN;
    case SDLK_LCTRL: case SDLK_RCTRL: return K_CTRL;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return K_SHIFT;
    case SDLK_TAB: return K_TAB;
    case SDLK_PAGEUP: return K_PGUP;
    case SDLK_PAGEDOWN: return K_PGDN;
    case SDLK_BACKSPACE: return K_BACK;                     /* the room's code: the last letter goes */
    case SDLK_PLUS: case SDLK_KP_PLUS: return '+';          /* the speed keys: + and - (also on the keypad), = as well */
    case SDLK_MINUS: case SDLK_KP_MINUS: return '-';
    case SDLK_EQUALS: return '=';
    case SDLK_KP_0: return '0';                              /* the keypad's digits are the digit keys */
    case SDLK_KP_1: return '1';
    case SDLK_KP_2: return '2';
    case SDLK_KP_3: return '3';
    case SDLK_KP_4: return '4';
    case SDLK_KP_5: return '5';
    case SDLK_KP_6: return '6';
    case SDLK_KP_7: return '7';
    case SDLK_KP_8: return '8';
    case SDLK_KP_9: return '9';
    default: break;
    }
    if (k >= 'a' && k <= 'z') return (int)k - 32;
    if (k >= '0' && k <= '9') return (int)k;
    return 0;
}

/* full screen or not: F11 and Alt+Enter toggle it; the game reads it back for the settings and sets it when it loads them */
void plat_full(int on)
{
    full = on != 0;
    if (win) SDL_SetWindowFullscreen(win, full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}
int plat_is_full(void) { return full; }

static void key(SDL_Keycode k, Uint16 mod, int repeat, int down)
{
    int c;
    if (down && !repeat && (k == SDLK_F11 || (k == SDLK_RETURN && (mod & KMOD_ALT)))) {
        plat_full(!full);
        return;
    }
    c = code_of(k);
    if (!c) return;
    if (down) {
        in.held[c & 127] = 1;
        if (!repeat && in.n_hit < 16) in.hit[in.n_hit++] = (u8)c;
    } else {
        in.held[c & 127] = 0;
    }
}

static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: in.quit = in.closed = 1; break;
        case SDL_WINDOWEVENT: if (e.window.event == SDL_WINDOWEVENT_CLOSE) in.quit = in.closed = 1; break;
        default:
            if (scripted) break;
            if (e.type == SDL_MOUSEMOTION) pointer(e.motion.x, e.motion.y);
            else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
                /* a press in the black border (or the bars of a full screen) is nothing; a release always counts, so a drag ends */
                if (pointer(e.button.x, e.button.y) || e.type == SDL_MOUSEBUTTONUP)
                    button(e.button.button, e.type == SDL_MOUSEBUTTONDOWN);
            } else if (e.type == SDL_MOUSEWHEEL) {
                in.wheel += e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
            } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
                key(e.key.keysym.sym, e.key.keysym.mod, e.key.repeat, e.type == SDL_KEYDOWN);
            }
            break;
        }
    }
}

/* ---- a script, the same commands as pc/head.c ---- */
static int key_of(const char *s)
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

static void press(int k) { in.held[k & 127] = 1; if (in.n_hit < 16) in.hit[in.n_hit++] = (u8)k; }

static void script_step(void)
{
    static char line[200];
    char w[4][64];
    int n;
    if (pause_ > 0) { pause_--; return; }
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
        if (!strcmp(w[0], "key") && n > 1) { press(let_key = key_of(w[1])); return; }
        if (!strcmp(w[0], "hold") && n > 1) { press(key_of(w[1])); return; }
        if (!strcmp(w[0], "free") && n > 1) { in.held[key_of(w[1]) & 127] = 0; return; }
        if (!strcmp(w[0], "shot") && n > 1) { png(w[1]); continue; }
        if (!strcmp(w[0], "sound") && n > 2) {
            if (!(wav = fopen(w[1], "wb"))) exit(1);
            wav_n = 0, wav_head(0), wav_left = atoi(w[2]);
            continue;
        }
        if (!strcmp(w[0], "close")) { in.quit = in.closed = 1; continue; }     /* the window's close: a war asks first */
        if (!strcmp(w[0], "expect") && n > 1) {                            /* expect war | title: the script fails when it is not so */
            if ((!strcmp(w[1], "war")) != (game_in_war() != 0)) { printf("the script says: %s", line); exit(1); }
            continue;
        }
        if (!strcmp(w[0], "quit")) break;
        printf("the script says: %s", line);
        exit(1);
    }
    in.quit = 1;
}

void plat_frame(void)
{
    static i16 s[RATE / 50];
    int i;
    present();
    if (scripted) {
        script_ms += FRAME_MS;
        snd_mix(s, RATE / 50);
        if (wav_left) {
            for (i = 0; i < RATE / 50; i++) fputc(s[i] & 255, wav), fputc(s[i] >> 8 & 255, wav);
            wav_n += RATE / 50;
            if (!--wav_left) wav_head(wav_n), fclose(wav), wav = 0;
        }
    } else {
        pace();
    }
    in.left_hit = in.right_hit = in.left_up = in.n_hit = 0, in.wheel = 0;
    if (let_key) in.held[let_key] = 0, let_key = 0;
    pump();                               /* a script's run takes only the close of the window from here */
    if (scripted && (!in.quit || in.closed)) script_step();
    if (in.quit && !in.closed && shot_name && !shot_done) png(shot_name), shot_done = 1;
}
