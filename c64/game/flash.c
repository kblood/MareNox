/* Keep the picture tables under the flash driver's $0200 mailbox and use a replacement EasyAPI when present. */
#include "flash.h"

#define DRIVER ((void (*)(void))0x0201)     /* $0200 is an rti: see flashdrv.s */
#ifdef SAVE_OVERLAY
static volatile uint8_t kept[256];
static bool eapi;
bool eapi_init(void);
bool eapi_run(void);
#define KEPT kept

static void eapi_copy(uint16_t at)
{
    uint16_t i;
    for (i = 0; i < 0x300; i += 128) {
        flash_read((void *)(0x1000 + i), 0, (uint16_t)(at + i), 128);
    }
}
#else
#define KEPT ((volatile uint8_t *)0xC000)
#endif
#define PLACE ((volatile uint8_t *)0x0200)

void flash_load(void)
{
    uint16_t i, n;
    flash_irq_off();
    for (i = 0; i < 256; i++) KEPT[i] = PLACE[i];
#ifdef SAVE_OVERLAY
    flash_read((void *)FLASH_BOX, 0, 0xB814, 2);
    if (FLASH_BOX[0] != 0x38 || FLASH_BOX[1] != 0x60) { /* untouched slot: SEC, RTS */
        PLACE[0] = 0x40;              /* RTI for the save bank's Ultimax NMI vector */
        eapi_copy(0xB800);
        eapi = eapi_init();
        if (eapi) {
            flash_irq_back();
            return;
        }
        eapi_copy(0x8800);
    }
#endif
    for (i = 0; i < FLASH_DRV_SIZE; i += n) {
        n = FLASH_DRV_SIZE - i;
        if (n > 128) n = 128;
        flash_read((void *)(0x0200 + i), FLASH_DRV_BANK, (uint16_t)(0x8000 + i), (uint8_t)n);
    }
#ifdef SAVE_OVERLAY
    flash_irq_back();
#endif
}

void flash_unload(void)
{
    uint16_t i;
#ifdef SAVE_OVERLAY
    flash_irq_off();
    if (eapi) eapi_copy(0x8800);
#endif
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
#ifdef SAVE_OVERLAY
    flash_irq_off();
    if (eapi) {
        bool ok = eapi_run();
        flash_irq_back();
        return ok;
    }
#endif
    DRIVER();
#ifdef SAVE_OVERLAY
    flash_irq_back();
#endif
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
