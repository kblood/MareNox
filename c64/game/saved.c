/* The save overlay, entered at $2800. No calls into the covered game code. */
#include "saved.h"
#include "store.h"
#include "nox_int.h"
#include "save.h"
#include "mission.h"

#define VERSION 1

extern const struct save_field nox_state_fields[], way_state_fields[], ai_state_fields[], mission_state_fields[];
static const struct save_field *const fields[] = {
    nox_state_fields, way_state_fields, ai_state_fields, mission_state_fields
};

void nox_state(save_fn h)
{
    u8 i;
    for (i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
        const struct save_field *f = fields[i];
        for (; f->bytes; f++) {
            h(f->p, f->bytes, 1);
        }
    }
}

u8 mission_nr(void)
{
    return saved.war < FREE_WAR ? (u8)(6 * saved.side + saved.war) : NOX_NONE;
}

static void write_bytes(const void *p, u16 n) { store_piece_inverted(p, n); }

static u16 read_bytes(void *p, u16 n)
{
    u8 *b = p;
    u16 given = store_read_piece(p, n), i;
    for (i = 0; i < given; i++) {
        b[i] ^= 0xFF;
    }
    return given;
}

static u8 read_war(void)
{
    int n = store_read_begin(STORE_KIND_SAVE);
    if (n == STORE_MISSING) {
        return SAVE_NONE;
    }
    if (n < (int)sizeof(saved) || store_read_piece(&saved, sizeof(saved)) != sizeof(saved)) {
        return SAVE_BAD;
    }
    if (saved.version != VERSION) {
        return SAVE_VERSION;
    }
    if (saved.side >= 3 || saved.war >= FREE_WAR + N_MAPS || saved.x > VX_MAX || saved.y > VY_MAX ||
        saved.mood > 1 || saved.sec > 10 || saved.radio_nr >= 28) {
        return SAVE_BAD;
    }
    return SAVE_OK;
}

__attribute__((section(".saveentry"))) u8 save_entry(u8 command)
{
    u8 r;
    if (command == SAVE_WAR) {
        saved.version = VERSION;
        if (store_begin(STORE_KIND_SAVE, CORE_SAVE_BYTES + sizeof(saved))) {
            store_piece(&saved, sizeof(saved));
            nox_save(write_bytes);
        }
        return store_end() ? SAVE_OK : SAVE_NO_CHIP;
    }
    if (command == SAVE_PROGRESS) {
        progress.version = VERSION;
        return store_put(STORE_KIND_PROGRESS, &progress, sizeof(progress)) ? SAVE_OK : SAVE_NO_CHIP;
    }
    if (command == SAVE_LOOK) {
        Progress p;
        if (store_get(STORE_KIND_PROGRESS, &p, sizeof(p)) == sizeof(p) &&
            p.version == VERSION && p.lang <= 1 && p.level <= 2 &&
            p.won[0] <= 6 && p.won[1] <= 6 && p.won[2] <= 6) {
            progress = p;
        }
    }
    r = read_war();
    if (r != SAVE_OK || command != SAVE_LOAD) {
        return command == SAVE_LOAD && r == SAVE_NONE ? SAVE_BAD : r;
    }
    r = nox_load(read_bytes);
    if (r == NOX_SAVE_VERSION || r == NOX_SAVE_SIZE || r == NOX_SAVE_MISSION) {
        return SAVE_VERSION;
    }
    return !r && g_side[ME] == saved.side && g_mission == (saved.war < FREE_WAR) ? SAVE_OK : SAVE_BAD;
}
