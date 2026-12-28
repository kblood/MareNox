/* Made by core/missions.py from missions/: do not edit. */
#ifndef NOX_MISSIONS_H
#define NOX_MISSIONS_H
#include "nox_types.h"

static const nox_u8 msn_rules_quorum_1[86] = {
    0, 1, 0, 0, 40, 0, 0, 0, 90, 1, 12, 0, 0, 1, 0, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    2, 200, 0, 0, 0, 0, 0, 1, 208, 2, 0, 0, 0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 0, 0,
    12, 26, 240, 1, 6, 255, 25, 30, 0, 4, 1, 0, 23, 24, 0, 6, 3, 0, 0, 0, 60, 6, 4, 0,
    0, 0, 210, 6, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_quorum_1[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 114, 46,
    46, 114, 114, 114, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46,
    46, 46, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 100, 100, 100, 100, 100, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100,
    100, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 46, 46, 115, 115, 46, 46, 46,
    46, 46, 46, 46, 100, 100, 100, 100, 100, 46, 46, 115, 115, 46, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-1: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_1[] = {
    "Raise a hive on the dark sand.|Bank 200 helium in 12 minutes.", "Rejs en bistade p\303\245 m\303\270rk sand.|F\303\245 200 helium i banken p\303\245 12 min.",
    "Two hundred helium in the bank.|We count it.", "200 helium i banken.|Vi t\303\246ller det.",
    "The count is short.|We count again.", "T\303\246llingen er for lav.|Vi t\303\246ller igen.",
    "A Mandate hauler comes up south.|It takes sand at the field's edge.|Nothing here can stop it yet.", "En h\303\270ster fra Mandatet kommer op.|Den tager sand ved marken.|Intet her kan stoppe den endnu.",
    "The south rows are dust now.|The hauler has taken them.|Work the north half.", "De sydligste r\303\246kker er st\303\270v nu.|H\303\270steren har taget dem.|Arbejd p\303\245 den nordlige halvdel.",
    "The shadow is on the field's south.|Petals give nothing in it.|Motes see one tile less.", "Skyggen er nu p\303\245 markens syd.|Solblade giver intet der.|Fnuggene ser et felt mindre.",
    0};
/* by side * 6 + number; 0: not made yet */
static const nox_u8 *const nox_msn_rules[18] = {msn_rules_quorum_1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
/* by side * 6 + number; 0: not made yet */
static const nox_u8 *const nox_msn_map[18] = {msn_map_quorum_1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
/* by side * 6 + number; 0: not made yet */
static const char *const *const nox_msn_words[18] = {msn_words_quorum_1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

#endif
