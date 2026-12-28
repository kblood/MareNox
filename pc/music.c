/* music.c: the recorded tunes of the PC programs with sound (Windows and Linux). Two players: the tune that goes out and the
 * one that comes in, so a change is a cross-fade of about one second. Each player reads its MP3 with a decoder of its own
 * (music/mp3.c, dr_mp3); a tune that loops has a second decoder, kept at the loop's start, so the jump back has no gap.
 * Threads: the game asks (music_tune, the game's thread), the pump opens, decodes and closes (a thread of its own when
 * MUSIC_SDL; the tests call music_pump themselves), the sound callback (music_mix) only reads the rings. The callback takes
 * no lock and opens no file: the positions and the flags are atomic (SDL_atomic_t), each ring has one writer and one reader.
 * A file that is missing, empty, cut short or not an MP3 is no tune: music_tune answers 0 and the notes play, with no message.
 * C89, whole numbers only. The index (music.json) is read by a small parser for its one shape. */
#include <stdio.h>
#include <string.h>
#include "pc.h"
#include "music.h"
#include "music/mp3.h"
#ifdef MUSIC_SDL
#include "SDL.h"
#endif

#define SLOTS 2                 /* the tune that goes out and the one that comes in */
#define RING 65536              /* frames in a ring: a power of two; the pump keeps about a second (rate) of them ready */
#define CHUNK 1024              /* source frames read at a time */
#define SRC_RATE 44100          /* the files are 44.1 kHz stereo; the index counts their frames */
#define BYTES_PER_SEC 16000     /* the files are 128 kbit/s constant */
#define INDEX_MAX 32
#define NAME_MAX 24
#define PATH_MAX_M 512          /* a folder of up to 400 bytes, the name and the extension */
#define FOLDER_MAX 400
#define FULL (1 << 20)          /* a player's level: FULL is the whole tune */
#define MUSIC_GAIN 26           /* the tunes at 0.1 per volume step, so volume 8 is 0.8 (with the effects at 1.0) */

#ifdef MUSIC_SDL
typedef SDL_atomic_t mint;
#define MGET(p) SDL_AtomicGet(p)
#define MSET(p, v) SDL_AtomicSet((p), (v))
#else
typedef struct {
    int v;
} mint;
#define MGET(p) ((p)->v)
#define MSET(p, x) ((p)->v = (x))
#endif

typedef struct {
    char name[NAME_MAX];
    long start, loop, total;    /* frames at SRC_RATE: the loop starts at start and jumps back from start + loop; loop 0: once */
    int valid;                  /* the file is there, whole and an MP3 at SRC_RATE (checked once, in music_start) */
} Entry;

typedef struct {
    int open;                   /* pump only: the decoders are open */
    int looping, eof;           /* pump only: a tune with a loop; nothing more to read */
    char name[NAME_MAX];
    Entry e;
    Mp3 *dec[2];                /* the one that plays, and the one that is kept at the loop's start */
    int cur;
    long at;                    /* the frame the playing decoder is at */
    int chans, src_rate;
    long step, frac;            /* the resampler: source frames per output frame (Q16), and the position (Q16) */
    int primed;
    short p[2], c[2];           /* the source frames either side of the position */
    short src[CHUNK * 2];
    int src_n, src_i;
    unsigned wpos;              /* pump only: frames written */
    mint on, target, quiet, rd, wr;
    short ring[RING * 2];
} Slot;

static Entry index_[INDEX_MAX];
static int n_index;
static int file_ok(const Entry *e);
static char folder[PATH_MAX_M];         /* the folder with music.json, ends in a slash */
static int ready;                       /* music_start has run and the index is there */
static int rate_dev;                    /* the device's rate */
static Slot slot[SLOTS];
static int cg[SLOTS];                   /* sound callback only: each player's level now */
static char req_name[NAME_MAX];         /* the game's request, under the lock */
static int req_serial;
static int done_serial;                 /* pump only */
#ifdef MUSIC_SDL
static SDL_mutex *lock;
static SDL_Thread *thr;
static mint quit;
#endif

