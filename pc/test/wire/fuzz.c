/* The WebSocket framing and the handshake (pc/wire_ws.c), with no sockets: known answers from RFC 6455, then random streams made by
 * mutating good ones (cut, changed bytes, huge lengths, masked frames, text, fragments, controls) fed in pieces of random size.
 * Whatever comes in, the reader must give an event or WS_MORE, never a crash, never a message longer than its buffer, and after an error
 * it stays dead. Under AddressSanitizer and UBSan in CI. Usage: wire_fuzz [streams] (default 200000). Exit 0 when all holds. C89. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../wire_ws.h"

#define MSG_CAP 16448
#define STREAM_MAX 600

static wire_u32 rs = 2463534242u;

static wire_u32 rnd(void) {
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs;
}

static int fails = 0;

static void check(int ok, const char *what) {
    if (!ok) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

/* ---- known answers ---- */
static void known_answers(void) {
    char acc[32], key[32], why[120];
    nox_u8 zero[16], mask[4];
    nox_u8 frame[64], msg[64];
    char req[400];
    wire_u32 used = 0, n;
    struct ws_in w;
    enum ws_event ev;
    const char *head = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\nrest";
    const char *bad = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: AAAAAAAAAAAAAAAAAAAAAAAAAAA=\r\n\r\n";
    char endless[5000];
    memset(zero, 0, sizeof zero);

    /* RFC 6455, section 1.3: the key and its accept */
    ws_accept("dGhlIHNhbXBsZSBub25jZQ==", acc);
    check(strcmp(acc, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") == 0, "the RFC accept key");
    ws_key(zero, key);
    check(strcmp(key, "AAAAAAAAAAAAAAAAAAAAAA==") == 0, "a key of 16 zero bytes");

    /* the request: the headers the relay needs, no Origin, no port on the default ones */
    n = ws_request(req, sizeof req, "127.0.0.1", 8765, 0, "/relay", "dGhlIHNhbXBsZSBub25jZQ==");
    check(n > 0 && strstr(req, "GET /relay HTTP/1.1\r\nHost: 127.0.0.1:8765\r\n") != 0, "the request line and host");
    check(strstr(req, "Upgrade: websocket\r\n") && strstr(req, "Sec-WebSocket-Version: 13\r\n"), "the request headers");
    check(strstr(req, "Origin") == 0, "no origin is sent");
    n = ws_request(req, sizeof req, "example.org", 443, 1, "/x", key);
    check(n > 0 && strstr(req, "Host: example.org\r\n") != 0, "the default port is left out of Host");
    check(ws_request(req, 20, "example.org", 443, 1, "/x", key) == 0, "a request that does not fit is refused");

    /* the answer: right, then wrong, partial, and an endless head */
    check(ws_answer(head, (wire_u32)strlen(head), "dGhlIHNhbXBsZSBub25jZQ==", &used, why, sizeof why) == 1, "the RFC answer is taken");
    check(used == strlen(head) - 4, "the head's length is given (the rest is frames)");
    check(ws_answer(bad, (wire_u32)strlen(bad), "dGhlIHNhbXBsZSBub25jZQ==", &used, why, sizeof why) == -1, "a wrong accept is refused");
    check(ws_answer(head, 40, "dGhlIHNhbXBsZSBub25jZQ==", &used, why, sizeof why) == 0, "a partial answer waits");
    memset(endless, 'a', sizeof endless);
    memcpy(endless, "HTTP/1.1 101 Switching Protocols\r\nX-Pad: ", strlen("HTTP/1.1 101 Switching Protocols\r\nX-Pad: "));
    check(ws_answer(endless, sizeof endless, "dGhlIHNhbXBsZSBub25jZQ==", &used, why, sizeof why) == -1, "an endless head is refused at 4 KB");
    check(ws_answer("HTTP/1.1 200 OK\r\n\r\n", 19, "dGhlIHNhbXBsZSBub25jZQ==", &used, why, sizeof why) == -1, "not a 101 is refused");
    check(ws_answer(head, (wire_u32)strlen(head), "AAAAAAAAAAAAAAAAAAAAAAAA==", &used, why, sizeof why) == -1, "a right answer for another key is refused");

    /* frames we send: RFC 6455 section 5.7 (a masked text frame of Hello) */
    mask[0] = 0x37;
    mask[1] = 0xfa;
    mask[2] = 0x21;
    mask[3] = 0x3d;
    n = ws_frame(frame, 0x1, (const nox_u8 *)"Hello", 5, mask);
    check(n == 11 && frame[0] == 0x81 && frame[1] == 0x85 && frame[2] == 0x37 && frame[3] == 0xfa && frame[4] == 0x21 &&
              frame[5] == 0x3d && frame[6] == 0x7f && frame[7] == 0x9f && frame[8] == 0x4d && frame[9] == 0x51 && frame[10] == 0x58,
          "a masked frame of Hello (RFC 5.7)");

    /* frames from the relay: an unmasked Hello, a ping, a close with its code, a fragmented message */
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x82;                                 /* binary: the relay's messages */
    frame[1] = 5;
    memcpy(frame + 2, "Hello", 5);
    ev = ws_in_push(&w, frame, 7, &used);
    check(ev == WS_MESSAGE && w.len == 5 && memcmp(msg, "Hello", 5) == 0 && used == 7, "an unmasked Hello is read");
    frame[0] = 0x89;
    frame[1] = 2;
    frame[2] = 'o';
    frame[3] = 'k';
    ev = ws_in_push(&w, frame, 4, &used);
    check(ev == WS_PING && w.ctl_len == 2 && w.ctl[0] == 'o', "a ping is read");
    frame[0] = 0x88;
    frame[1] = 2;
    frame[2] = 0x03;
    frame[3] = 0xE8;                                 /* 1000 */
    ev = ws_in_push(&w, frame, 4, &used);
    check(ev == WS_CLOSE && w.close_code == 1000, "a close with code 1000");
    check(ws_in_push(&w, frame, 4, &used) == WS_ERROR, "after a close the reader is done");

    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x02;                                 /* binary, not final */
    frame[1] = 2;
    frame[2] = 'a';
    frame[3] = 'b';
    frame[4] = 0x80;                                 /* continuation, final */
    frame[5] = 1;
    frame[6] = 'c';
    ev = ws_in_push(&w, frame, 4, &used);
    check(ev == WS_MORE, "the first fragment is not a message yet");
    ev = ws_in_push(&w, frame + 4, 3, &used);
    check(ev == WS_MESSAGE && w.len == 3 && memcmp(msg, "abc", 3) == 0, "two fragments make one message");

    /* the refusals: masked from the relay, text, reserved bits, a length not in its shortest form, a message over the buffer */
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x81;
    frame[1] = 0x80 | 1;
    check(ws_in_push(&w, frame, 2, &used) == WS_ERROR && w.err_code == 1002, "a masked frame from the relay is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x81;                                 /* text: not used by the relay */
    frame[1] = 2;
    check(ws_in_push(&w, frame, 2, &used) == WS_ERROR && w.err_code == 1003, "text is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x91;                                 /* reserved bit 4 */
    frame[1] = 0;
    check(ws_in_push(&w, frame, 2, &used) == WS_ERROR, "reserved bits are refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x82;
    frame[1] = 126;
    frame[2] = 0;
    frame[3] = 5;                                    /* 5 is not 126 or more */
    check(ws_in_push(&w, frame, 4, &used) == WS_ERROR, "a length not in its shortest form is refused");
    ws_in_start(&w, msg, 4);
    frame[0] = 0x82;
    frame[1] = 5;
    memcpy(frame + 2, "12345", 5);
    check(ws_in_push(&w, frame, 7, &used) == WS_ERROR && w.err_code == 1009, "a message over the buffer is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x82;
    frame[1] = 127;
    memset(frame + 2, 0, 8);
    frame[2] = 0x80;                                 /* the top bit of the length */
    check(ws_in_push(&w, frame, 10, &used) == WS_ERROR, "a length with the top bit set is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x89;
    frame[1] = 126;
    frame[2] = 0;
    frame[3] = 126;
    check(ws_in_push(&w, frame, 4, &used) == WS_ERROR, "a control frame over 125 bytes is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x09;                                 /* a ping not final */
    frame[1] = 0;
    check(ws_in_push(&w, frame, 2, &used) == WS_ERROR, "a fragmented control frame is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x88;
    frame[1] = 2;
    frame[2] = 0x03;
    frame[3] = 0xED;                                 /* 1005: never sent by a peer */
    check(ws_in_push(&w, frame, 4, &used) == WS_ERROR, "a close code that may not be sent is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x8B;                                 /* a reserved opcode */
    frame[1] = 0;
    check(ws_in_push(&w, frame, 2, &used) == WS_ERROR, "an unknown opcode is refused");
    ws_in_start(&w, msg, sizeof msg);
    frame[0] = 0x80;                                 /* a continuation with no message */
    frame[1] = 0;
    check(ws_in_push(&w, frame, 2, &used) == WS_ERROR, "a continuation without a message is refused");
    /* a frame that comes in one byte at a time reads as the whole */
    ws_in_start(&w, msg, sizeof msg);
    {
        const nox_u8 hi[7] = { 0x82, 5, 'H', 'e', 'l', 'l', 'o' };
        wire_u32 i;
        enum ws_event last = WS_MORE;
        for (i = 0; i < 7 && last == WS_MORE; i++) last = ws_in_push(&w, hi + i, 1, &used);
        check(last == WS_MESSAGE && w.len == 5, "a message fed a byte at a time");
    }
}

/* ---- random streams ---- */
static nox_u8 base_stream[STREAM_MAX];
static wire_u32 base_len;

static void make_base(void) {
    /* a good stream: a message, a fragmented message, a ping, a pong, a 300-byte message (the 16-bit length), a close */
    nox_u8 *p = base_stream;
    wire_u32 i;
    p[0] = 0x82;
    p[1] = 3;
    p[2] = 1;
    p[3] = 2;
    p[4] = 3;
    p += 5;
    p[0] = 0x02;
    p[1] = 2;
    p[2] = 'a';
    p[3] = 'b';
    p += 4;
    p[0] = 0x80;
    p[1] = 1;
    p[2] = 'c';
    p += 3;
    p[0] = 0x89;
    p[1] = 4;
    p[2] = 'p';
    p[3] = 'i';
    p[4] = 'n';
    p[5] = 'g';
    p += 6;
    p[0] = 0x8A;
    p[1] = 0;
    p += 2;
    p[0] = 0x82;
    p[1] = 126;
    p[2] = 1;
    p[3] = 44;                                       /* 300 */
    p += 4;
    for (i = 0; i < 300; i++) p[i] = (nox_u8)i;
    p += 300;
    p[0] = 0x88;
    p[1] = 2;
    p[2] = 0x03;
    p[3] = 0xE8;
    p += 4;
    base_len = (wire_u32)(p - base_stream);
}

/* one random stream: the base, or a mutation of it; returns the length */
static wire_u32 make_stream(nox_u8 *s) {
    wire_u32 n = base_len, i, k, m = rnd() % 6;
    memcpy(s, base_stream, base_len);
    if (m == 0) {                                    /* random bytes */
        n = rnd() % STREAM_MAX;
        for (i = 0; i < n; i++) s[i] = (nox_u8)rnd();
        return n;
    }
    k = rnd() % 5;                                   /* a few bytes changed */
    for (i = 0; i < k; i++) s[rnd() % n] = (nox_u8)rnd();
    if (m == 1) n = rnd() % (n + 1);                /* cut */
    if (m == 2) {                                    /* a mask bit on one frame header */
        wire_u32 at = rnd() % n;
        s[at] |= 0x80;
    }
    if (m == 3) {                                    /* a huge length in the first header */
        s[0] = 0x82;
        s[1] = 127;
        memset(s + 2, 0, 8);
        s[2 + (rnd() % 8)] = (nox_u8)rnd();
    }
    if (m == 4 && n + 10 < STREAM_MAX) {             /* junk in the middle */
        wire_u32 at = rnd() % n, extra = rnd() % 10;
        memmove(s + at + extra, s + at, n - at);
        for (i = 0; i < extra; i++) s[at + i] = (nox_u8)rnd();
        n += extra;
    }
    return n;
}

static int random_streams(wire_u32 count) {
    static nox_u8 s[STREAM_MAX];
    static nox_u8 msg[MSG_CAP];
    wire_u32 it, events = 0, errors = 0, messages = 0, pos, len, used, cap;
    for (it = 0; it < count; it++) {
        struct ws_in w;
        enum ws_event ev = WS_MORE;
        len = make_stream(s);
        cap = (rnd() % 4 == 0) ? (rnd() % 300) : MSG_CAP;
        ws_in_start(&w, msg, cap);
        pos = 0;
        while (pos < len) {
            wire_u32 piece = 1 + rnd() % 17;
            if (piece > len - pos) piece = len - pos;
            ev = ws_in_push(&w, s + pos, piece, &used);
            pos += used;
            if (used > piece) {
                check(0, "the reader used more bytes than it was given");
                break;
            }
            if (ev == WS_MORE) {
                check(used == piece, "WS_MORE uses every byte");
                continue;
            }
            events++;
            if (ev == WS_MESSAGE) {
                messages++;
                check(w.len <= cap, "a message is no longer than its buffer");
            } else if (ev == WS_ERROR) {
                errors++;
                check(w.err_code == 1002 || w.err_code == 1003 || w.err_code == 1009, "an error has a close code of the RFC");
                check(ws_in_push(&w, s + pos, 1, &used) == WS_ERROR && used == 0, "after an error the reader stays dead");
                break;
            } else if (ev == WS_CLOSE) {
                break;
            }
            check(w.ctl_len <= 125, "a control payload is at most 125 bytes");
        }
        /* a stream whose first frame is masked is always refused */
        if (len >= 2 && (s[1] & 0x80)) {
            ws_in_start(&w, msg, cap);
            ev = ws_in_push(&w, s, 2, &used);
            check(ev == WS_ERROR, "a masked first frame is refused");
        }
    }
    printf("random streams: %u, events %u (messages %u, errors %u)\n", count, events, messages, errors);
    return 0;
}

static void random_answers(wire_u32 count) {
    static char head[WS_HEAD_MAX + 64];
    wire_u32 it, n, used = 0, i;
    char why[120];
    int r;
    for (it = 0; it < count; it++) {
        n = rnd() % (WS_HEAD_MAX + 64);
        for (i = 0; i < n; i++) head[i] = (rnd() % 4 == 0) ? "\r\n: "[rnd() % 4] : (char)(rnd() % 95 + 32);
        if (n > 12 && rnd() % 2) memcpy(head, "HTTP/1.1 101 ", 13);
        r = ws_answer(head, n, "dGhlIHNhbXBsZSBub25jZQ==", &used, why, sizeof why);
        check(r == -1 || r == 0 || r == 1, "an answer gives -1, 0 or 1");
        check(r != 1 || used <= n, "a right answer uses no more than it has");
    }
    printf("random answers: %u\n", count);
}

int main(int argc, char **argv) {
    wire_u32 count = argc > 1 ? (wire_u32)strtoul(argv[1], 0, 10) : 200000u;
    known_answers();
    make_base();
    random_streams(count);
    random_answers(count / 10 + 1);
    if (fails) {
        printf("wire fuzz: FAIL (%d)\n", fails);
        return 1;
    }
    printf("wire fuzz: PASS\n");
    return 0;
}
