/* The wire on Windows: a WebSocket over TLS from the system's own WinHTTP (Windows 8 and later). WinHTTP checks the certificate and
 * the name itself; nothing here switches that off. The library is loaded with LoadLibrary at the first use, so the game still starts
 * where it is missing. Two threads per line: the sending loop (the one wire_backend_run runs in) and a receiver, because WinHttpWebSocketReceive
 * waits and the orders must go out meanwhile. C89; built by pc/build.py for Windows (clang and mingw-w64) and by the wire tests. */
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <string.h>
#include "wire_int.h"

typedef HINTERNET (WINAPI *fn_open_t)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD);
typedef HINTERNET (WINAPI *fn_connect_t)(HINTERNET, LPCWSTR, INTERNET_PORT, DWORD);
typedef HINTERNET (WINAPI *fn_openreq_t)(HINTERNET, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR *, DWORD);
typedef BOOL (WINAPI *fn_setopt_t)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI *fn_sendreq_t)(HINTERNET, LPCWSTR, DWORD, LPVOID, DWORD, DWORD, DWORD_PTR);
typedef BOOL (WINAPI *fn_recvresp_t)(HINTERNET, LPVOID);
typedef HINTERNET (WINAPI *fn_upgrade_t)(HINTERNET, DWORD_PTR);
typedef DWORD (WINAPI *fn_wsend_t)(HINTERNET, WINHTTP_WEB_SOCKET_BUFFER_TYPE, PVOID, DWORD);
typedef DWORD (WINAPI *fn_wrecv_t)(HINTERNET, PVOID, DWORD, DWORD *, WINHTTP_WEB_SOCKET_BUFFER_TYPE *);
typedef DWORD (WINAPI *fn_wclose_t)(HINTERNET, USHORT, PVOID, DWORD);
typedef BOOL (WINAPI *fn_closeh_t)(HINTERNET);
typedef BOOL (WINAPI *fn_timeouts_t)(HINTERNET, int, int, int, int);

static fn_open_t p_open;
static fn_connect_t p_connect;
static fn_openreq_t p_openreq;
static fn_setopt_t p_setopt;
static fn_sendreq_t p_sendreq;
static fn_recvresp_t p_recvresp;
static fn_upgrade_t p_upgrade;
static fn_wsend_t p_wsend;
static fn_wrecv_t p_wrecv;
static fn_wclose_t p_wclose;
static fn_closeh_t p_closeh;
static fn_timeouts_t p_timeouts;

/* a function from the library: through a union, so that no function pointer is cast to another type */
#define LOAD_FN(var, type, name) do { union { FARPROC f; type t; } u; u.f = GetProcAddress(m, name); var = u.t; } while (0)

static int loaded = 0;                  /* 0: not tried yet; 1: all there; -1: not there */

/* the handles of the line in use: guarded by the wire lock; whoever takes one from here closes it */
static HINTERNET live_sess = 0, live_conn = 0, live_req = 0, live_ws = 0;

static int load_winhttp(void) {
    HMODULE m;
    if (loaded) return loaded > 0;
    m = LoadLibraryA("winhttp.dll");
    if (!m) {
        loaded = -1;
        return 0;
    }
    LOAD_FN(p_open, fn_open_t, "WinHttpOpen");
    LOAD_FN(p_connect, fn_connect_t, "WinHttpConnect");
    LOAD_FN(p_openreq, fn_openreq_t, "WinHttpOpenRequest");
    LOAD_FN(p_setopt, fn_setopt_t, "WinHttpSetOption");
    LOAD_FN(p_sendreq, fn_sendreq_t, "WinHttpSendRequest");
    LOAD_FN(p_recvresp, fn_recvresp_t, "WinHttpReceiveResponse");
    LOAD_FN(p_upgrade, fn_upgrade_t, "WinHttpWebSocketCompleteUpgrade");
    LOAD_FN(p_wsend, fn_wsend_t, "WinHttpWebSocketSend");
    LOAD_FN(p_wrecv, fn_wrecv_t, "WinHttpWebSocketReceive");
    LOAD_FN(p_wclose, fn_wclose_t, "WinHttpWebSocketClose");
    LOAD_FN(p_closeh, fn_closeh_t, "WinHttpCloseHandle");
    LOAD_FN(p_timeouts, fn_timeouts_t, "WinHttpSetTimeouts");
    if (!p_open || !p_connect || !p_openreq || !p_setopt || !p_sendreq || !p_recvresp || !p_upgrade || !p_wsend ||
        !p_wrecv || !p_wclose || !p_closeh || !p_timeouts) {
        loaded = -1;
        return 0;
    }
    loaded = 1;
    return 1;
}