/* ---- the lock of the request (SDL build only) ---- */
static void lock_on(void)
{
#ifdef MUSIC_SDL
    if (lock) SDL_LockMutex(lock);
#endif
}

static void lock_off(void)
{
#ifdef MUSIC_SDL
    if (lock) SDL_UnlockMutex(lock);
#endif
}

/* ---- the index: music.json, one shape: "name": { "start": S, "loop": L, "seconds": T } ---- */

/* a number of seconds as frames at SRC_RATE, to four decimals at most; the end of the number is returned */
static const char *frames_of(const char *p, long *out)
{
    long whole = 0, frac = 0, scale = 1;
    int digits = 0;
    while (*p >= '0' && *p <= '9') {
        if (whole < 100000) whole = whole * 10 + (*p - '0');
        p++;
    }
    if (*p == '.') {
        p++;
        while (*p >= '0' && *p <= '9') {
            if (digits < 4) frac = frac * 10 + (*p - '0'), scale *= 10, digits++;
            p++;
        }
    }
    *out = whole * SRC_RATE + frac * SRC_RATE / scale;
    return p;
}

/* a string at p (after its opening quote is at p): copied to out, the text after the closing quote is returned */
static const char *string_of(const char *p, char *out, int size)
{
    int n = 0;
    if (*p != '"') return 0;
    p++;
    while (*p && *p != '"') {
        if (n < size - 1) out[n++] = *p;
        p++;
    }
    out[n] = 0;
    if (*p == '"') p++;
    return p;
}

