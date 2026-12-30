/* The wire, tested against real lines (pc/wire.c and the system's part). No window, no game. The driver is pc/test/wire/run.mjs,
 * which starts the relay (relay/server.js) and the servers this program talks to; this program only talks.
 *
 *   wire_test echo URL          sends every size from 0 to WIRE_MESSAGE_MAX, then 1000 sizes at random, and checks each echo
 *   wire_test relay URL         makes a Salt & Glow room on the relay (the pass messages carry bytes both ways), prints "CODE xxxxxx",
 *                               then passes messages of many sizes to the guest, which echoes them back; prints "PASS n"
 *   wire_test gone URL          makes a room, prints "CODE xxxxxx", and waits for the line to be lost (the driver stops the relay)
 *   wire_test lost URL          opens the URL and expects the line to be LOST within 40 s (a server that talks nonsense, a bad certificate):
 *                               prints "LOST reason" and exits 0; exits 1 when the line is not lost within 40 s
 *   wire_test refused           the same with no URL: wire_open must refuse a plain ws:// to another host, and a wss:// with a bad address
 *
 * Exit 0 only when the test holds. The messages are checked byte for byte. C89, built by pc/build.py wire. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "../../wire.h"

#define ROOM_PROTOCOL 1
#define ROOM_FINGERPRINT 0x4E4F5831u
#define PASS_TOTAL_MAX 16384           /* the relay's limit for one pass message, type and target included */

static wire_u32 rng_state = 12345u;

