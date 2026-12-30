/* Plays a recorded war (a journal, net/net.h) natively and prints the checksum every 10 steps. Usage: play JOURNAL
 * Output, the same as play.js (WebAssembly) prints for the same file: "step S sum XXXX won W", sum in hex, the winner as a number. */
#include <stdio.h>
#include "war.h"
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

int main(int argc, char **argv)
{
    FILE *f;
    nox_u8 *in = war_in_ptr();
    war_u32 n;
    nox_u16 k, i;
    nox_u16 *o = war_out_ptr();
    if (argc != 2) {
        fprintf(stderr, "usage: play JOURNAL\n");
        return 2;
    }
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);     /* the same lines (\n) as on every other system */
#endif
    f = fopen(argv[1], "rb");
    if (!f) {
        fprintf(stderr, "no such file: %s\n", argv[1]);
        return 2;
    }
    n = (war_u32)fread(in, 1, WAR_IN, f);
    fclose(f);
    k = war_run(n);
    if (war_rules_differ()) {
        fprintf(stderr, "warning: %s was made with another rules fingerprint; its sums may differ\n", argv[1]);
    }
    if (war_refused()) {
        fprintf(stderr, "warning: %u orders refused by link_do\n", (unsigned)war_refused());
    }
    if (!k) {
        if (war_sum_bad()) {
            fprintf(stderr, "a 32-bit sum of the journal differs, or is not checked (its step is one the war does not check): step %lu: %s\n", war_sum_at(), argv[1]);
        }
        fprintf(stderr, "not a war this program can play: %s\n", argv[1]);
        return 1;
    }
    for (i = 0; i < k; i++) {
        printf("step %u sum %04x won %u\n", (unsigned)o[3 * i], (unsigned)o[3 * i + 1], (unsigned)o[3 * i + 2]);
    }
    return 0;
}