static const char *skip_space(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

static int load_index(const char *path)
{
    static char text[16384];
    char key[NAME_MAX];
    FILE *f;
    size_t got;
    const char *p, *q;
    int cur = -1;
    n_index = 0;
    f = fopen(path, "rb");
    if (!f) return 0;
    got = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[got] = 0;
    p = text;
    while (*p) {
        if (*p != '"') {
            p++;
            continue;
        }
        q = string_of(p, key, sizeof key);
        if (!q) break;
        p = q;
        q = skip_space(p);
        if (*q != ':') continue;
        q = skip_space(q + 1);
        if (*q == '{') {
            if (n_index < INDEX_MAX) {
                cur = n_index++;
                strcpy(index_[cur].name, key);
                index_[cur].start = index_[cur].loop = index_[cur].total = -1;
                index_[cur].valid = 0;
            } else {
                cur = -1;
            }
            p = q + 1;
        } else if (*q >= '0' && *q <= '9' && cur >= 0) {
            long v;
            p = frames_of(q, &v);
            if (!strcmp(key, "start")) index_[cur].start = v;
            else if (!strcmp(key, "loop")) index_[cur].loop = v;
            else if (!strcmp(key, "seconds")) index_[cur].total = v;
        } else {
            p = q;
        }
    }
    /* an entry that is not whole is no tune */
    {
        int i, kept = 0;
        for (i = 0; i < n_index; i++) {
            Entry *e = &index_[i];
            if (e->start >= 0 && e->loop >= 0 && e->total > 0 && (e->loop == 0 || e->start + e->loop <= e->total)) {
                if (kept != i) index_[kept] = *e;
                kept++;
            }
        }
        n_index = kept;
    }
    return n_index > 0;
}

static Entry *find(const char *name)
{
    int i;
    for (i = 0; i < n_index; i++)
        if (!strcmp(index_[i].name, name)) return &index_[i];
    return 0;
}

/* folder + name + ".mp3" into out (PATH_MAX_M bytes): the folder is at most 400 bytes, the name at most 23 */
static void path_of(char *out, const char *name)
{
    size_t nf = strlen(folder);
    size_t nn = strlen(name);
    if (nn > NAME_MAX - 1) nn = NAME_MAX - 1;
    memcpy(out, folder, nf);
    memcpy(out + nf, name, nn);
    strcpy(out + nf + nn, ".mp3");
}

/* ---- a player: its decoders, the resampler, the ring ---- */
static void close_slot(Slot *s)
{
    int k;
    MSET(&s->on, 0);
    MSET(&s->target, 0);
    MSET(&s->quiet, 1);
    for (k = 0; k < 2; k++) {
        if (s->dec[k]) mp3_close(s->dec[k]);
        s->dec[k] = 0;
    }
    s->open = 0;
}

/* a tune that loops: the playing decoder is at the end of the loop; the other one is at its start and takes over */
static void switch_loop(Slot *s)
{
    Mp3 *old = s->dec[s->cur];
    s->cur ^= 1;
    s->at = s->e.start;
    mp3_seek(old, s->e.start);          /* 0 is fine: the read then gives nothing, and the tune ends */
}

/* the next source frames: up to CHUNK, never past the loop's end; 0 at the end of a tune that has none */
static int decode_more(Slot *s)
{
    long want, got;
    for (;;) {
        if (s->eof) return 0;
        if (s->looping && s->at >= s->e.start + s->e.loop) {
            switch_loop(s);
            continue;
        }
        want = CHUNK;
        if (s->looping && s->e.start + s->e.loop - s->at < want) want = s->e.start + s->e.loop - s->at;
        got = mp3_read(s->dec[s->cur], s->src, want);
        if (got > 0) {
            s->at += got;
            s->src_n = (int)got;
            s->src_i = 0;
            return 1;
        }
        if (s->looping && s->at > s->e.start) {     /* a cut file: back to the loop's start */
            switch_loop(s);
            continue;
        }
        s->eof = 1;
        return 0;
    }
}

/* the next source frame as stereo */
static int next_src(Slot *s, short *f)
{
    if (s->src_i >= s->src_n && !decode_more(s)) return 0;
    if (s->chans == 2) {
        f[0] = s->src[2 * s->src_i];
        f[1] = s->src[2 * s->src_i + 1];
    } else {
        f[0] = f[1] = s->src[s->src_i];
    }
    s->src_i++;
    return 1;
}

/* the next output frame at the device's rate: linear between the two source frames either side of the position */
static int out_frame(Slot *s, short *o)
{
    int k;
    short n[2];
    if (!s->primed) {
        if (!next_src(s, s->p) || !next_src(s, s->c)) return 0;
        s->frac = 0, s->primed = 1;
    }
    while (s->frac >= 65536) {
        if (!next_src(s, n)) return 0;          /* the position waits for the next source frame */
        s->p[0] = s->c[0], s->p[1] = s->c[1];
        s->c[0] = n[0], s->c[1] = n[1];
        s->frac -= 65536;
    }
    for (k = 0; k < 2; k++) o[k] = (short)(s->p[k] + ((((long)s->c[k] - s->p[k]) * (s->frac >> 8)) >> 8));
    s->frac += s->step;
    return 1;
}

/* the ring: frames until about a second of them (the device's rate) is ready */
static void fill(Slot *s)
{
    unsigned rd = (unsigned)MGET(&s->rd), ahead = (unsigned)rate_dev;
    short o[2];
    while (s->wpos - rd < ahead) {
        int j;
        if (!out_frame(s, o)) break;
        j = (int)(s->wpos & (RING - 1));
        s->ring[2 * j] = o[0];
        s->ring[2 * j + 1] = o[1];
        s->wpos++;
    }
    MSET(&s->wr, (int)s->wpos);
}

static int open_slot(Slot *s, const char *name)
{
    Entry *e = find(name);
    char path[PATH_MAX_M];
    if (!e) return 0;
    path_of(path, e->name);
    memset(s->dec, 0, sizeof s->dec);
    s->e = *e;
    s->looping = e->loop > 0;
    s->eof = 0, s->primed = 0, s->frac = 0, s->src_n = 0, s->src_i = 0, s->cur = 0, s->at = 0, s->wpos = 0;
    s->dec[0] = mp3_open(path);
    if (!s->dec[0]) return 0;
    if (s->looping) {
        s->dec[1] = mp3_open(path);
        if (!s->dec[1] || !mp3_seek(s->dec[1], s->e.start)) {
            close_slot(s);
            return 0;
        }
    }
    s->src_rate = (int)mp3_rate(s->dec[0]);
    s->chans = mp3_channels(s->dec[0]);
    if (s->src_rate != SRC_RATE || s->chans < 1 || s->chans > 2) {
        close_slot(s);
        return 0;
    }
    s->step = ((long)SRC_RATE * 16384L / rate_dev) << 2;     /* Q16 */
    strcpy(s->name, name);
    s->open = 1;
    MSET(&s->rd, 0);
    MSET(&s->wr, 0);
    MSET(&s->quiet, 0);
    MSET(&s->target, 0);
    MSET(&s->on, 1);
    return 1;
}

/* the game's request: a tune starts (a cross-fade), the same tune again goes on, 0 fades out */
static void apply(const char *name)
{
    int i, same = -1, free_i = -1;
    if (!name[0]) {
        for (i = 0; i < SLOTS; i++)
            if (slot[i].open) MSET(&slot[i].target, 0);
        return;
    }
    for (i = 0; i < SLOTS; i++)
        if (slot[i].open && !slot[i].eof && !strcmp(slot[i].name, name)) same = i;
    if (same >= 0) {
        for (i = 0; i < SLOTS; i++)
            if (i != same) MSET(&slot[i].target, 0);
        MSET(&slot[same].target, 1);
        return;
    }
    for (i = 0; i < SLOTS; i++)
        if (!slot[i].open) {
            free_i = i;
            break;
        }
    if (free_i < 0) {                       /* both busy: the one that fades out goes at once */
        for (i = 0; i < SLOTS && free_i < 0; i++)
            if (!MGET(&slot[i].target)) {
                close_slot(&slot[i]);
                free_i = i;
            }
    }
    if (free_i < 0) return;
    if (!open_slot(&slot[free_i], name)) return;      /* no file: what plays goes on */
    for (i = 0; i < SLOTS; i++)
        if (i != free_i) MSET(&slot[i].target, 0);
    MSET(&slot[free_i].target, 1);
}

/* ---- the platform side ---- */
#ifdef MUSIC_SDL
static int SDLCALL pump_thread(void *unused)
{
    (void)unused;
    while (!MGET(&quit)) {
        music_pump();
        SDL_Delay(5);
    }
    return 0;
}
#endif

int music_start(const char *dir, int rate)
{
    int i, n = (int)strlen(dir);
    char path[PATH_MAX_M];
    music_stop();
    if (rate < 8000 || rate > RING || n > FOLDER_MAX) return 0;
    rate_dev = rate;
    strcpy(folder, dir);
    if (n > 0 && dir[n - 1] != '/' && dir[n - 1] != '\\') strcat(folder, "/");
    strcpy(path, folder);
    strcat(path, "music.json");
    if (!load_index(path)) return 0;
    for (i = 0; i < n_index; i++) index_[i].valid = file_ok(&index_[i]);
    for (i = 0; i < SLOTS; i++) {
        memset(&slot[i], 0, sizeof slot[i]);
        cg[i] = 0;
    }
    req_name[0] = 0, req_serial = 0, done_serial = 0;
    ready = 1;
#ifdef MUSIC_SDL
    lock = SDL_CreateMutex();
    if (!lock) return 0;
    MSET(&quit, 0);
    thr = SDL_CreateThread(pump_thread, "music", NULL);
    if (!thr) return 0;
#endif
    return 1;
}

void music_stop(void)
{
    int i;
#ifdef MUSIC_SDL
    if (thr) {
        MSET(&quit, 1);
        SDL_WaitThread(thr, NULL);
        thr = 0;
    }
    if (lock) {
        SDL_DestroyMutex(lock);
        lock = 0;
    }
#endif
    for (i = 0; i < SLOTS; i++)
        if (slot[i].open) close_slot(&slot[i]);
    ready = 0;
    n_index = 0;
}

/* the file of a tune: there, not cut short, an MP3 at SRC_RATE with 1 or 2 channels. Checked at start, never in the game's
 * tune change (the game calls that with the sound locked). */
static int file_ok(const Entry *e)
{
    char path[PATH_MAX_M];
    FILE *f;
    long size, expect;
    Mp3 *m;
    int ok;
    path_of(path, e->name);
    f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END)) {
        fclose(f);
        return 0;
    }
    size = ftell(f);
    fclose(f);
    /* 128 kbit/s: the size of the seconds; a file cut short is no tune */
    expect = e->total / SRC_RATE * BYTES_PER_SEC + (e->total % SRC_RATE) * BYTES_PER_SEC / SRC_RATE;
    if (size <= 0 || size < expect / 100 * 97) return 0;
    m = mp3_open(path);
    if (!m) return 0;
    ok = mp3_rate(m) == SRC_RATE && mp3_channels(m) >= 1 && mp3_channels(m) <= 2;
    mp3_close(m);
    return ok;
}

