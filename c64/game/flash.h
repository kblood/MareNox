/* The flash chips of the cartridge: reads, and the driver in flashdrv.s (bank 47, copied to $0200 while it is used).
 * The chip at $8000 (ROML) is written; its sector is 64 KB, 8 banks of 8 KB. Each call of the driver takes some 100 cycles
 * and a byte about 20 more; a sector takes about a second. Write only where the chip is erased ($FF), as it can only clear
 * bits. The driver's place $0200-$02EF and mailbox $02F0-$02FF are backed up in the save overlay, or at $C000 in the
 * test firmware. IRQs are masked during each write in the game and for the whole call series in the test firmware.
 * Call flash_load before, and flash_unload after, a series of calls. */
#ifndef FLASH_H
#define FLASH_H
#include <stdbool.h>
#include <stdint.h>

#define FLASH_DRV_BANK 47          /* build.py puts the driver here, after the game's banks */
#define FLASH_DRV_SIZE 240         /* $0200 to $02EF: the rti and the code (padded), the mailbox is $02F0 to $02FF */
#define FLASH_BOX ((volatile uint8_t *)0x02F0)

/* what the cartridge holds: n bytes (1 to 255) of a bank, from $8000 or above (flash.s) */
void flash_read(void *to, uint8_t bank, uint16_t at, uint8_t n);
void flash_irq_off(void);
void flash_irq_back(void);

/* install and remove the flash driver, preserving the memory it uses */
void flash_load(void);
void flash_unload(void);

/* one byte at `off` (0 to $1FFF) of `bank`, or a whole sector of 8 banks from `bank` (the first of it); true when done */
bool flash_program(uint8_t bank, uint16_t off, uint8_t value);
bool flash_erase(uint8_t bank);
#endif
