/* The head and the end of a report. The records between them come from net.c as the war runs. */
#include "report.h"

static const nox_u8 report_magic[8] = { 'N', 'O', 'X', 'J', 'R', 'N', 'L', '1' };

nox_u16 net_report_head(nox_u8 *p, net_u32 fingerprint) {
    nox_u8 i;
    for (i = 0; i < 8; i++) p[i] = report_magic[i];
    for (i = 0; i < 4; i++) p[8 + i] = (nox_u8)((fingerprint >> (8 * i)) & 0xFF);   /* low byte first; a long is at least 32 bits */
    return 12;
}

void net_report_end(struct net *n) {
    nox_u8 rec[14];
    nox_u8 x;
    net_u32 v;
    if (!n->war->keep) return;
    rec[0] = NET_REC_PROGRESS;
    rec[1] = 3;                         /* count 3: the next step of each seat, then the steps the war has run (a film ends there) */
    for (x = 0; x < 2; x++) {
        v = n->seat[x].next;
        rec[2 + 4 * x] = (nox_u8)(v & 0xFF);
        rec[3 + 4 * x] = (nox_u8)((v >> 8) & 0xFF);
        rec[4 + 4 * x] = (nox_u8)((v >> 16) & 0xFF);
        rec[5 + 4 * x] = (nox_u8)((v >> 24) & 0xFF);
    }
    v = n->step;
    rec[10] = (nox_u8)(v & 0xFF);
    rec[11] = (nox_u8)((v >> 8) & 0xFF);
    rec[12] = (nox_u8)((v >> 16) & 0xFF);
    rec[13] = (nox_u8)((v >> 24) & 0xFF);
    n->war->keep(n->who, rec, 14);
    rec[0] = NET_REC_END;
    n->war->keep(n->who, rec, 1);
}
