/* The wire's queues, state and thread: the same on Windows and Linux. The systems' parts are in wire_win.c and wire_linux.c.
 * The game calls wire_send, wire_take and wire_state from its own thread; the line runs in a thread of its own, so a slow relay
 * or a bad line never holds up a picture. C89. See wire.h for the contract. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200112L     /* clock_gettime, nanosleep, pthreads under -std=c89 */
#endif
#include <string.h>
#include "wire_int.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <time.h>
#endif

/* a ring of bytes: messages are kept with their 2-byte length, low byte first */
struct ring {
    nox_u8 *buf;
    wire_u32 cap, head, used;
};

static nox_u8 out_mem[WIRE_QUEUE_MAX];
static nox_u8 in_mem[WIRE_INQ_MAX];
static struct ring out_q = { out_mem, WIRE_QUEUE_MAX, 0, 0 };
static struct ring in_q = { in_mem, WIRE_INQ_MAX, 0, 0 };

static int state = WIRE_NONE;
static int closing = 0;
static int running = 0;                 /* the thread has not ended yet */
static char reason[WIRE_REASON_MAX];
static struct wire_url cur_url;

#ifdef _WIN32
static CRITICAL_SECTION lock_cs;
static int lock_ready = 0;
static HANDLE thread_h = 0;
#else
static pthread_mutex_t lock_m = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread_h;
static int thread_made = 0;
#endif

/* Wake-ups, so that nobody polls: the thread waits for work to send (wake_out), the game waits for a message or a change of state
 * (wake_in). Windows: auto-reset events. Linux: a flag under the lock with a condition, so no signal is lost. */
#ifdef _WIN32
static HANDLE ev_out = 0, ev_in = 0;
#else
static pthread_cond_t cv_out = PTHREAD_COND_INITIALIZER;
static pthread_cond_t cv_in = PTHREAD_COND_INITIALIZER;
static int wake_out = 0, wake_in = 0;
#endif

static void raise_out(void) {
#ifdef _WIN32
    if (ev_out) SetEvent(ev_out);
#else
    wake_out = 1;
    pthread_cond_broadcast(&cv_out);
#endif
}

static void raise_in(void) {
#ifdef _WIN32
    if (ev_in) SetEvent(ev_in);
#else
    wake_in = 1;
    pthread_cond_broadcast(&cv_in);
#endif
}

/* waits until the flag is raised (and takes it) or ms have passed */
static void wait_wake(int which, wire_u32 ms) {
#ifdef _WIN32
    HANDLE ev = which ? ev_in : ev_out;
    if (ev) WaitForSingleObject(ev, ms);
    else Sleep(ms);                 /* no line has been opened yet: nothing wakes it, and a wait is still a wait */
#else
    struct timespec until;
    int *flag = which ? &wake_in : &wake_out;
    pthread_cond_t *cv = which ? &cv_in : &cv_out;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += (time_t)(ms / 1000);
    until.tv_nsec += (long)(ms % 1000) * 1000000L;
    if (until.tv_nsec >= 1000000000L) {
        until.tv_sec += 1;
        until.tv_nsec -= 1000000000L;
    }
    pthread_mutex_lock(&lock_m);
    while (!*flag) {
        if (pthread_cond_timedwait(cv, &lock_m, &until) != 0) break;
    }
    *flag = 0;
    pthread_mutex_unlock(&lock_m);
#endif
}

void wire_lock(void) {
#ifdef _WIN32
    EnterCriticalSection(&lock_cs);
#else
    pthread_mutex_lock(&lock_m);
#endif
}

void wire_unlock(void) {
#ifdef _WIN32
    LeaveCriticalSection(&lock_cs);
#else
    pthread_mutex_unlock(&lock_m);
#endif
}

void wire_wait(wire_u32 ms) {
    wait_wake(1, ms);
}

void wire_wait_out(wire_u32 ms) {
    wait_wake(0, ms);
}

void wire_sleep_ms(wire_u32 ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec t;
    t.tv_sec = (time_t)(ms / 1000);
    t.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&t, 0);
#endif
}

/* ---- the rings ---- */
static void ring_put(struct ring *r, const nox_u8 *p, wire_u32 n) {
    wire_u32 i, at;
    for (i = 0; i < n; i++) {
        at = (r->head + r->used + i) % r->cap;
        r->buf[at] = p[i];
    }
    r->used += n;
}

