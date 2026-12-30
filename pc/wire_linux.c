/* The wire on Linux: TCP from the system's sockets; TLS from the system's OpenSSL, opened with dlopen at the first use (libssl.so.3,
 * or libssl.so.1.1) with the functions it needs and no others. The relay's certificate is checked against the system's store and
 * its name against the address (SSL_set1_host); a check that fails ends the line. When there is no OpenSSL the line is not opened:
 * the reason is "no safe line" and the game goes on alone. ws:// is for 127.0.0.1 only (wire_url_parse says so; the tests use it).
 * Every socket is non-blocking and every wait is a poll of a short slice that looks at wire_closing(), so wire_close is quick.
 * The WebSocket framing is in wire_ws.c. SIGPIPE is blocked in this thread only: a write to a line that is gone raises it here.
 * C89, built by pc/build.py wire (and by the wire tests on Linux). */
#define _POSIX_C_SOURCE 200112L
#include <stdio.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <dlfcn.h>
#include <poll.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <pthread.h>
#include <time.h>
#include "wire_int.h"
#include "wire_ws.h"

#define LINE_IDLE_MS 30000              /* nothing at all from the relay for this long: the line is lost */
#define HANDSHAKE_MS 10000              /* the TCP connect, the TLS handshake and the upgrade, each in turn, share this */
#define SLICE_MS 20                     /* the longest a wait sleeps before it looks at wire_closing() again */

/* the OpenSSL constants used (the same numbers in 1.1 and 3.x) */
#define SSL_VERIFY_PEER_FLAG 1
#define SSL_CTRL_SET_TLSEXT_HOSTNAME 55
#define TLSEXT_NAMETYPE_HOST_NAME 0
#define TLS1_2_VERSION 0x0303
#define SSL_CTRL_SET_MIN_PROTO_VERSION 123      /* what SSL_CTX_set_min_proto_version does; that name is a macro in OpenSSL 3 */
#define SSL_ERROR_SSL_CODE 1
#define SSL_ERROR_WANT_READ_CODE 2
#define SSL_ERROR_WANT_WRITE_CODE 3
#define SSL_ERROR_SYSCALL_CODE 5
#define SSL_ERROR_ZERO_RETURN_CODE 6
#define X509_V_OK_CODE 0

typedef void *(*fn_method_t)(void);
typedef void *(*fn_ctx_new_t)(void *);
typedef void (*fn_ctx_free_t)(void *);
typedef void (*fn_ctx_verify_t)(void *, int, void *);
typedef int (*fn_ctx_paths_t)(void *);
typedef long (*fn_ctx_ctrl_t)(void *, int, long, void *);
typedef void *(*fn_new_t)(void *);
typedef void (*fn_free_t)(void *);
typedef int (*fn_setfd_t)(void *, int);
typedef long (*fn_ctrl_t)(void *, int, long, void *);
typedef int (*fn_sethost_t)(void *, const char *);
typedef int (*fn_connect_ssl_t)(void *);
typedef int (*fn_read_t)(void *, void *, int);
typedef int (*fn_write_t)(void *, const void *, int);
typedef int (*fn_geterr_t)(const void *, int);
typedef long (*fn_verify_result_t)(const void *);

static fn_method_t p_method;
static fn_ctx_new_t p_ctx_new;
static fn_ctx_free_t p_ctx_free;
static fn_ctx_verify_t p_ctx_verify;
static fn_ctx_paths_t p_ctx_paths;
static fn_ctx_ctrl_t p_ctx_ctrl;
static fn_new_t p_ssl_new;
static fn_free_t p_ssl_free;
static fn_setfd_t p_set_fd;
static fn_ctrl_t p_ctrl;
static fn_sethost_t p_set1_host;
static fn_connect_ssl_t p_ssl_connect;
static fn_read_t p_ssl_read;
static fn_write_t p_ssl_write;
static fn_geterr_t p_get_error;
static fn_verify_result_t p_verify_result;

static int ssl_loaded = 0;              /* 0: not tried yet; 1: all there; -1: not there */

/* a function from the library: through a union, so that no object pointer is cast to a function pointer directly */
#define LOAD_SSL(var, type, name) do { union { void *p; type f; } u; u.p = dlsym(lib, name); var = u.f; if (!u.p) ok = 0; } while (0)

