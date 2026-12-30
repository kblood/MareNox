/* WebSocket as the client needs it: see wire_ws.h. No I/O, no allocation, no clock. C89. The rules are the ones of relay/ws.js and RFC 6455. */
#include <stdio.h>
#include <string.h>
#include "wire_ws.h"

static const char GUID[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* ---- base64 ---- */
static void b64(const nox_u8 *in, wire_u32 n, char *out) {
    wire_u32 i = 0, o = 0;
    while (i < n) {
        wire_u32 a = in[i], b = i + 1 < n ? in[i + 1] : 0, c = i + 2 < n ? in[i + 2] : 0;
        wire_u32 v = (a << 16) | (b << 8) | c;
        out[o++] = B64[(v >> 18) & 63];
        out[o++] = B64[(v >> 12) & 63];
        out[o++] = i + 1 < n ? B64[(v >> 6) & 63] : '=';
        out[o++] = i + 2 < n ? B64[v & 63] : '=';
        i += 3;
    }
    out[o] = 0;
}

/* ---- SHA-1 (FIPS 180-4), for the accept key only ---- */
#define ROL(x, k) (((x) << (k)) | ((x) >> (32 - (k))))

static void sha1_block(wire_u32 h[5], const nox_u8 *b) {
    wire_u32 w[80], a, bb, c, d, e, t, i, f, k;
    for (i = 0; i < 16; i++) w[i] = ((wire_u32)b[4 * i] << 24) | ((wire_u32)b[4 * i + 1] << 16) | ((wire_u32)b[4 * i + 2] << 8) | b[4 * i + 3];
    for (i = 16; i < 80; i++) w[i] = ROL(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    a = h[0];
    bb = h[1];
    c = h[2];
    d = h[3];
    e = h[4];
    for (i = 0; i < 80; i++) {
        if (i < 20) {
            f = (bb & c) | ((~bb) & d);
            k = 0x5A827999u;
        } else if (i < 40) {
            f = bb ^ c ^ d;
            k = 0x6ED9EBA1u;
        } else if (i < 60) {
            f = (bb & c) | (bb & d) | (c & d);
            k = 0x8F1BBCDCu;
        } else {
            f = bb ^ c ^ d;
            k = 0xCA62C1D6u;
        }
        t = ROL(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = ROL(bb, 30);
        bb = a;
        a = t;
    }
    h[0] += a;
    h[1] += bb;
    h[2] += c;
    h[3] += d;
    h[4] += e;
}

static void sha1(const nox_u8 *p, wire_u32 n, nox_u8 out[20]) {
    wire_u32 h[5], i;
    wire_u32 full = n / 64, rem = n % 64;
    nox_u8 tail[128];
    wire_u32 tl, bits_hi, bits_lo;
    h[0] = 0x67452301u;
    h[1] = 0xEFCDAB89u;
    h[2] = 0x98BADCFEu;
    h[3] = 0x10325476u;
    h[4] = 0xC3D2E1F0u;
    for (i = 0; i < full; i++) sha1_block(h, p + 64 * i);
    memset(tail, 0, sizeof tail);
    memcpy(tail, p + 64 * full, rem);
    tail[rem] = 0x80;
    tl = rem < 56 ? 64 : 128;
    bits_hi = n >> 29;
    bits_lo = n << 3;
    tail[tl - 8] = (nox_u8)(bits_hi >> 24);
    tail[tl - 7] = (nox_u8)(bits_hi >> 16);
    tail[tl - 6] = (nox_u8)(bits_hi >> 8);
    tail[tl - 5] = (nox_u8)bits_hi;
    tail[tl - 4] = (nox_u8)(bits_lo >> 24);
    tail[tl - 3] = (nox_u8)(bits_lo >> 16);
    tail[tl - 2] = (nox_u8)(bits_lo >> 8);
    tail[tl - 1] = (nox_u8)bits_lo;
    sha1_block(h, tail);
    if (tl == 128) sha1_block(h, tail + 64);
    for (i = 0; i < 5; i++) {
        out[4 * i] = (nox_u8)(h[i] >> 24);
        out[4 * i + 1] = (nox_u8)(h[i] >> 16);
        out[4 * i + 2] = (nox_u8)(h[i] >> 8);
        out[4 * i + 3] = (nox_u8)h[i];
    }
}

void ws_accept(const char *key, char *out) {
    char joined[WS_KEY_LEN + sizeof GUID];
    nox_u8 digest[20];
    memcpy(joined, key, WS_KEY_LEN);
    memcpy(joined + WS_KEY_LEN, GUID, sizeof GUID - 1);
    sha1((const nox_u8 *)joined, WS_KEY_LEN + sizeof GUID - 1, digest);
    b64(digest, 20, out);
}

void ws_key(const nox_u8 rnd[16], char *key) {
    b64(rnd, 16, key);
}

/* ---- the request ---- */
/* appends s to out at *at, never past cap - 1; 0 when it does not fit */
static int put(char *out, wire_u32 cap, wire_u32 *at, const char *s) {
    wire_u32 n = (wire_u32)strlen(s);
    if (*at + n + 1 > cap) return 0;
    memcpy(out + *at, s, n);
    *at += n;
    out[*at] = 0;
    return 1;
}

wire_u32 ws_request(char *out, wire_u32 cap, const char *host, int port, int tls, const char *path, const char *key) {
    wire_u32 at = 0;
    char num[16];
    int ok = 1;
    ok = ok && put(out, cap, &at, "GET ");
    ok = ok && put(out, cap, &at, path);
    ok = ok && put(out, cap, &at, " HTTP/1.1\r\nHost: ");
    ok = ok && put(out, cap, &at, host);
    if ((tls && port != 443) || (!tls && port != 80)) {
        sprintf(num, ":%d", port);
        ok = ok && put(out, cap, &at, num);
    }
    ok = ok && put(out, cap, &at, "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ");
    ok = ok && put(out, cap, &at, key);
    ok = ok && put(out, cap, &at, "\r\nSec-WebSocket-Version: 13\r\nUser-Agent: MareNox\r\n\r\n");
    if (!ok) {
        out[0] = 0;
        return 0;
    }
    return at;
}

/* ---- the answer ---- */
static nox_u8 low(char c) {
    return (nox_u8)((c >= 'A' && c <= 'Z') ? c + 32 : c);
}

/* the bytes of a and b are the same, ignoring case; b is 0-ended */
static int same_ci(const char *a, wire_u32 n, const char *b) {
    wire_u32 i;
    if (strlen(b) != n) return 0;
    for (i = 0; i < n; i++)
        if (low(a[i]) != low(b[i])) return 0;
    return 1;
}

/* does the value (n bytes) hold the token (0-ended, lower case) as one of its comma-separated words? */
static int has_token(const char *v, wire_u32 n, const char *tok) {
    wire_u32 i = 0, start, k, m;
    while (i <= n) {
        while (i < n && (v[i] == ' ' || v[i] == '\t' || v[i] == ',')) i++;
        start = i;
        while (i < n && v[i] != ',' && v[i] != ' ' && v[i] != '\t') i++;
        m = i - start;
        if (m && m == strlen(tok)) {
            for (k = 0; k < m && low(v[start + k]) == (nox_u8)tok[k]; k++) {
            }
            if (k == m) return 1;
        }
        i++;
    }
    return 0;
}

int ws_answer(const char *buf, wire_u32 n, const char *key, wire_u32 *used, char *why, wire_u32 why_cap) {
    wire_u32 end = 0, i, line, vs = 0, ve = 0, ne = 0;
    char accept[32];
    int got_upgrade = 0, got_connection = 0, got_accept = 0, ok;
    wire_u32 scan = n < WS_HEAD_MAX ? n : WS_HEAD_MAX;
    for (i = 0; i + 3 < scan; i++) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            end = i;
            break;
        }
    }
    if (!end) {
        if (n >= WS_HEAD_MAX) {
            strncpy(why, "The relay's answer is too long", why_cap - 1);
            why[why_cap - 1] = 0;
            return -1;
        }
        return 0;
    }
    if (n < 12 || strncmp(buf, "HTTP/1.1 101", 12) != 0 || (end > 12 && buf[12] != ' ')) {
        strncpy(why, "The relay did not switch to WebSocket", why_cap - 1);
        why[why_cap - 1] = 0;
        return -1;
    }
    ws_accept(key, accept);
    /* each header line: name, colon, value; the lines are read to the blank line */
    line = 0;
    while (1) {
        wire_u32 eol = line;
        while (eol + 1 < end + 2 && !(buf[eol] == '\r' && buf[eol + 1] == '\n')) eol++;
        if (line > 0 && line < end) {
            /* the first line is the status line, skipped */
            wire_u32 colon = line;
            while (colon < eol && buf[colon] != ':') colon++;
            ne = colon - line;
            vs = colon + 1;
            while (vs < eol && (buf[vs] == ' ' || buf[vs] == '\t')) vs++;
            ve = eol;
            while (ve > vs && (buf[ve - 1] == ' ' || buf[ve - 1] == '\t')) ve--;
            if (colon < eol) {
                if (same_ci(buf + line, ne, "upgrade")) got_upgrade = same_ci(buf + vs, ve - vs, "websocket");
                else if (same_ci(buf + line, ne, "connection")) got_connection = got_connection || has_token(buf + vs, ve - vs, "upgrade");
                else if (same_ci(buf + line, ne, "sec-websocket-accept")) got_accept = (ve - vs == strlen(accept) && memcmp(buf + vs, accept, ve - vs) == 0);
                else if (same_ci(buf + line, ne, "sec-websocket-extensions") || same_ci(buf + line, ne, "sec-websocket-protocol")) {
                    strncpy(why, "The relay asked for an extension or protocol we did not ask for", why_cap - 1);
                    why[why_cap - 1] = 0;
                    return -1;
                }
            }
        }
        if (eol >= end) break;
        line = eol + 2;
    }
    ok = got_upgrade && got_connection && got_accept;
    if (!ok) {
        strncpy(why, "The relay's WebSocket answer is wrong", why_cap - 1);
        why[why_cap - 1] = 0;
        return -1;
    }
    *used = end + 4;
    return 1;
}

/* ---- frames we send ---- */
wire_u32 ws_frame(nox_u8 *out, nox_u8 op, const nox_u8 *p, wire_u32 n, const nox_u8 mask[4]) {
    wire_u32 h = 2, i;
    out[0] = (nox_u8)(0x80 | op);
    if (n < 126) {
        out[1] = (nox_u8)(0x80 | n);
    } else if (n < 65536) {
        out[1] = 0x80 | 126;
        out[2] = (nox_u8)(n >> 8);
        out[3] = (nox_u8)n;
        h = 4;
    } else {
        out[1] = 0x80 | 127;
        out[2] = out[3] = out[4] = out[5] = 0;
        out[6] = (nox_u8)(n >> 24);
        out[7] = (nox_u8)(n >> 16);
        out[8] = (nox_u8)(n >> 8);
        out[9] = (nox_u8)n;
        h = 10;
    }
    memcpy(out + h, mask, 4);
    h += 4;
    for (i = 0; i < n; i++) out[h + i] = p[i] ^ mask[i & 3];
    return h + n;
}

/* ---- frames from the relay ---- */
void ws_in_start(struct ws_in *w, nox_u8 *msg, wire_u32 cap) {
    memset(w, 0, sizeof *w);
    w->msg = msg;
    w->cap = cap;
    w->need = 2;
}

static enum ws_event fail(struct ws_in *w, nox_u16 code, const char *text) {
    w->dead = 1;
    w->err_code = code;
    strncpy(w->err, text, sizeof w->err - 1);
    w->err[sizeof w->err - 1] = 0;
    return WS_ERROR;
}

static int valid_close(nox_u16 c) {
    return (c >= 1000 && c <= 1003) || (c >= 1007 && c <= 1011) || (c >= 3000 && c <= 4999);
}

/* a whole frame header is in hb: check it and start its payload; WS_MORE when the payload follows */
static enum ws_event frame_end(struct ws_in *w);

static enum ws_event header(struct ws_in *w) {
    const nox_u8 *h = w->hb;
    nox_u8 b0 = h[0], op = b0 & 0x0F, fin = (b0 & 0x80) != 0;
    wire_u32 len = h[1] & 0x7F;
    int control;
    if (b0 & 0x70) return fail(w, 1002, "Reserved bits are set");
    if (len == 126) {
        len = ((wire_u32)h[2] << 8) | h[3];
        if (len < 126) return fail(w, 1002, "Length not in its shortest form");
    } else if (len == 127) {
        if (h[2] & 0x80) return fail(w, 1002, "Length has its top bit set");
        if (h[2] | h[3] | h[4] | h[5]) return fail(w, 1009, "Message too long");
        len = ((wire_u32)h[6] << 24) | ((wire_u32)h[7] << 16) | ((wire_u32)h[8] << 8) | h[9];
        if (len < 65536) return fail(w, 1002, "Length not in its shortest form");
    }
    if (!(op == WS_OP_CONT || op == 0x1 || op == WS_OP_BINARY || op == WS_OP_CLOSE || op == WS_OP_PING || op == WS_OP_PONG)) {
        return fail(w, 1002, "Unknown frame type");
    }
    control = op >= 0x8;
    if (control) {
        if (!fin) return fail(w, 1002, "Control frames may not be fragmented");
        if (len > 125) return fail(w, 1002, "Control frame too long");
    } else if (op == 0x1) {
        return fail(w, 1003, "Text is not used; the relay speaks binary");
    } else if (op == WS_OP_CONT) {
        if (!w->in_message) return fail(w, 1002, "Continuation without a message");
    } else {
        if (w->in_message) return fail(w, 1002, "A new message began before the last one ended");
        w->in_message = 1;
        w->len = 0;
    }
    if (!control && len > w->cap - w->len) return fail(w, 1009, "Message too long");     /* w->len never passes cap, so no overflow */
    w->op = op;
    w->fin = fin;
    w->control = (nox_u8)control;
    w->left = len;
    w->ctl_len = 0;
    w->in_payload = 1;
    w->hb_len = 0;
    w->need = 2;
    if (len == 0) return frame_end(w);     /* an empty frame is complete at once */
    return WS_MORE;
}

/* a frame's payload is complete */
static enum ws_event frame_end(struct ws_in *w) {
    w->in_payload = 0;
    if (w->control) {
        if (w->op == WS_OP_PING) return WS_PING;
        if (w->op == WS_OP_PONG) return WS_PONG;
        if (w->ctl_len == 1) return fail(w, 1002, "A close frame of one byte");
        w->close_code = 1005;
        if (w->ctl_len >= 2) {
            nox_u16 code = (nox_u16)((w->ctl[0] << 8) | w->ctl[1]);
            if (!valid_close(code)) return fail(w, 1002, "The close code is not allowed");
            w->close_code = code;
        }
        w->dead = 1;
        return WS_CLOSE;
    }
    if (w->fin) {
        w->in_message = 0;
        return WS_MESSAGE;
    }
    return WS_MORE;
}

enum ws_event ws_in_push(struct ws_in *w, const nox_u8 *p, wire_u32 n, wire_u32 *used) {
    wire_u32 i = 0;
    enum ws_event ev;
    *used = 0;
    if (w->dead) return WS_ERROR;
    while (i < n) {
        if (!w->in_payload) {
            w->hb[w->hb_len++] = p[i++];
            if (w->hb_len == 2) {
                nox_u8 l7 = w->hb[1] & 0x7F;
                if (w->hb[1] & 0x80) {
                    *used = i;
                    return fail(w, 1002, "The relay sent a masked frame");
                }
                w->need = l7 == 126 ? 4 : l7 == 127 ? 10 : 2;
            }
            if (w->hb_len == w->need) {
                ev = header(w);
                if (ev != WS_MORE) {
                    *used = i;
                    return ev;
                }
            }
            continue;
        }
        {
            wire_u32 take = w->left < n - i ? w->left : n - i;
            if (w->control) {
                memcpy(w->ctl + w->ctl_len, p + i, take);
                w->ctl_len += take;
            } else {
                memcpy(w->msg + w->len, p + i, take);
                w->len += take;
            }
            i += take;
            w->left -= take;
        }
        if (w->left == 0) {
            ev = frame_end(w);
            if (ev != WS_MORE) {
                *used = i;
                return ev;
            }
        }
    }
    *used = i;
    return WS_MORE;
}