static void ring_get(struct ring *r, nox_u8 *p, wire_u32 n) {
    wire_u32 i;
    for (i = 0; i < n; i++) p[i] = r->buf[(r->head + i) % r->cap];
    r->head = (r->head + n) % r->cap;
    r->used -= n;
}

static wire_u32 ring_peek_len(const struct ring *r) {
    return (wire_u32)r->buf[r->head] | ((wire_u32)r->buf[(r->head + 1) % r->cap] << 8);
}

static void ring_drop(struct ring *r, wire_u32 n) {
    r->head = (r->head + n) % r->cap;
    r->used -= n;
}

/* ---- the URL: ws:// only to 127.0.0.1 (the tests), wss:// to any host ---- */
static int host_char(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

int wire_url_parse(const char *url, struct wire_url *u) {
    const char *p = url;
    wire_u32 n = 0;
    long port = 0;
    memset(u, 0, sizeof *u);
    if (strncmp(p, "wss://", 6) == 0) {
        u->tls = 1;
        u->port = 443;
        p += 6;
    } else if (strncmp(p, "ws://", 5) == 0) {
        u->tls = 0;
        u->port = 80;
        p += 5;
    } else {
        return 0;
    }
    while (*p && *p != ':' && *p != '/') {
        if (!host_char(*p) || n >= sizeof u->host - 1) return 0;
        u->host[n++] = *p++;
    }
    u->host[n] = 0;
    if (n == 0) return 0;
    if (*p == ':') {
        p++;
        if (*p < '0' || *p > '9') return 0;
        while (*p >= '0' && *p <= '9') {
            port = port * 10 + (*p - '0');
            if (port > 65535) return 0;
            p++;
        }
        if (port == 0) return 0;
        u->port = (int)port;
    }
    n = 0;
    if (*p == 0) {
        u->path[0] = '/';
        u->path[1] = 0;
    } else {
        while (*p) {
            if (*p <= ' ' || *p > '~' || n >= sizeof u->path - 1) return 0;     /* no spaces, no control bytes */
            u->path[n++] = *p++;
        }
        u->path[n] = 0;
        if (u->path[0] != '/') return 0;
    }
    if (!u->tls && strcmp(u->host, "127.0.0.1") != 0) return 0;     /* plain ws:// is for the tests on this machine only */
    return 1;
}

/* ---- the state ---- */
void wire_set_state(int st, const char *why) {
    wire_lock();
    state = st;
    strncpy(reason, why ? why : "", WIRE_REASON_MAX - 1);
    reason[WIRE_REASON_MAX - 1] = 0;
    raise_in();
    wire_unlock();
}

int wire_closing(void) {
    int c;
    wire_lock();
    c = closing;
    wire_unlock();
    return c;
}

int wire_state(void) {
    int st;
    wire_lock();
    st = state;
    wire_unlock();
    return st;
}

const char *wire_reason(void) {
    return reason;
}

/* ---- the queues, for the backends ---- */
int wire_next_out(nox_u8 *buf, wire_u32 *n) {
    wire_u32 len;
    int got = 0;
    wire_lock();
    if (out_q.used >= 2) {
        len = ring_peek_len(&out_q);
        ring_drop(&out_q, 2);
        ring_get(&out_q, buf, len);
        *n = len;
        got = 1;
    }
    wire_unlock();
    return got;
}

int wire_put_in(const nox_u8 *p, wire_u32 n) {
    nox_u8 head[2];
    int kept = 0;
    if (n == 0) return 1;                   /* an empty message carries nothing: dropped here, so wire_take never shows it as "none" */
    wire_lock();
    if (in_q.used + n + 2 <= in_q.cap) {
        head[0] = (nox_u8)(n & 0xFF);
        head[1] = (nox_u8)(n >> 8);
        ring_put(&in_q, head, 2);
        ring_put(&in_q, p, n);
        raise_in();
        kept = 1;
    }
    wire_unlock();
    return kept;
}

/* ---- the game's side ---- */
int wire_send(const nox_u8 *p, nox_u16 n) {
    nox_u8 head[2];
    int ok = 0;
    if (n == 0 || n > WIRE_MESSAGE_MAX) return 0;     /* a message has at least its head byte; WinHTTP refuses an empty one */
    wire_lock();
    if (state == WIRE_OPEN && out_q.used + n + 2 <= out_q.cap) {
        head[0] = (nox_u8)(n & 0xFF);
        head[1] = (nox_u8)(n >> 8);
        ring_put(&out_q, head, 2);
        ring_put(&out_q, p, n);
        raise_out();
        ok = 1;
    }
    wire_unlock();
    return ok;
}

nox_u16 wire_take(nox_u8 *buf, nox_u16 most) {
    wire_u32 len;
    nox_u16 got = 0;
    wire_lock();
    if (in_q.used >= 2) {
        len = ring_peek_len(&in_q);
        if (len <= most) {
            ring_drop(&in_q, 2);
            ring_get(&in_q, buf, len);
            got = (nox_u16)len;
        }
    }
    wire_unlock();
    return got;
}

/* ---- the thread ---- */
#ifdef _WIN32
static DWORD WINAPI thread_main(LPVOID arg) {
    (void)arg;
    wire_backend_run(&cur_url);
    wire_lock();
    running = 0;
    wire_unlock();
    return 0;
}
#else
static void *thread_main(void *arg) {
    (void)arg;
    wire_backend_run(&cur_url);
    wire_lock();
    running = 0;
    wire_unlock();
    return 0;
}
#endif

/* 1 while the thread of the last line has not ended (a DNS lookup can take 30 s and wire_close does not wait for it longer than 3 s) */
static int still_running(void) {
    int r;
    wire_lock();
    r = running;
    wire_unlock();
    return r;
}

int wire_open(const char *url) {
    struct wire_url u;
    int st;
#ifdef _WIN32
    if (!lock_ready) {
        InitializeCriticalSection(&lock_cs);
        lock_ready = 1;
    }
#endif
    st = wire_state();
    if (st == WIRE_OPENING || st == WIRE_OPEN) return 0;     /* one line at a time */
    /* the old thread still uses the queues and the URL: a new line must wait for it to end */
    if (still_running()) {
        wire_set_state(WIRE_NONE, "The last line is still closing; try again in a moment");
        return 0;
    }
    if (!wire_url_parse(url, &u)) {
        wire_set_state(WIRE_NONE, "The address is not a wire address (ws:// only to 127.0.0.1)");
        return 0;
    }
    wire_lock();
    out_q.head = out_q.used = 0;
    in_q.head = in_q.used = 0;
    closing = 0;
    running = 1;
    cur_url = u;
    wire_unlock();
#ifdef _WIN32
    if (!ev_out) ev_out = CreateEvent(0, FALSE, FALSE, 0);
    if (!ev_in) ev_in = CreateEvent(0, FALSE, FALSE, 0);
    if (!ev_out || !ev_in) return 0;
#endif
    wire_set_state(WIRE_OPENING, "");
#ifdef _WIN32
    thread_h = CreateThread(0, 256 * 1024, thread_main, 0, 0, 0);
    if (!thread_h) {
        wire_set_state(WIRE_LOST, "The thread for the line could not start");
        wire_lock();
        running = 0;
        wire_unlock();
        return 0;
    }
#else
    if (pthread_create(&thread_h, 0, thread_main, 0) != 0) {
        wire_set_state(WIRE_LOST, "The thread for the line could not start");
        wire_lock();
        running = 0;
        wire_unlock();
        return 0;
    }
    thread_made = 1;
#endif
    return 1;
}

void wire_close(void) {
    wire_u32 waited = 0;
    int was_running;
    wire_lock();
    closing = 1;
    was_running = running;
    raise_out();
    raise_in();
    wire_unlock();
    if (was_running) wire_backend_abort();      /* unblocks the thread's wait; it then ends by itself */
    /* the thread ends at once when it is unblocked; a line that is stuck is given three seconds, then let go */
    while (still_running() && waited < 3000) {
        wire_sleep_ms(5);
        waited += 5;
    }
#ifdef _WIN32
    if (thread_h) {
        CloseHandle(thread_h);
        thread_h = 0;
    }
#else
    if (thread_made) {
        if (still_running()) pthread_detach(thread_h);
        else pthread_join(thread_h, 0);
        thread_made = 0;
    }
#endif
    wire_lock();
    out_q.head = out_q.used = 0;
    in_q.head = in_q.used = 0;
    wire_unlock();
    wire_set_state(WIRE_NONE, "");
}