int music_known(const char *name)
{
    Entry *e;
    if (!ready || !name) return 0;
    e = find(name);
    return e && e->valid;
}

int music_tune(const char *name)
{
    if (!name || !name[0] || !music_known(name)) {
        music_request(0);
        return 0;
    }
    music_request(name);
    return 1;
}

void music_request(const char *name)
{
    lock_on();
    if (name && name[0]) strncpy(req_name, name, NAME_MAX - 1), req_name[NAME_MAX - 1] = 0;
    else req_name[0] = 0;
    req_serial++;
    lock_off();
}

void music_pump(void)
{
    char want[NAME_MAX];
    int i, serial = 0, fresh = 0;
    if (!ready) return;
    lock_on();
    if (req_serial != done_serial) {
        serial = req_serial;
        strcpy(want, req_name);
        fresh = 1;
    }
    lock_off();
    if (fresh) {
        done_serial = serial;
        apply(want);
    }
    for (i = 0; i < SLOTS; i++) {
        Slot *s = &slot[i];
        if (!s->open) continue;
        if (!MGET(&s->target) && MGET(&s->quiet)) {       /* faded out: its decoders go */
            close_slot(s);
            continue;
        }
        if (!s->eof) fill(s);
        if (s->eof && MGET(&s->target)) MSET(&s->target, 0);   /* the tune is over: it fades out */
    }
}