static void to_wide(const char *s, wchar_t *w, size_t cap) {
    size_t i = 0;
    while (s[i] && i + 1 < cap) {
        w[i] = (wchar_t)(unsigned char)s[i];
        i++;
    }
    w[i] = 0;
}

/* the line's handles are closed by whoever takes them out of live_* first, children before their parents: a child
   handle is never closed after its parent, and never twice */
static void close_live(void) {
    HINTERNET a, b, c, d;
    wire_lock();
    a = live_ws;
    b = live_req;
    c = live_conn;
    d = live_sess;
    live_ws = live_req = live_conn = live_sess = 0;
    wire_unlock();
    if (a) p_closeh(a);
    if (b) p_closeh(b);
    if (c) p_closeh(c);
    if (d) p_closeh(d);
}

/* the request handle: closed here unless close_live or the abort has taken it already */
static void release_req(HINTERNET req) {
    int mine = 0;
    wire_lock();
    if (live_req == req) {
        live_req = 0;
        mine = 1;
    }
    wire_unlock();
    if (mine) p_closeh(req);
}

/* the receiver: a whole message at a time (fragments joined), into the queue for the game */
static int done_rx = 0;                 /* guarded by the wire lock */
/* WinHTTP reads the frames itself: a frame that claims more than we take is not seen until it is all read, so the line
   is ended here when nothing has come for WIRE_IDLE_MS (the relay sends a frame every few seconds) */
#define WIRE_IDLE_MS 30000
static DWORD last_rx = 0;               /* GetTickCount of the last message, guarded by the wire lock */

static int receive_message(HINTERNET ws, nox_u8 *msg, wire_u32 *n, char *why, size_t why_cap) {
    nox_u8 chunk[4096];
    wire_u32 total = 0;
    DWORD got = 0, err;
    WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
    for (;;) {
        err = p_wrecv(ws, chunk, sizeof chunk, &got, &type);
        if (err) {
            sprintf(why, "The line was lost while reading (error %lu)", (unsigned long)err);
            return 0;
        }
        if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) {
            strncpy(why, "The relay closed the line", why_cap - 1);
            why[why_cap - 1] = 0;
            return 0;
        }
        if (type != WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE && type != WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE) {
            strncpy(why, "The relay sent text; only binary is used", why_cap - 1);
            why[why_cap - 1] = 0;
            return 0;
        }
        if (total + got > WIRE_MESSAGE_MAX) {
            strncpy(why, "The relay sent a message that is too long", why_cap - 1);
            why[why_cap - 1] = 0;
            return 0;
        }
        memcpy(msg + total, chunk, got);
        total += got;
        if (type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            *n = total;
            return 1;
        }
    }
}

static DWORD WINAPI rx_main(LPVOID arg) {
    HINTERNET ws = (HINTERNET)arg;
    static nox_u8 msg[WIRE_MESSAGE_MAX];
    wire_u32 n = 0;
    char why[WIRE_REASON_MAX];
    int ok = 1;
    why[0] = 0;
    while (ok) {
        if (!receive_message(ws, msg, &n, why, sizeof why)) {
            ok = 0;
            break;
        }
        wire_lock();
        last_rx = GetTickCount();
        wire_unlock();
        while (!wire_put_in(msg, n)) {          /* the game takes its messages slowly: wait, unless the line ends */
            if (wire_closing()) break;
            wire_sleep_ms(5);
            /* the game is slow to take messages, not the relay: the line is alive while we wait */
            wire_lock();
            last_rx = GetTickCount();
            wire_unlock();
        }
        if (wire_closing()) break;
    }
    if (!wire_closing() && why[0]) wire_set_state(WIRE_LOST, why);
    wire_lock();
    done_rx = 1;
    wire_unlock();
    return 0;
}