static wire_u32 rnd(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

static wire_u32 now_ms(void) {
#ifdef _WIN32
    return (wire_u32)GetTickCount();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (wire_u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
#endif
}

static void fail(const char *what) {
    printf("FAIL %s (state %d, %s)\n", what, wire_state(), wire_reason());
    fflush(stdout);
    exit(1);
}

/* waits until the line is open; a line that is lost first is a failure */
static void wait_open(void) {
    wire_u32 until = now_ms() + 20000;
    while (wire_state() == WIRE_OPENING) {
        if (now_ms() > until) fail("the line did not open in 20 s");
        wire_sleep_ms(5);
    }
    if (wire_state() != WIRE_OPEN) fail("the line did not open");
}

/* the pattern of a message: every byte depends on the size and its place, so a shifted or mixed message is seen */
static void fill(nox_u8 *p, wire_u32 n, wire_u32 salt) {
    wire_u32 i;
    for (i = 0; i < n; i++) p[i] = (nox_u8)(n * 31u + i * 7u + salt * 13u + 3u);
}

/* sends one message, waiting while the queue is full; the line must stay open */
static void send_all(const nox_u8 *p, wire_u32 n) {
    wire_u32 until = now_ms() + 20000;
    while (!wire_send(p, (nox_u16)n)) {
        if (wire_state() != WIRE_OPEN) fail("the line was lost while sending");
        if (now_ms() > until) fail("the queue stayed full for 20 s");
        wire_sleep_ms(2);
    }
}

/* the next message that came in, waiting for it up to ms; its length, or fails */
static wire_u32 next_message(nox_u8 *buf, wire_u32 ms) {
    wire_u32 until = now_ms() + ms;
    nox_u16 n;
    for (;;) {
        n = wire_take(buf, WIRE_MESSAGE_MAX);
        if (n) return n;
        if (wire_state() != WIRE_OPEN) fail("the line was lost while waiting for a message");
        if (now_ms() > until) fail("no message came in time");
        wire_wait(50);
    }
}

/* the next pass from the relay (type 136) for the host, skipping the relay's other news (people, pongs) */
static wire_u32 next_pass(nox_u8 *buf, wire_u32 ms) {
    for (;;) {
        wire_u32 n = next_message(buf, ms);
        if (buf[0] == 136) return n;
    }
}

/* ---- echo: every size from 1 to the largest, then 1000 random sizes, each one back byte for byte ----
 * Sent in a window of up to 16 messages and 40 KB, so the thread's polling does not make it slow. */
#define ECHO_SWEEP 16384
#define ECHO_RANDOM 1000
static wire_u32 echo_size[ECHO_SWEEP + ECHO_RANDOM];

static wire_u32 size_of(wire_u32 i) {
    return i < ECHO_SWEEP ? i + 1 : echo_size[i - ECHO_SWEEP];
}

static int echo(const char *url) {
    static nox_u8 out[WIRE_MESSAGE_MAX], in[WIRE_MESSAGE_MAX];
    wire_u32 total = ECHO_SWEEP + ECHO_RANDOM, sent = 0, recvd = 0, window_bytes = 0, bytes = 0, i;
    wire_u32 until = 0;
    if (!wire_open(url)) fail("wire_open refused the address");
    wait_open();
    if (wire_send(out, 0)) fail("an empty message was taken");
    if (wire_send(out, (nox_u16)(WIRE_MESSAGE_MAX + 1))) fail("a message over WIRE_MESSAGE_MAX was taken");
    for (i = 0; i < ECHO_RANDOM; i++) echo_size[i] = 1 + rnd() % 16384u;
    until = now_ms() + 600000;
    while (recvd < total) {
        wire_u32 got;
        /* send while the window has room */
        while (sent < total && sent - recvd < 16 && window_bytes + size_of(sent) <= 40000) {
            wire_u32 n = size_of(sent);
            fill(out, n, sent);
            if (!wire_send(out, (nox_u16)n)) break;            /* the queue is full for now */
            window_bytes += n;
            sent++;
        }
        got = wire_take(in, WIRE_MESSAGE_MAX);
        if (got) {
            wire_u32 n = size_of(recvd);
            fill(out, n, recvd);
            if (got != n) fail("echo has another length");
            if (memcmp(in, out, n) != 0) fail("echo has other bytes");
            window_bytes -= n;
            bytes += n;
            recvd++;
            continue;
        }
        if (wire_state() != WIRE_OPEN) fail("the line was lost while waiting for an echo");
        if (now_ms() > until) fail("the echoes stopped");
        wire_wait(50);
    }
    wire_close();
    printf("PASS echo %u messages, %u bytes\n", total, bytes);
    return 0;
}

/* ---- the relay: a Salt & Glow room, the host passes bytes to the guest and back ---- */
static void put_u16(nox_u8 *p, wire_u32 v) {
    p[0] = (nox_u8)(v & 0xFF);
    p[1] = (nox_u8)((v >> 8) & 0xFF);
}

static void put_u32(nox_u8 *p, wire_u32 v) {
    p[0] = (nox_u8)(v & 0xFF);
    p[1] = (nox_u8)((v >> 8) & 0xFF);
    p[2] = (nox_u8)((v >> 16) & 0xFF);
    p[3] = (nox_u8)((v >> 24) & 0xFF);
}

/* the room: a make with game 1 (Salt & Glow), then the welcome, which gives the code */
static void make_room(char code[7]) {
    static nox_u8 hello[34];            /* type 1, then the hello body: see relay/proto.js */
    static nox_u8 in[WIRE_MESSAGE_MAX];
    wire_u32 n, i;
    memset(hello, 0, sizeof hello);
    hello[0] = 1;                       /* a hello */
    put_u16(hello + 1, ROOM_PROTOCOL);
    put_u32(hello + 3, ROOM_FINGERPRINT);
    hello[7] = 1;                       /* mode: make */
    hello[30] = 2;                      /* machine: pc */
    hello[31] = 0;                      /* language: English */
    hello[32] = 10;                     /* pace: steps a second */
    hello[33] = 1;                      /* game: Salt & Glow, a room of one host and guests */
    send_all(hello, 34);
    n = next_message(in, 10000);
    if (n < 1 + 2 + 1 + 6 || in[0] != 129) fail("the relay did not welcome the make");
    for (i = 0; i < 6; i++) code[i] = (char)in[4 + i];
    code[6] = 0;
}

static int relay_host(const char *url) {
    static nox_u8 out[WIRE_MESSAGE_MAX], in[WIRE_MESSAGE_MAX];
    char code[7];
    wire_u32 n, i, sent = 0, bytes = 0, k;
    static const wire_u32 big[] = { 0, 1, 2, 511, 512, 1023, 1024, 4096, 8192, 15000, 16000 };
    if (!wire_open(url)) fail("wire_open refused the address");
    wait_open();
    make_room(code);
    printf("CODE %s\n", code);
    fflush(stdout);
    /* the guest joins with the code (the driver starts it) and says JOIN by a pass: until then nothing can be passed to it */
    for (;;) {
        n = next_pass(in, 60000);
        if (n == 6 && in[1] == 1 && memcmp(in + 2, "JOIN", 4) == 0) break;
    }
    /* the sizes, the big ones after a pause for the guest's bucket */
    for (k = 0; k < sizeof big / sizeof big[0]; k++) {
        wire_u32 total = big[k] + 2;     /* the type and the target seat come first */
        if (total > PASS_TOTAL_MAX) fail("a size above the relay's limit");
        out[0] = 8;                      /* pass */
        out[1] = 1;                      /* to seat 1, the guest */
        fill(out + 2, big[k], (wire_u32)k + 40);
        send_all(out, total);
        n = next_pass(in, 60000);
        if (in[1] != 1 || n != total) fail("the guest's echo has another size or seat");
        if (memcmp(in + 2, out + 2, big[k]) != 0) fail("the guest's echo has other bytes");
        sent++;
        bytes += big[k];
        wire_sleep_ms(1200);             /* the guest's bucket fills again */
    }
    /* 1000 small messages, at most 40 a second (the relay allows 60 a line) */
    for (i = 0; i < 1000; i++) {
        wire_u32 size = rnd() % 200u;
        out[0] = 8;
        out[1] = 1;
        fill(out + 2, size, i + 100);
        send_all(out, size + 2);
        n = next_pass(in, 60000);
        if (in[1] != 1 || n != size + 2) fail("a small echo has another size or seat");
        if (memcmp(in + 2, out + 2, size) != 0) fail("a small echo has other bytes");
        sent++;
        bytes += size;
        wire_sleep_ms(25);
    }
    wire_close();
    printf("PASS relay %u messages, %u bytes\n", sent, bytes);
    return 0;
}

/* the room made; the driver closes the relay: the line must be lost, with a reason */
static int relay_gone(const char *url) {
    char code[7];
    wire_u32 until;
    if (!wire_open(url)) fail("wire_open refused the address");
    wait_open();
    make_room(code);
    printf("CODE %s\n", code);
    fflush(stdout);
    until = now_ms() + 40000;
    while (wire_state() == WIRE_OPEN && now_ms() < until) wire_sleep_ms(10);
    if (wire_state() != WIRE_LOST) fail("the line was not lost when the relay went away");
    printf("LOST %s\n", wire_reason());
    wire_close();
    return 0;
}

/* a line that must not open: nonsense from the server, a certificate that is not trusted, a wrong name */
static int expect_lost(const char *url) {
    wire_u32 until = now_ms() + 40000;
    if (!wire_open(url)) {
        printf("LOST %s\n", wire_reason());
        return 0;
    }
    /* a line may open first (a good handshake, then nonsense or a cut): it must end LOST with a reason */
    while (wire_state() != WIRE_LOST && now_ms() < until) wire_sleep_ms(5);
    if (wire_state() != WIRE_LOST) {
        printf("FAIL no answer in 40 s\n");
        wire_close();
        return 1;
    }
    printf("LOST %s\n", wire_reason());
    wire_close();
    return 0;
}

/* ---- fragment: one message the relay sends in three frames, a ping between them, and our message's echo after them. Our
 * message is sent while the first frame is already read, so a line that keeps its reading buffer with the sending one fails here. ---- */
static int fragment(const char *url) {
    static nox_u8 out[64], in[WIRE_MESSAGE_MAX];
    wire_u32 n, i;
    if (!wire_open(url)) fail("wire_open refused the address");
    wait_open();
    fill(out, 30, 7);
    send_all(out, 30);
    n = next_message(in, 20000);
    if (n != 100) {
        printf("FAIL the joined message has %lu bytes, not 100\n", (unsigned long)n);
        return 1;
    }
    for (i = 0; i < 100; i++) {
        nox_u8 want = i < 50 ? 'A' : (i < 80 ? 'B' : 'C');
        if (in[i] != want) {
            printf("FAIL byte %lu of the joined message is %d, not %d\n", (unsigned long)i, (int)in[i], (int)want);
            return 1;
        }
    }
    n = next_message(in, 20000);
    if (n != 30 || memcmp(in, out, 30) != 0) fail("our message came back wrong");
    printf("PASS fragment: 100 bytes in three frames, a ping between, our 30 bytes back\n");
    wire_close();
    return 0;
}

/* not a URL the wire takes: refused at once, nothing starts */
static int refused(void) {
    int bad = 0;
    if (wire_open("ws://example.com/relay")) bad = 1;             /* plain ws:// to another host */
    if (wire_open("http://127.0.0.1/relay")) bad = 1;             /* not a WebSocket scheme */
    if (wire_open("wss://")) bad = 1;                             /* no host */
    if (wire_open("wss://127.0.0.1:0/relay")) bad = 1;            /* port 0 */
    if (wire_state() != WIRE_NONE) bad = 1;
    if (wire_send((const nox_u8 *)"x", 1)) bad = 1;               /* nothing is open: nothing is queued */
    if (bad) {
        printf("FAIL an address was taken that must not be\n");
        return 1;
    }
    printf("PASS refused\n");
    return 0;
}

int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "refused") == 0) return refused();
    if (argc < 3) {
        printf("usage: wire_test echo|relay|gone|lost|fragment URL\n");
        return 2;
    }
    if (strcmp(argv[1], "echo") == 0) return echo(argv[2]);
    if (strcmp(argv[1], "relay") == 0) return relay_host(argv[2]);
    if (strcmp(argv[1], "gone") == 0) return relay_gone(argv[2]);
    if (strcmp(argv[1], "lost") == 0) return expect_lost(argv[2]);
    if (strcmp(argv[1], "fragment") == 0) return fragment(argv[2]);
    printf("usage: wire_test echo|relay|gone|lost|fragment URL\n");
    return 2;
}