static int load_ssl(void) {
    void *lib;
    int ok = 1;
    if (ssl_loaded) return ssl_loaded > 0;
    lib = dlopen("libssl.so.3", RTLD_NOW | RTLD_LOCAL);
    if (!lib) lib = dlopen("libssl.so.1.1", RTLD_NOW | RTLD_LOCAL);
    if (!lib) {
        ssl_loaded = -1;
        return 0;
    }
    LOAD_SSL(p_method, fn_method_t, "TLS_client_method");
    LOAD_SSL(p_ctx_new, fn_ctx_new_t, "SSL_CTX_new");
    LOAD_SSL(p_ctx_free, fn_ctx_free_t, "SSL_CTX_free");
    LOAD_SSL(p_ctx_verify, fn_ctx_verify_t, "SSL_CTX_set_verify");
    LOAD_SSL(p_ctx_paths, fn_ctx_paths_t, "SSL_CTX_set_default_verify_paths");
    LOAD_SSL(p_ctx_ctrl, fn_ctx_ctrl_t, "SSL_CTX_ctrl");
    LOAD_SSL(p_ssl_new, fn_new_t, "SSL_new");
    LOAD_SSL(p_ssl_free, fn_free_t, "SSL_free");
    LOAD_SSL(p_set_fd, fn_setfd_t, "SSL_set_fd");
    LOAD_SSL(p_ctrl, fn_ctrl_t, "SSL_ctrl");
    LOAD_SSL(p_set1_host, fn_sethost_t, "SSL_set1_host");
    LOAD_SSL(p_ssl_connect, fn_connect_ssl_t, "SSL_connect");
    LOAD_SSL(p_ssl_read, fn_read_t, "SSL_read");
    LOAD_SSL(p_ssl_write, fn_write_t, "SSL_write");
    LOAD_SSL(p_get_error, fn_geterr_t, "SSL_get_error");
    LOAD_SSL(p_verify_result, fn_verify_result_t, "SSL_get_verify_result");
    if (!ok) {
        ssl_loaded = -1;
        return 0;
    }
    ssl_loaded = 1;
    return 1;
}

/* the line's socket, for wire_backend_abort: guarded by the wire lock; -1 when there is none */
static int sock_fd = -1;

/* buffers of the line: one line at a time (wire_open refuses while the last thread runs), so they are static */
static nox_u8 rxbuf[8192];
static nox_u8 outmsg[WIRE_MESSAGE_MAX];     /* the message being sent */
static nox_u8 inmsg[WIRE_MESSAGE_MAX];      /* the message being read: a fragmented one waits here between frames, so not outmsg */
static nox_u8 txbuf[WIRE_MESSAGE_MAX + 16];
static nox_u8 pong_payload[125];

struct link {
    int fd;
    void *ctx;                          /* the SSL_CTX, 0 for ws:// */
    void *ssl;                          /* the SSL, 0 for ws:// */
};

static void say(char *why, size_t cap, const char *text) {
    strncpy(why, text, cap - 1);
    why[cap - 1] = 0;
}

static wire_u32 mono_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (wire_u32)((unsigned long)t.tv_sec * 1000ul + (unsigned long)t.tv_nsec / 1000000ul);
}

/* 1 while the line may go on: not closing, and the deadline has not passed */
static int may_go_on(wire_u32 deadline) {
    if (wire_closing()) return 0;
    return mono_ms() < deadline;
}

/* sleeps on the socket for one slice; ev is POLLIN or POLLOUT */
static void wait_slice(int fd, short ev) {
    struct pollfd p;
    p.fd = fd;
    p.events = ev;
    p.revents = 0;
    poll(&p, 1, SLICE_MS);
}

/* ---- the TCP connection ---- */
static int wait_connect(int fd, wire_u32 deadline) {
    int err = 0;
    socklen_t len = sizeof err;
    while (may_go_on(deadline)) {
        struct pollfd p;
        p.fd = fd;
        p.events = POLLOUT;
        p.revents = 0;
        if (poll(&p, 1, SLICE_MS) > 0) {
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) != 0) return 0;
            return err == 0;
        }
    }
    return 0;
}

static int tcp_open(const struct wire_url *u, int *fd_out, char *why, size_t cap) {
    struct addrinfo hints, *res = 0, *a;
    char port[8];
    int fd = -1;
    wire_u32 deadline = mono_ms() + HANDSHAKE_MS;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    sprintf(port, "%d", u->port);
    if (getaddrinfo(u->host, port, &hints, &res) != 0 || !res) {
        say(why, cap, "The relay's address could not be looked up");
        return 0;
    }
    for (a = res; a && fd < 0 && may_go_on(deadline); a = a->ai_next) {
        int f = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        int flags, rc;
        if (f < 0) continue;
        flags = fcntl(f, F_GETFL, 0);
        fcntl(f, F_SETFL, flags | O_NONBLOCK);
        rc = connect(f, a->ai_addr, a->ai_addrlen);
        if (rc == 0 || (rc != 0 && errno == EINPROGRESS && wait_connect(f, deadline))) {
            int one = 1;
            setsockopt(f, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);   /* the orders are small: do not wait for more */
            fd = f;
        } else {
            close(f);
        }
    }
    freeaddrinfo(res);
    if (fd < 0) {
        say(why, cap, wire_closing() ? "" : "The relay could not be reached");
        return 0;
    }
    *fd_out = fd;
    return 1;
}

