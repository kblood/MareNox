/* The host's stand-in for the cartridge's calls into the computer (c64/game/ai_rom.h), so that ai.c builds with -DNOX_AI_ROM
 * on the PC: the computer's decisions are called as the cartridge calls them, and the rules are called directly. */
#include "nox_int.h"
#include "nox.h"

void ai_tick_rom(u8 slot);
void try_place(u8 slot, u8 kind);
u8 clear_boulder(u8 u, u8 x, u8 y);
void airlift(u8 slot, u8 x, u8 y);
void send_whisper(u8 u, u8 x, u8 y);

void ai_tick(u8 slot)
{
    ai_tick_rom(slot);
}

u8 ai_ram_nox_make(u8 b, u8 kind)
{
    return (u8)nox_make(b, kind);
}

u8 ai_ram_nox_fire(u8 b, u8 x, u8 y)
{
    return (u8)nox_fire(b, x, y);
}

u8 ai_ram_random8(void)
{
    return random8();
}

u8 ai_ram_see_ever(u8 slot, u8 cell)
{
    return see_ever(slot, cell);
}

u8 ai_ram_shaft_near(u8 slot, u8 x, u8 y)
{
    return shaft_near(slot, x, y);
}

u8 ai_ram_clear_boulder(u8 u, u8 x, u8 y)
{
    return clear_boulder(u, x, y);
}

void ai_ram_unit_goto(u8 u, u8 mode, u8 x, u8 y)
{
    unit_goto(u, mode, x, y);
}

void ai_ram_unit_send(u8 u, u8 mode, u8 x, u8 y)
{
    unit_send(u, mode, x, y);
}

void ai_ram_try_place(u8 slot, u8 kind)
{
    try_place(slot, kind);
}

void ai_ram_airlift(u8 slot, u8 x, u8 y)
{
    airlift(slot, x, y);
}

void ai_ram_send_whisper(u8 u, u8 x, u8 y)
{
    send_whisper(u, x, y);
}
