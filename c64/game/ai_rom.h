/* Only the C64 AI decision routines run with the cartridge mapped in. */
#ifndef AI_ROM_H
#define AI_ROM_H

#define AI_ROM __attribute__((noinline, section(".ai")))
#define AI_PLACE
#define AI_TAB __attribute__((section(".ai.tab")))  /* the tables the AI code reads: in its ROM */
#define AI_CALL(name) ai_ram_##name
#define ai_tick ai_tick_rom

u8 ai_ram_nox_make(u8 b, u8 kind);
u8 ai_ram_nox_fire(u8 b, u8 x, u8 y);
u8 ai_ram_random8(void);
u8 ai_ram_see_ever(u8 slot, u8 cell);
u8 ai_ram_shaft_near(u8 slot, u8 x, u8 y);
u8 ai_ram_clear_boulder(u8 u, u8 x, u8 y);
void ai_ram_unit_goto(u8 u, u8 mode, u8 x, u8 y);
void ai_ram_unit_send(u8 u, u8 mode, u8 x, u8 y);
void ai_ram_try_place(u8 slot, u8 kind);
void ai_ram_airlift(u8 slot, u8 x, u8 y);
void ai_ram_send_whisper(u8 u, u8 x, u8 y);

#endif