/* ---- reading and writing: a count, 0 for "wait for the socket" (ev says which), -1 for a line that is gone ---- */
static int link_read(struct link *l, nox_u8 *p, int cap, short *ev) {
    int r, e;
    if (!l->ssl) {
        r = (int)recv(l->fd, p, cap, 0);
        if (r > 0) return r;
        if (r == 0) return -1;
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
            *ev = POLLIN;
            return 0;
        }
        return -1;
    }
    r = p_ssl_read(l->ssl, p, cap);
    if (r > 0) return r;
    e = p_get_error(l->ssl, r);
    if (e == SSL_ERROR_WANT_READ_CODE) {
        *ev = POLLIN;
        return 0;
    }
    if (e == SSL_ERROR_WANT_WRITE_CODE) {
        *ev = POLLOUT;
        return 0;
    }
    return -1;      /* close, or an error: the line is gone (a TLS close is never the same as a close of the relay's, both end it) */
}

static int link_write(struct link *l, const nox_u8 *p, int n, short *ev) {
    int r, e;
    if (!l->ssl) {
        r = (int)send(l->fd, p, n, 0);      /* SIGPIPE is blocked in this thread: a closed line gives an error here */
        if (r > 0) return r;
        if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
            *ev = POLLOUT;
            return 0;
        }
        return -1;
    }
    /* the same pointer and length again after a wait: OpenSSL needs that, partial writes are not on */
    r = p_ssl_write(l->ssl, p, n);
    if (r > 0) return r;
    e = p_get_error(l->ssl, r);
    if (e == SSL_ERROR_WANT_WRITE_CODE) {
        *ev = POLLOUT;
        return 0;
    }
    if (e == SSL_ERROR_WANT_READ_CODE) {
        *ev = POLLIN;
        return 0;
    }
    return -1;
}

/* ---- TLS: the certificate and the name are checked by the system's OpenSSL; nothing here turns a check off ---- */
static int tls_open(struct link *l, const struct wire_url *u, char *why, size_t cap) {
    wire_u32 deadline = mono_ms() + HANDSHAKE_MS;
    int r, e;
    l->ctx = p_ctx_new(p_method());
    if (!l->ctx) {
        say(why, cap, "The TLS could not start");
        return 0;
    }
    if (p_ctx_ctrl(l->ctx, SSL_CTRL_SET_MIN_PROTO_VERSION, TLS1_2_VERSION, 0) != 1) {
        say(why, cap, "The TLS could not start");
        return 0;
    }
    p_ctx_verify(l->ctx, SSL_VERIFY_PEER_FLAG, 0);
    p_ctx_paths(l->ctx);                /* the system's store (SSL_CERT_FILE and the usual places) */
    l->ssl = p_ssl_new(l->ctx);
    if (!l->ssl || p_set_fd(l->ssl, l->fd) != 1) {
        say(why, cap, "The TLS could not start");
        return 0;
    }
    p_ctrl(l->ssl, SSL_CTRL_SET_TLSEXT_HOSTNAME, TLSEXT_NAMETYPE_HOST_NAME, (void *)u->host);
    if (p_set1_host(l->ssl, u->host) != 1) {
        say(why, cap, "The TLS could not check the relay's name");
        return 0;
    }
    for (;;) {
        r = p_ssl_connect(l->ssl);
        if (r == 1) break;
        e = p_get_error(l->ssl, r);
        if (e != SSL_ERROR_WANT_READ_CODE && e != SSL_ERROR_WANT_WRITE_CODE) {
            say(why, cap, wire_closing() ? "" : "The relay's certificate could not be checked");
            return 0;
        }
        if (!may_go_on(deadline)) {
            say(why, cap, wire_closing() ? "" : "The TLS handshake took too long");
            return 0;
        }
        wait_slice(l->fd, e == SSL_ERROR_WANT_READ_CODE ? POLLIN : POLLOUT);
    }
    /* SSL_connect fails on a bad certificate already; this is the second check, on the result, as the system reports it */
    if (p_verify_result(l->ssl) != X509_V_OK_CODE) {
        say(why, cap, "The relay's certificate is not trusted, or it is for another name");
        return 0;
    }
    return 1;
}