/* the sound callback: mono holds the effects and notes (n frames); out gets n stereo frames with the tunes added */
void music_mix(i16 *out, const i16 *mono, int n, int vol)
{
    int i, k;
    int on[SLOTS], goal[SLOTS], ramp;
    unsigned rd[SLOTS], wr[SLOTS];
    if (vol < 0) vol = 0;
    if (vol > 8) vol = 8;
    ramp = rate_dev > 0 ? FULL / rate_dev : FULL;     /* a second from nothing to the whole tune */
    for (k = 0; k < SLOTS; k++) {
        Slot *s = &slot[k];
        on[k] = MGET(&s->on) != 0;
        goal[k] = MGET(&s->target) ? FULL : 0;
        rd[k] = (unsigned)MGET(&s->rd);
        wr[k] = (unsigned)MGET(&s->wr);
        if (!on[k]) cg[k] = 0;
    }
    for (i = 0; i < n; i++) {
        long al = 0, ar = 0, l, r;
        for (k = 0; k < SLOTS; k++) {
            int g = cg[k];
            if (!on[k]) continue;
            if (g < goal[k]) {
                g += ramp;
                if (g > goal[k]) g = goal[k];
            } else if (g > goal[k]) {
                g -= ramp;
                if (g < goal[k]) g = goal[k];
            }
            cg[k] = g;
            if (g > 0 && rd[k] != wr[k]) {
                int j = (int)(rd[k] & (RING - 1));
                al += ((long)slot[k].ring[2 * j] * (g >> 5)) >> 15;
                ar += ((long)slot[k].ring[2 * j + 1] * (g >> 5)) >> 15;
                rd[k]++;
            }
        }
        l = mono[i] + ((al * vol * MUSIC_GAIN) >> 8);
        r = mono[i] + ((ar * vol * MUSIC_GAIN) >> 8);
        if (l > 32767) l = 32767;
        if (l < -32768) l = -32768;
        if (r > 32767) r = 32767;
        if (r < -32768) r = -32768;
        out[2 * i] = (i16)l;
        out[2 * i + 1] = (i16)r;
    }
    for (k = 0; k < SLOTS; k++) {
        Slot *s = &slot[k];
        if (on[k]) MSET(&s->rd, (int)rd[k]);
        MSET(&s->quiet, goal[k] == 0 && cg[k] == 0);
    }
}
