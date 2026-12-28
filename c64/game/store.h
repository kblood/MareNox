/* Records in the cartridge's two save sectors (store.c). A record is a kind, a running number, its payload and a checksum.
 * The newest whole record of a kind wins. A save is streamed: store_begin, then store_piece as often as needed, then
 * store_end. The flash driver is in place from begin to end. Its calling code controls interrupt masking and backs up
 * the memory the driver uses (flash.c). */
#ifndef STORE_H
#define STORE_H
#include <stdint.h>

#define STORE_KIND_SAVE 1           /* a war, as core/save.c writes it */
#define STORE_KIND_PROGRESS 2       /* the campaign's progress and the settings: a few bytes */
#define STORE_MISSING (-1)
#define STORE_DAMAGED (-2)

/* Begins a record of kind with n bytes. Returns 1 when the chips are ready for it, 0 when they are not. */
uint8_t store_begin(uint8_t kind, uint16_t n);
/* Writes the next n bytes of the record. Returns 1 while all of it went in. */
uint8_t store_piece(const void *data, uint16_t n);
/* Stores the complement of each byte so that zero-filled regions need no flash programming. */
uint8_t store_piece_inverted(const void *data, uint16_t n);
/* Writes the checksum: the record is whole from here on. Returns 1 when all of it went in. */
uint8_t store_end(void);
/* All of it at once: begin, piece, end. */
uint8_t store_put(uint8_t kind, const void *data, uint16_t n);

/* Reads the newest whole record of kind: its length, STORE_MISSING or STORE_DAMAGED. The payload is then read with
 * store_read_piece, which gives at most n bytes and returns how many it gave. */
int16_t store_read_begin(uint8_t kind);
uint16_t store_read_piece(void *buf, uint16_t n);
/* Copies the newest whole record of kind into buf (at most max bytes). Returns its length, or -1 when there is none
 * (or it is longer than max). */
int store_get(uint8_t kind, void *buf, uint16_t max);
#endif