/* ---- the upgrade: the request, then the answer (its head is checked by wire_ws.c) ---- */
static int send_all(struct link *l, const nox_u8 *p, wire_u32 n, wire_u32 deadline) {
    wire_u32 at = 0;
    while (at < n) {
        short ev = POLLOUT;
        int r;
        if (!may_go_on(deadline)) return 0;
        r = link_write(l, p + at, (int)(n - at), &ev);
        if (r < 0) return 0;
        if (r > 0) at += (wire_u32)r;
        else wait_slice(l->fd, ev);
    }
    return 1;
}

static int upgrade(struct link *l, const struct wire_url *u, char *key, char *why, size_t cap, wire_u32 *have) {
    wire_u32 deadline = mono_ms() + HANDSHAKE_MS;
    nox_u8 rnd[16];
    char req[1024];
    wire_u32 req_len, n = 0, used = 0;
    if (!wire_random(rnd, 16)) {
        say(why, cap, "No random numbers for the line");
        return 0;
    }
    ws_key(rnd, key);
    req_len = ws_request(req, sizeof req, u->host, u->port, u->tls, u->path, key);
    if (!req_len) {
        say(why, cap, "The request to the relay is too long");
        return 0;
    }
    if (!send_all(l, (const nox_u8 *)req, req_len, deadline)) {
        say(why, cap, wire_closing() ? "" : "The relay did not take the request");
        return 0;
    }
    for (;;) {
        short ev = POLLIN;
        int r, k;
        if (n >= sizeof rxbuf) {
            say(why, cap, "The relay's answer is too long");
            return 0;
        }
        if (!may_go_on(deadline)) {
            say(why, cap, wire_closing() ? "" : "The relay did not answer the upgrade in time");
            return 0;
        }
        r = link_read(l, rxbuf + n, (int)(sizeof rxbuf - n), &ev);
        if (r < 0) {
            say(why, cap, "The relay closed the line before the upgrade");
            return 0;
        }
        if (r == 0) {
            wait_slice(l->fd, ev);
            continue;
        }
        n += (wire_u32)r;
        k = ws_answer((const char *)rxbuf, n, key, &used, why, (wire_u32)cap);
        if (k < 0) return 0;
        if (k == 1) break;
    }
    /* the frames that came in the same read stay in rxbuf, from used on: they are read first */
    memmove(rxbuf, rxbuf + used, n - used);
    *have = n - used;
    return 1;
}

/* ---- the line: frames in and out until the line ends. Returns 1 when it was closed from our side (no reason), 0 with why when
 *      the line was lost. ---- */
