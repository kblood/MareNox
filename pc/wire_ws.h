/* WebSocket (RFC 6455) as the client needs it, by hand, with no I/O: the handshake, the masked frames we send, and the frames the relay
 * sends back. Used by wire_linux.c; the same rules as relay/ws.js, from the other side. Nothing here asks for memory or a clock.
 * C89. Its tests and the fuzzer are pc/test/wire/ws.c and pc/test/wire/fuzz.c. */
#ifndef PC_WIRE_WS_H
#define PC_WIRE_WS_H
#include "wire.h"

#define WS_KEY_LEN 24                   /* the Sec-WebSocket-Key: base64 of 16 random bytes */
#define WS_HEAD_MAX 4096                /* the answer's head may be this long; longer is refused (an endless header) */
#define WS_CLOSE_NORMAL 1000

/* The key from 16 random bytes; key gets WS_KEY_LEN characters and a 0. */
void ws_key(const nox_u8 rnd[16], char *key);

/* The request to upgrade: "GET path HTTP/1.1" with Host, Upgrade, Connection, Key and Version 13 (no Origin: the programs send no page).
 * Writes it into out (cap bytes, with a 0 after it). Returns its length, or 0 when cap is too small. port is left out of Host when default. */
wire_u32 ws_request(char *out, wire_u32 cap, const char *host, int port, int tls, const char *path, const char *key);

/* The answer from the relay, n bytes so far. 1: the head is complete and right, used = bytes of the head (the frames follow);
 * 0: not complete yet; -1: wrong (why is written into why, a plain sentence). */
int ws_answer(const char *buf, wire_u32 n, const char *key, wire_u32 *used, char *why, wire_u32 why_cap);

/* A frame from us, masked with mask (4 bytes): op is WS_OP_BINARY, WS_OP_CLOSE, WS_OP_PONG... p has n bytes. out needs 14 + n bytes.
 * Returns the frame's length. */
#define WS_OP_CONT 0x0
#define WS_OP_BINARY 0x2
#define WS_OP_CLOSE 0x8
#define WS_OP_PING 0x9
#define WS_OP_PONG 0xA
wire_u32 ws_frame(nox_u8 *out, nox_u8 op, const nox_u8 *p, wire_u32 n, const nox_u8 mask[4]);

/* Frames from the relay. The reader keeps the message being built in msg (cap bytes, given by the caller): a frame whose
 * message would be longer than cap is an error, and so is a frame the RFC does not allow (masked, reserved bits, unknown opcode,
 * text, a length not in its shortest form, a control frame longer than 125 bytes or fragmented, an unknown close code). */
struct ws_in {
    nox_u8 *msg;
    wire_u32 cap;
    wire_u32 len;                        /* of the message being built, or the one just read (WS_MESSAGE) */
    nox_u8 ctl[125];                    /* the payload of a ping, pong or close (WS_PING, WS_PONG, WS_CLOSE) */
    wire_u32 ctl_len;
    nox_u16 close_code;                 /* WS_CLOSE: the code the relay gave, 1005 when none */
    char err[96];                       /* WS_ERROR: a plain sentence */
    nox_u16 err_code;                   /* WS_ERROR: the close code the RFC gives for it (1002, 1003, 1009) */
    /* the reader's own state */
    nox_u8 hb[14];
    wire_u32 hb_len, need, left;
    nox_u8 op, fin, control, in_message, in_payload, dead;
};

enum ws_event { WS_MORE = 0, WS_MESSAGE, WS_PING, WS_PONG, WS_CLOSE, WS_ERROR };

void ws_in_start(struct ws_in *w, nox_u8 *msg, wire_u32 cap);
/* Reads from p (n bytes): stops after one event and says how many bytes it used. Call again with the rest. Once WS_CLOSE or WS_ERROR
 * came, the reader is dead: every later call gives WS_ERROR. */
enum ws_event ws_in_push(struct ws_in *w, const nox_u8 *p, wire_u32 n, wire_u32 *used);

/* SHA-1 and base64 of 20 bytes (for the accept key): out gets 28 characters and a 0. */
void ws_accept(const char *key, char *out);

#endif