/* The line: open, upgrade, then a receiver thread and the sending loop until the line ends or wire_close is called. */
void wire_backend_run(const struct wire_url *u) {
    static nox_u8 tx[WIRE_MESSAGE_MAX];
    wchar_t host[256], path[512];
    char text[WIRE_REASON_MAX];
    HINTERNET sess, conn, req = 0, ws = 0;
    DWORD feature = WINHTTP_DISABLE_REDIRECTS;
    HANDLE rx = 0;
    wire_u32 n = 0;
    DWORD err;
    int lost_now = 0;                   /* the sending loop ends the line: its reason is set after the receiver ends */
    int failed = 0;

    if (!load_winhttp()) {
        wire_set_state(WIRE_LOST, "This Windows has no WebSocket in WinHTTP (Windows 8 or later is needed)");
        return;
    }
    to_wide(u->host, host, 256);
    to_wide(u->path, path, 512);
    sess = p_open(L"MareNox", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!sess) {
        sprintf(text, "The system's HTTP could not start (error %lu)", (unsigned long)GetLastError());
        wire_set_state(WIRE_LOST, text);
        return;
    }
    p_timeouts(sess, 10000, 10000, 10000, 10000);
    wire_lock();
    live_sess = sess;
    wire_unlock();
    conn = p_connect(sess, host, (INTERNET_PORT)u->port, 0);
    if (!conn) {
        sprintf(text, "The relay's address could not be reached (error %lu)", (unsigned long)GetLastError());
        close_live();
        wire_set_state(WIRE_LOST, text);
        return;
    }
    wire_lock();
    live_conn = conn;
    wire_unlock();
    req = p_openreq(conn, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                    u->tls ? WINHTTP_FLAG_SECURE : 0);
    if (!req) {
        sprintf(text, "The request could not be made (error %lu)", (unsigned long)GetLastError());
        close_live();
        wire_set_state(WIRE_LOST, text);
        return;
    }
    wire_lock();
    live_req = req;
    wire_unlock();
    /* a redirect would send the line to another address: the relay's address is the only one we accept */
    if (!p_setopt(req, WINHTTP_OPTION_DISABLE_FEATURE, &feature, sizeof feature)) {
        close_live();
        wire_set_state(WIRE_LOST, "The system would not switch redirects off");
        return;
    }
    /* the upgrade is asked for on the request; WinHTTP checks the answer and the certificate */
    if (!p_setopt(req, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, NULL, 0)) {
        close_live();
        wire_set_state(WIRE_LOST, "The system would not ask for a WebSocket");
        return;
    }
    if (!p_sendreq(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) || !p_recvresp(req, NULL)) {
        err = GetLastError();
        close_live();
        sprintf(text, "The relay did not take the line (error %lu)", (unsigned long)err);
        wire_set_state(WIRE_LOST, text);
        return;
    }
    ws = p_upgrade(req, 0);
    release_req(req);
    if (!ws) {
        err = GetLastError();
        close_live();
        if (err) sprintf(text, "The WebSocket upgrade failed (error %lu)", (unsigned long)err);
        else strcpy(text, "The relay's answer is not a WebSocket answer");
        wire_set_state(WIRE_LOST, text);
        return;
    }
    wire_lock();
    live_ws = ws;
    wire_unlock();
    if (wire_closing()) {
        close_live();
        return;
    }
    wire_set_state(WIRE_OPEN, "");

    wire_lock();
    done_rx = 0;
    last_rx = GetTickCount();
    wire_unlock();
    rx = CreateThread(0, 256 * 1024, rx_main, (LPVOID)ws, 0, 0);
    if (!rx) {
        close_live();
        wire_set_state(WIRE_LOST, "The thread for reading could not start");
        return;
    }
    for (;;) {
        int finished, idle;
        if (wire_closing()) break;
        wire_lock();
        finished = done_rx;
        wire_unlock();
        if (finished) break;
        wire_lock();
        idle = (GetTickCount() - last_rx) > WIRE_IDLE_MS;
        wire_unlock();
        if (idle) {
            strcpy(text, "The relay sent nothing for 30 s");
            lost_now = 1;
            failed = 1;
            break;
        }
        while (wire_next_out(tx, &n)) {
            err = p_wsend(ws, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, tx, n);
            if (err) {
                sprintf(text, "The line was lost while sending (error %lu)", (unsigned long)err);
                lost_now = 1;
                failed = 1;
                break;
            }
        }
        if (failed) break;
        wire_wait_out(20);                  /* woken at once by a message to send or by wire_close */
    }
    /* the line ends: say goodbye if it still runs, close the handles (this unblocks the receiver), wait for it */
    if (!failed && !wire_closing()) {
        p_wclose(ws, 1000, NULL, 0);
    }
    close_live();
    WaitForSingleObject(rx, 3000);
    CloseHandle(rx);
    if (lost_now && !wire_closing()) wire_set_state(WIRE_LOST, text);
}

/* wire_close: the line's handles are closed at once; the sending loop then finds the line closed */
void wire_backend_abort(void) {
    close_live();
}

int wire_random(nox_u8 *p, wire_u32 n) {
    /* WinHTTP makes its own mask and key; the relay needs none from us on Windows */
    (void)p;
    (void)n;
    return 1;
}