static int line_run(struct link *l, wire_u32 have, char *why, size_t cap) {
    struct ws_in w;
    wire_u32 tx_len = 0, tx_pos = 0, rx_pos = 0, rx_len = have, last_rx = mono_ms();
    int pong_pending = 0, pong_len = 0;
    nox_u8 mask[4];
    ws_in_start(&w, inmsg, WIRE_MESSAGE_MAX);
    for (;;) {
        short want = POLLIN;
        int busy = 0;
        if (wire_closing()) return 1;
        if (mono_ms() - last_rx > LINE_IDLE_MS) {
            say(why, cap, "The relay sent nothing for 30 s");
            return 0;
        }
        /* out: one frame at a time; a pong (for a ping of the relay) goes before the next message */
        for (;;) {
            short ev = POLLOUT;
            int r;
            if (tx_pos == tx_len) {
                wire_u32 n = 0;
                if (pong_pending) {
                    if (!wire_random(mask, 4)) { say(why, cap, "No random numbers for the line"); return 0; }
                    tx_len = ws_frame(txbuf, WS_OP_PONG, pong_payload, (wire_u32)pong_len, mask);
                    pong_pending = 0;
                } else if (wire_next_out(outmsg, &n)) {
                    if (!wire_random(mask, 4)) { say(why, cap, "No random numbers for the line"); return 0; }
                    tx_len = ws_frame(txbuf, WS_OP_BINARY, outmsg, n, mask);
                } else {
                    break;
                }
                tx_pos = 0;
            }
            r = link_write(l, txbuf + tx_pos, (int)(tx_len - tx_pos), &ev);
            if (r < 0) {
                say(why, cap, "The line was lost while sending");
                return 0;
            }
            if (r == 0) {
                want |= ev;
                busy = 1;
                break;
            }
            tx_pos += (wire_u32)r;
        }
        /* in: every frame the bytes hold, then read again until the socket has no more (TLS keeps some inside) */
        for (;;) {
            wire_u32 used = 0;
            enum ws_event e;
            if (rx_pos == rx_len) {
                short ev = POLLIN;
                int r = link_read(l, rxbuf, (int)sizeof rxbuf, &ev);
                if (r < 0) {
                    say(why, cap, "The relay closed the line");
                    return 0;
                }
                if (r == 0) {
                    want |= ev;
                    break;
                }
                rx_pos = 0;
                rx_len = (wire_u32)r;
                last_rx = mono_ms();
            }
            e = ws_in_push(&w, rxbuf + rx_pos, rx_len - rx_pos, &used);
            rx_pos += used;
            if (e == WS_MORE) continue;
            if (e == WS_MESSAGE) {
                /* the game takes its messages slowly: wait for room, the line stays alive meanwhile */
                while (!wire_put_in(w.msg, w.len)) {
                    if (wire_closing()) return 1;
                    wire_sleep_ms(5);
                    last_rx = mono_ms();
                }
            } else if (e == WS_PING) {
                pong_len = (int)w.ctl_len;
                memcpy(pong_payload, w.ctl, w.ctl_len);
                pong_pending = 1;
            } else if (e == WS_PONG) {
                /* nothing to do: the relay answers our pings with a message of its own */
            } else if (e == WS_CLOSE) {
                say(why, cap, "The relay closed the line");
                return 0;
            } else {
                say(why, cap, w.err);
                return 0;
            }
        }
        /* sleep until the socket has something to read or room to write, or a slice passes (wire_closing is looked at then) */
        {
            struct pollfd p;
            p.fd = l->fd;
            p.events = (short)(POLLIN | ((busy || (want & POLLOUT)) ? POLLOUT : 0));
            p.revents = 0;
            poll(&p, 1, SLICE_MS);
        }
    }
}

/* ---- the platform's entry points ---- */
void wire_backend_run(const struct wire_url *u) {
    struct link l;
    char why[WIRE_REASON_MAX];
    char key[WS_KEY_LEN + 1];
    wire_u32 have = 0;
    int ok = 0, fd = -1;
    sigset_t set;
    why[0] = 0;
    /* SIGPIPE: a write to a line that is gone must give an error, not end the program; only this thread is changed */
    sigemptyset(&set);
    sigaddset(&set, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &set, 0);
    l.fd = -1;
    l.ctx = 0;
    l.ssl = 0;
    if (u->tls && !load_ssl()) {
        wire_set_state(WIRE_LOST, "no safe line: this system has no OpenSSL to check the relay's certificate");
        return;
    }
    if (!tcp_open(u, &fd, why, sizeof why)) {
        if (why[0]) wire_set_state(WIRE_LOST, why);
        return;
    }
    l.fd = fd;
    wire_lock();
    sock_fd = fd;
    wire_unlock();
    if (wire_closing()) {
        ok = 1;
    } else if (u->tls && !tls_open(&l, u, why, sizeof why)) {
        ok = 0;
    } else if (!upgrade(&l, u, key, why, sizeof why, &have)) {
        ok = 0;
    } else {
        ok = 1;
    }
    if (ok && !wire_closing()) {
        wire_set_state(WIRE_OPEN, "");
        ok = line_run(&l, have, why, sizeof why);
        if (!ok && why[0] && !wire_closing()) wire_set_state(WIRE_LOST, why);
    } else if (!ok && why[0] && !wire_closing()) {
        wire_set_state(WIRE_LOST, why);
    }
    /* the line ends: the socket is taken out of sock_fd first, so the abort never shuts down a number that is closed */
    wire_lock();
    sock_fd = -1;
    wire_unlock();
    if (l.ssl) p_ssl_free(l.ssl);
    if (l.ctx) p_ctx_free(l.ctx);
    if (l.fd >= 0) close(l.fd);
}

/* wire_close: the socket is shut down at once; the thread sees it at its next slice */
void wire_backend_abort(void) {
    wire_lock();
    if (sock_fd >= 0) shutdown(sock_fd, SHUT_RDWR);
    wire_unlock();
}

/* random bytes for the masks and the key: /dev/urandom, read in full or not at all */
int wire_random(nox_u8 *p, wire_u32 n) {
    int fd;
    wire_u32 got = 0;
    fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return 0;
    while (got < n) {
        ssize_t r = read(fd, p + got, n - got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        got += (wire_u32)r;
    }
    close(fd);
    return got == n;
}
