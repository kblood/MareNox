/* Reports: a war written to a file that can be played again (net_film). The records come from the keep callback during the war;
 * these two functions finish a report. A file is the head (net_report_head), then the records, the progress and the end. */
#ifndef NOX_NET_REPORT_H
#define NOX_NET_REPORT_H
#include "net.h"

/* Writes the head of a journal file at p (12 bytes: "NOXJRNL1" and the fingerprint, low byte first). Gives the bytes written. */
nox_u16 net_report_head(nox_u8 *p, net_u32 fingerprint);
/* Gives the records that end a report to war.keep: the progress (the next step of each seat) and the end. Call it once. */
void net_report_end(struct net *n);

#endif
