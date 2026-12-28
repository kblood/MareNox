/* Records in the cartridge's two save sectors (store.c). A record is a kind, a running number, its payload and a checksum.
 * The newest whole record wins. Keep to one kind for the saved state: the newest record of ANY kind is kept when a sector is
 * erased, so an older record of another kind in the other sector would go. */
#ifndef STORE_H
#define STORE_H
#include <stdint.h>

#define STORE_KIND_SAVE 1

/* Writes a record of `kind` with n bytes from `data`. Returns 1 when the chip took it all, 0 when a byte did not program. */
uint8_t store_put(uint8_t kind, const uint8_t *data, uint16_t n);

/* Copies the newest whole record of `kind` into buf (at most max bytes). Returns its length, or -1 when there is none
 * (or it is longer than max). */
int store_get(uint8_t kind, uint8_t *buf, uint16_t max);
#endif
