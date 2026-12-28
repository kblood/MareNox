/* The flash driver's place and mailbox: the driver is copied from its bank to $0200, with what lies there kept at $C000. */
#include "flash.h"

#define DRIVER ((void (*)(void))0x0201)     /* $0200 is an rti: see flashdrv.s */
#define KEPT ((volatile uint8_t *)0xC000)
#define PLACE ((volatile uint8_t *)0x0200)

void flash_load(void)
{
    uint16_t i, n;
    flash_irq_off();
    for (i = 0; i < 256; i++) KEPT[i] = PLACE[i];
    for (i = 0; i < FLASH_DRV_SIZE; i += n) {
        n = FLASH_DRV_SIZE - i;
        if (n > 128) n = 128;
        flash_read((void *)(0x0200 + i), FLASH_DRV_BANK, (uint16_t)(0x8000 + i), (uint8_t)n);
    }
}

void flash_unload(void)
{
    uint16_t i;
    for (i = 0; i < 256; i++) PLACE[i] = KEPT[i];
    flash_irq_back();
}

static bool run(uint8_t op, uint8_t bank, uint16_t off, uint8_t value)
{
    FLASH_BOX[0] = op;
    FLASH_BOX[1] = 0x80;
    FLASH_BOX[2] = bank;
    FLASH_BOX[3] = (uint8_t)off;
    FLASH_BOX[4] = (uint8_t)(off >> 8);
    FLASH_BOX[5] = value;
    FLASH_BOX[6] = 1;
    DRIVER();
    return FLASH_BOX[6] == 0;
}

bool flash_program(uint8_t bank, uint16_t off, uint8_t value)
{
    return run(1, bank, off, value);
}

bool flash_erase(uint8_t bank)
{
    return run(2, bank, 0, 0xFF);
}
