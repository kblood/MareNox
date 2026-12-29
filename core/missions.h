/* Made by core/missions.py from missions/: do not edit. */
#ifndef NOX_MISSIONS_H
#define NOX_MISSIONS_H
#include "nox_types.h"

static const nox_u8 msn_rules_quorum_1[152] = {
    0, 1, 0, 0, 50, 0, 0, 0, 56, 1, 12, 0, 0, 1, 0, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    2, 200, 0, 0, 0, 0, 0, 1, 192, 1, 0, 0, 0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 0, 0,
    4, 26, 40, 6, 3, 0, 0, 0, 60, 6, 4, 0, 0, 0, 30, 6, 6, 0, 0, 0, 50, 6, 5, 0,
    0, 0, 60, 1, 6, 255, 24, 29, 0, 4, 1, 0, 21, 23, 0, 6, 8, 0, 0, 0, 60, 10, 0, 0,
    16, 24, 0, 10, 0, 0, 18, 24, 0, 10, 0, 0, 20, 24, 0, 10, 0, 0, 22, 24, 0, 10, 0, 0,
    24, 24, 0, 10, 0, 0, 26, 24, 0, 6, 9, 0, 0, 0, 60, 6, 7, 0, 0, 0, 30, 6, 10, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_quorum_1[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 46,
    46, 46, 46, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 46, 46,
    46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-1: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_1[] = {
    "A hive on dust by the dark sand.|Motes bank helium: 200 before|the clock is at 0.", "En bistade p\303\245 st\303\270v ved m\303\270rkt sand.|St\303\270vfnuggene samler 200 helium|f\303\270r uret er nul.",
    "Two hundred helium in the bank.|We count it.", "200 helium i banken.|Vi t\303\246ller det.",
    "The count is short.|We count again.", "T\303\246llingen er for lav.|Vi t\303\246ller igen.",
    "Hive inside the core's signal.|Field beyond it, on dark sand.|The hive makes three motes.", "Bistaden inden for kernens signal.|Marken uden for, p\303\245 m\303\270rkt sand.|Bistaden laver tre st\303\270vfnug.",
    "Beyond the signal, motes are slow.|Three motes: each carries 6 sand.|Each 4 sand is 1 helium.", "Uden signal g\303\245r st\303\270vfnug langsomt.|Tre st\303\270vfnug: hvert b\303\246rer 6 sand.|Pr. 4 sand er der 1 helium.",
    "Field: 12 x 8 tiles of dark sand.|Keep the motes on it.|Helium is what we bank.", "Marken: 12 x 8 felter m\303\270rkt sand.|Hold st\303\270vfnuggene p\303\245 den.|Helium er det, banken t\303\246ller.",
    "The core makes 20 power.|A hive uses 8. Petals make 24.|Petals give nothing in the shadow.", "Kernen laver 20 str\303\270m.|Bistaden bruger 8. Solblade 24.|Solblade giver intet i skyggen.",
    "The hauler still stands on the edge.|Count the north half, and fast.", "H\303\270steren st\303\245r stadig ved kanten.|T\303\246l den nordlige halvdel, hurtigt.",
    "A Mandate hauler comes up south.|It takes sand at the field's edge.|Nothing here can stop it yet.", "En h\303\270ster fra Mandatet kommer op.|Den tager sand ved marken.|Intet her kan stoppe den endnu.",
    "The south rows are dust now.|The hauler has taken them.|Work the north half.", "De sydligste r\303\246kker er st\303\270v nu.|H\303\270steren har taget dem.|Arbejd p\303\245 den nordlige halvdel.",
    "The shadow is on the south edge now.|Petals give nothing in it.|Motes see one tile less.", "Skyggen er nu ved sydkanten.|Solblade giver intet der.|St\303\270vfnuggene ser et felt mindre.",
    0};
/* the goal of quorum-1: English, Danish */
static const char *const msn_goal_quorum_1[] = {
    "200 helium before the clock is at 0", "200 helium før uret er nul", 0};
static const nox_u8 msn_rules_quorum_2[284] = {
    0, 1, 2, 0, 40, 0, 0, 0, 120, 1, 92, 0, 0, 7, 0, 0, 24, 37, 50, 0, 3, 0, 0, 0,
    6, 1, 0, 0, 0, 0, 1, 192, 3, 0, 0, 0, 0, 1, 200, 3, 0, 0, 0, 4, 1, 1, 0, 0,
    0, 0, 0, 2, 0, 0, 24, 4, 0, 2, 8, 1, 2, 12, 0, 2, 3, 2, 24, 12, 0, 1, 0, 255,
    24, 12, 0, 1, 0, 255, 24, 12, 0, 1, 0, 255, 24, 12, 0, 1, 0, 255, 24, 12, 0, 1, 6, 255,
    2, 12, 0, 1, 6, 255, 2, 12, 0, 1, 7, 255, 2, 12, 0, 1, 7, 255, 2, 12, 60, 6, 3, 0,
    0, 0, 90, 6, 4, 0, 0, 0, 30, 2, 10, 3, 18, 22, 120, 6, 5, 0, 0, 0, 0, 1, 12, 255,
    12, 16, 30, 6, 6, 0, 0, 0, 30, 6, 8, 0, 0, 0, 60, 2, 11, 4, 2, 15, 60, 6, 7, 0,
    0, 0, 120, 1, 7, 255, 2, 17, 0, 1, 7, 255, 2, 17, 0, 1, 7, 255, 2, 17, 0, 1, 7, 255,
    2, 17, 0, 12, 2, 0, 24, 12, 0, 6, 9, 0, 0, 0, 180, 1, 7, 255, 2, 17, 0, 1, 7, 255,
    2, 17, 0, 1, 7, 255, 2, 17, 0, 1, 7, 255, 2, 17, 0, 12, 2, 0, 24, 12, 60, 1, 7, 255,
    2, 17, 0, 1, 7, 255, 2, 17, 0, 1, 7, 255, 2, 17, 0, 12, 2, 0, 24, 12, 60, 1, 7, 255,
    2, 17, 0, 1, 7, 255, 2, 17, 0, 12, 2, 0, 24, 12, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_quorum_2[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 46,
    46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    114, 114, 114, 114, 114, 46, 46, 115, 115, 115, 115, 115, 46, 46, 46, 46, 114, 114, 114, 114, 114, 46, 46, 115,
    115, 115, 115, 115, 46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46,
    114, 114, 114, 114, 46, 46, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 100, 100,
    100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 114, 114, 46, 46, 100, 100, 100, 100,
    100, 100, 100, 46, 46, 46, 46, 46, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-2: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_2[] = {
    "Build a foundry on dust by the hive.|Destroy every Mandate building.|Keep them down until the clock is 0.", "Byg et st\303\270beri p\303\245 st\303\270v ved bistaden.|\303\230del\303\246g alle Mandatets bygninger.|Hold dem nede til uret er nul.",
    "Their three buildings are gone.|We count zero Mandate buildings.", "Deres tre bygninger er v\303\246k.|Vi t\303\246ller nul Mandatbygninger.",
    "The core falls.|Or time runs out with one standing.", "Kernen falder.|Eller tiden er ude, mens en st\303\245r.",
    "Sparks swarm: keep three together.|Fast beats long, long beats heavy,|heavy beats fast. Learn that first.", "Gnister i flok: hold tre sammen.|Hurtig sl\303\245r lang, lang sl\303\245r tung,|tung sl\303\245r hurtig. L\303\246r det f\303\270rst.",
    "The Mandate's refinery goes up.|It is their store of sand.|Take it down: it counts for them.", "Mandatets raffinaderi bygges nu.|Det er deres lager af sand.|Tag det: det t\303\246ller for dem.",
    "Something digs under the field.|Nothing is seen. No cause counted.|The motes come back light.", "Noget graver under marken.|Intet ses. Ingen \303\245rsag t\303\246lles.|St\303\270vfnuggene kommer halvtomme hjem.",
    "Sand goes missing under the field.|A borer takes it from 2 tiles off.|Find it, and shoot it.", "Sand forsvinder under marken.|En bor tager den fra 2 felter v\303\246k.|Find den, og skyd den.",
    "The barracks is on the west edge.|Its troopers come out in fours.|Stilts first, sparks behind them.", "Kasernen st\303\245r ved vestkanten.|Dens astronauter kommer ud i fire.|Stylter f\303\270rst, gnister bagved.",
    "Next: the barracks, west edge.|Stilts hold the front.|Sparks shoot from behind them.", "N\303\246st: kasernen ved vestkanten.|Stylter holder forfronten.|Gnister skyder bagved.",
    "Four troopers march for the hive.|They count the hive as a target.|Keep the sparks together.", "Fire astronauter g\303\245r mod bistaden.|De t\303\246ller bistaden som m\303\245l.|Hold gnisterne samlet.",
    0};
/* the goal of quorum-2: English, Danish */
static const char *const msn_goal_quorum_2[] = {
    "No Mandate base until the clock is at 0", "Intet Mandat, til uret er nul", 0};
static const nox_u8 msn_rules_quorum_3[152] = {
    0, 1, 2, 0, 0, 0, 0, 0, 75, 250, 0, 0, 0, 0, 0, 0, 24, 31, 44, 0, 2, 0, 0, 0,
    5, 15, 3, 27, 22, 0, 0, 1, 88, 2, 0, 0, 0, 4, 1, 1, 0, 0, 0, 0, 0, 1, 4, 0,
    11, 9, 0, 1, 1, 1, 11, 9, 0, 1, 1, 2, 11, 9, 0, 1, 2, 3, 11, 9, 0, 1, 7, 255,
    24, 14, 0, 2, 17, 4, 20, 4, 0, 2, 17, 5, 20, 24, 40, 6, 3, 0, 0, 0, 40, 6, 5, 0,
    0, 0, 40, 6, 4, 0, 0, 0, 0, 1, 13, 255, 20, 4, 0, 12, 2, 0, 27, 22, 80, 1, 7, 255,
    20, 24, 0, 1, 7, 255, 20, 4, 0, 12, 2, 0, 27, 22, 0, 6, 7, 0, 0, 0, 180, 6, 6, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_quorum_3[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 98, 98,
    98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 98, 46, 99, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 98, 46, 46, 46, 98, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46,
    46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 98, 46, 99, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 98, 46, 46, 46, 98, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 98, 98,
    98, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 98, 98,
    46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-3: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_3[] = {
    "Go round the rim's end to the east.|Get the watcher and two out there.|Keep it alive. Hold the exit 200 s.", "G\303\245 rundt om randens ende mod \303\270st.|F\303\245 \303\230je og to andre ud der.|\303\230je m\303\245 ikke d\303\270. Hold udgangen 200 s.",
    "The watcher and two are out.|East, past the rim.", "\303\230je og to andre er ude.|Mod \303\270st, forbi randen.",
    "The watcher is lost.|Or the clock runs out first.", "\303\230je er tabt.|Eller uret l\303\270ber ud f\303\270rst.",
    "The watcher sees 9 tiles round it.|Hover crosses the rim; legs cannot.|Exit: east of the rim, south part.", "\303\230jet ser 9 felter om sig.|Sv\303\246v over randen. Ben kan ikke.|Udgang: \303\270st for randen, syd.",
    "A rider comes up out of shaft 3.|It is fast, and goes for the exit.|Let the sparks meet it there.", "En rytter kommer op af skakt 3.|Den er hurtig, mod udgangen.|Lad gnisterne m\303\270de den der.",
    "A trooper stands north of the path.|Sparks shoot it. The watcher waits.", "En astronaut st\303\245r nord for stien.|Gnister skyder den; \303\230je bliver bag.",
    "The watcher and two reach the exit.|Hold them there for 200 s.|Then the watcher and two are out.", "\303\230je og to st\303\245r nu ved udgangen.|Hold dem der i 200 s.|S\303\245 er \303\230je og to ude.",
    "Two troopers rise: shafts 3 and 4.|They come to the exit too.|Hold it until they are down.", "To astronauter fra skakt 3 og 4.|De kommer ogs\303\245 til udgangen.|Hold den, til de er nede.",
    0};
/* the goal of quorum-3: English, Danish */
static const char *const msn_goal_quorum_3[] = {
    "Watcher and 2 out before the clock is 0", "Øje og to ud, før uret er nul", 0};
static const nox_u8 msn_rules_quorum_4[350] = {
    0, 1, 2, 0, 40, 0, 0, 0, 120, 1, 6, 0, 0, 0, 0, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    1, 192, 3, 0, 0, 0, 0, 1, 200, 3, 0, 0, 0, 4, 3, 1, 0, 0, 0, 0, 0, 2, 1, 0,
    8, 18, 0, 2, 1, 1, 16, 18, 0, 2, 2, 2, 10, 20, 0, 2, 2, 3, 18, 20, 0, 1, 2, 255,
    14, 28, 0, 1, 2, 255, 14, 28, 0, 1, 2, 255, 14, 28, 0, 1, 3, 255, 14, 28, 0, 1, 3, 255,
    14, 28, 0, 1, 1, 255, 14, 28, 0, 1, 1, 255, 14, 28, 0, 4, 1, 0, 14, 28, 0, 1, 4, 255,
    14, 28, 0, 1, 5, 255, 14, 28, 0, 4, 1, 0, 14, 28, 0, 6, 3, 0, 0, 0, 150, 6, 4, 0,
    0, 0, 0, 1, 8, 255, 2, 28, 0, 1, 7, 255, 2, 28, 0, 4, 2, 0, 12, 18, 50, 6, 5, 0,
    0, 0, 0, 1, 13, 255, 16, 18, 0, 5, 1, 0, 0, 0, 40, 6, 6, 0, 0, 0, 0, 1, 11, 255,
    28, 4, 0, 1, 7, 255, 28, 4, 0, 1, 7, 255, 28, 4, 0, 4, 2, 0, 12, 18, 80, 6, 7, 0,
    0, 0, 10, 1, 7, 255, 2, 28, 0, 1, 7, 255, 2, 28, 0, 4, 1, 0, 2, 28, 70, 6, 8, 0,
    0, 0, 0, 12, 2, 0, 12, 18, 60, 6, 9, 0, 0, 0, 0, 1, 13, 255, 8, 18, 0, 5, 0, 0,
    0, 0, 100, 6, 10, 0, 0, 0, 40, 1, 8, 255, 2, 28, 0, 5, 0, 0, 0, 0, 120, 1, 7, 255,
    2, 28, 0, 1, 7, 255, 2, 28, 0, 4, 1, 0, 2, 28, 120, 6, 12, 0, 0, 0, 0, 12, 2, 0,
    16, 18, 20, 6, 13, 0, 0, 0, 0, 1, 13, 255, 8, 18, 0, 5, 0, 0, 0, 0, 40, 6, 11, 0,
    0, 0, 0, 12, 2, 0, 16, 18, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_quorum_4[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 115, 115, 115, 115, 46, 46, 46, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 46, 46,
    114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-4: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_4[] = {
    "Keep masts 1 and 2 standing.|Petals by the masts make power.|Hold until the clock is at 0.", "Hold mast 1 og 2 st\303\245ende.|Solblade ved masterne giver str\303\270m.|Hold til uret er nul.",
    "Mast 1 and 2 stand at dawn.|The signal holds. We count it.", "Mast 1 og 2 st\303\245r ved daggry.|Signalet holder. Vi t\303\246ller det.",
    "Mast 1 or 2 is lost.|The signal is lost with it.", "Mast 1 eller 2 er tabt.|Signalet g\303\245r tabt med den.",
    "Keep the army between masts 1 and 2.|Petals by the masts make the power.|In shadow the petals give nothing.", "Hold h\303\246ren mellem mast 1 og 2.|Solblade ved masterne giver str\303\270m.|I skyggen giver solblade intet.",
    "Bulwark and a trooper up the ridge.|They come from the south-west road.|Meet them between the masts.", "Bolv\303\246rk, en astronaut op ad ryggen.|De kommer fra sydvestvejen.|M\303\270d dem mellem masterne.",
    "A rider comes up under mast 2.|It comes out of the ground there.|Keep the army on it.", "En rytter kommer op under mast 2.|Den kommer op af jorden der.|Hold h\303\246ren p\303\245 den.",
    "A hopper flies in from north-east.|Troopers come with it.|They come to the middle from there.", "En hopper flyver ind fra nord\303\270st.|Astronauter kommer med den.|De kommer til midten derfra.",
    "Nothing comes for a while.|The army holds the middle.|Count the masts: two must stand.", "Intet kommer et stykke tid.|H\303\246ren holder midten.|T\303\246l masterne: to skal st\303\245.",
    "Troopers walk the south-west road.|They come to the army.|Shoot first, then close in.", "Astronauter g\303\245r ad sydvestvejen.|De kommer til h\303\246ren.|Skyd f\303\270rst, og g\303\245 s\303\245 n\303\246rmere.",
    "Another rider comes from the ground.|It comes up under mast 1.|Stand with the army.", "Endnu en rytter kommer op af jorden.|Den kommer op under mast 1.|St\303\245 med h\303\246ren.",
    "A bulwark comes up the road again.|It goes for mast 1 from south-west.|Hold the army round the masts.", "Et bolv\303\246rk kommer igen ad vejen.|Det g\303\245r mod mast 1 fra sydvest.|Hold h\303\246ren rundt om masterne.",
    "Dawn comes when the clock is at 0.|Masts 1 and 2 must stand until then.|Keep the army by them.", "Daggry kommer, n\303\245r uret er nul.|Mast 1 og 2 m\303\245 st\303\245 til da.|Hold h\303\246ren hos dem.",
    "The shadow is over the masts.|Petals give nothing in it.|Watch the south-west road.", "Skyggen er over masterne.|Solblade giver intet i den.|Hold \303\270je med sydvestvejen.",
    "A rider comes up under mast 1.|It goes for the mast.|Stand with the army.", "En rytter kommer op under mast 1.|Den g\303\245r mod masten.|St\303\245 med h\303\246ren.",
    0};
/* the goal of quorum-4: English, Danish */
static const char *const msn_goal_quorum_4[] = {
    "Both masts stand until the clock is at 0", "Begge master står, til uret er nul", 0};
static const nox_u8 msn_rules_quorum_5[296] = {
    0, 1, 0, 10, 40, 0, 0, 0, 90, 1, 126, 0, 0, 63, 0, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    4, 16, 1, 0, 0, 0, 0, 1, 208, 2, 0, 0, 0, 5, 16, 1, 14, 30, 0, 0, 0, 2, 0, 0,
    10, 2, 0, 2, 3, 1, 18, 4, 0, 2, 7, 2, 16, 8, 0, 2, 2, 3, 12, 4, 0, 1, 0, 255,
    18, 4, 0, 1, 0, 255, 18, 4, 0, 1, 0, 255, 18, 4, 0, 1, 0, 255, 18, 4, 0, 1, 2, 255,
    18, 4, 0, 1, 2, 255, 18, 4, 0, 1, 1, 255, 18, 4, 0, 1, 1, 255, 18, 4, 0, 4, 1, 0,
    18, 4, 0, 1, 4, 255, 18, 4, 0, 1, 3, 255, 18, 4, 0, 6, 3, 0, 0, 0, 112, 6, 4, 0,
    0, 0, 58, 4, 1, 0, 18, 4, 0, 1, 7, 255, 1, 18, 0, 1, 7, 255, 1, 18, 0, 1, 7, 255,
    1, 18, 0, 4, 2, 0, 16, 8, 38, 6, 6, 0, 0, 0, 62, 6, 5, 0, 0, 0, 20, 1, 7, 255,
    1, 18, 0, 1, 7, 255, 1, 18, 0, 1, 7, 255, 1, 18, 0, 1, 7, 255, 1, 18, 0, 1, 8, 255,
    1, 18, 0, 1, 8, 255, 1, 18, 0, 1, 9, 255, 1, 18, 0, 4, 2, 0, 16, 8, 90, 1, 6, 4,
    12, 26, 0, 6, 7, 0, 0, 0, 0, 1, 8, 255, 1, 18, 0, 1, 8, 255, 1, 18, 0, 1, 9, 255,
    1, 18, 0, 6, 8, 0, 0, 0, 84, 6, 10, 0, 0, 0, 6, 4, 1, 0, 14, 30, 0, 6, 9, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_quorum_5[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 100, 100, 100, 100,
    46, 115, 115, 115, 46, 114, 114, 46, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 115, 115, 115, 46, 114, 114,
    46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 115, 114, 46, 46, 114, 114, 46, 46, 115, 115, 100, 100, 100, 100,
    100, 100, 115, 115, 46, 46, 46, 46, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 115, 115, 46, 98, 98, 46,
    46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 115, 115, 46, 46, 46, 46, 46, 46, 115, 115, 100, 100, 100, 100,
    100, 100, 115, 115, 46, 46, 46, 46, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 115, 115, 46, 46, 46, 46,
    46, 46, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 115, 115, 115, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-5: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_5[] = {
    "Burn the freight Lagune in the sun.|Stop it before the south edge.|Do it before the clock is at 0.", "Br\303\246nd fragten Lagune i solen.|Stop den f\303\270r sydkanten.|G\303\270r det, f\303\270r uret er nul.",
    "Lagune is burnt. The ledger is lost.|We count one freight less.", "Lagune er br\303\246ndt. Hovedbogen tabt.|Vi t\303\246ller en fragt mindre.",
    "Lagune got away with the ledger.|We will be billed for it, again.", "Lagune slap v\303\246k med hovedbogen.|Vi bliver faktureret for det igen.",
    "Keep the Burning Glass in the sun.|It needs power and sun to charge.|Watch the west: the escort comes.", "Hold Br\303\246ndglasset i solen.|Det lader kun op med str\303\270m og sol.|Hold \303\270je mod vest: eskorten kommer.",
    "The shadow covers the Burning Glass.|It cannot fire into shadow.|It will be back in the sun soon.", "Skyggen d\303\246kker Br\303\246ndglasset nu.|Det skyder ikke ind i skyggen.|Det kommer snart tilbage i solen.",
    "Save the shot: it is for Lagune.|Four troopers, two bulwarks.|A petrel flies behind them.", "Gem skuddet: det er til Lagune.|Fire astronauter, to bolv\303\246rker.|En stormsvale flyver bagved.",
    "The Burning Glass is in sun again.|It can fire now, at what is in sun.", "Br\303\246ndglasset er i solen igen.|Det kan skyde nu, p\303\245 alt i solen.",
    "Lagune is down on the sand edge.|It loads for 90 s, then goes south.|The ledger is in it.", "Lagune er landet ved kanten.|Den laster i 90 sekunder, s\303\245 sydp\303\245.|Hovedbogen er i kassen.",
    "Two bulwarks and a petrel come in.|From the west, with the freight.|The Burning Glass does not wait.", "Eskorten kommer fra vest nu.|De k\303\270rer med fragten sydp\303\245.|Br\303\246ndglasset venter ikke p\303\245 dem.",
    "Lagune moves south with the ledger.|A moving freight is hard to burn.|Stop it now if you can.", "Lagune k\303\270rer sydp\303\245 med hovedbogen.|Et bev\303\246geligt m\303\245l er sv\303\246rt at ramme.|Stop den, mens du kan.",
    "The shadow is on the Burning Glass.|It cannot fire into shadow.|The freight must burn before.", "Skyggen er p\303\245 Br\303\246ndglasset igen.|Det skyder ikke ind i skyggen.|Fragten m\303\245 br\303\246ndes f\303\270r.",
    0};
/* the goal of quorum-5: English, Danish */
static const char *const msn_goal_quorum_5[] = {
    "Burn Lagune before the clock is at 0", "Brænd Lagune, før uret er nul", 0};
static const nox_u8 msn_rules_quorum_6[410] = {
    0, 1, 2, 0, 40, 0, 0, 0, 150, 1, 126, 0, 0, 63, 0, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    1, 176, 4, 0, 0, 0, 0, 1, 184, 4, 0, 0, 0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 0, 0,
    14, 2, 0, 2, 4, 1, 18, 2, 0, 2, 3, 2, 8, 6, 0, 2, 1, 3, 8, 18, 0, 2, 1, 4,
    20, 18, 0, 1, 0, 255, 8, 6, 0, 1, 0, 255, 8, 6, 0, 1, 0, 255, 8, 6, 0, 1, 0, 255,
    8, 6, 0, 1, 2, 255, 14, 12, 0, 1, 2, 255, 14, 12, 0, 1, 2, 255, 14, 12, 0, 1, 2, 255,
    14, 12, 0, 1, 3, 255, 14, 12, 0, 1, 3, 255, 14, 12, 0, 1, 1, 255, 14, 12, 0, 1, 1, 255,
    14, 12, 0, 1, 4, 255, 14, 12, 0, 1, 5, 255, 14, 12, 0, 6, 3, 0, 0, 0, 120, 6, 4, 0,
    0, 0, 0, 1, 8, 255, 1, 28, 0, 1, 8, 255, 1, 28, 0, 1, 7, 255, 1, 28, 0, 1, 7, 255,
    1, 28, 0, 1, 7, 255, 1, 28, 0, 1, 7, 255, 1, 28, 0, 12, 2, 0, 14, 2, 120, 6, 5, 0,
    0, 0, 0, 1, 11, 255, 1, 28, 0, 1, 7, 255, 1, 28, 0, 1, 7, 255, 1, 28, 0, 12, 2, 0,
    14, 2, 8, 6, 6, 0, 0, 0, 112, 6, 7, 0, 0, 0, 0, 1, 13, 255, 24, 20, 0, 1, 13, 255,
    24, 20, 0, 1, 13, 255, 24, 20, 0, 1, 13, 255, 24, 20, 0, 12, 2, 0, 14, 2, 140, 1, 8, 255,
    1, 28, 0, 1, 7, 255, 1, 28, 0, 12, 2, 0, 14, 2, 20, 6, 8, 0, 0, 0, 10, 6, 9, 0,
    0, 0, 0, 1, 8, 255, 29, 13, 0, 1, 8, 255, 29, 13, 0, 1, 8, 255, 29, 13, 10, 10, 0, 0,
    26, 12, 0, 10, 0, 0, 26, 14, 0, 12, 2, 0, 14, 2, 0, 6, 10, 0, 0, 0, 60, 12, 2, 0,
    14, 2, 255, 9, 0, 0, 0, 0, 113, 6, 11, 0, 0, 0, 32, 1, 8, 255, 1, 28, 0, 1, 8, 255,
    1, 28, 0, 1, 7, 255, 1, 28, 0, 1, 7, 255, 1, 28, 0, 12, 2, 0, 14, 2, 0, 0, 0, 0,
    0, 0,
};
static const nox_u8 msn_map_quorum_6[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 98, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 46,
    46, 46, 115, 115, 46, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 115, 115, 100, 100, 100, 100,
    100, 100, 100, 100, 115, 115, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 114, 114,
    46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 114, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100,
    100, 100, 100, 100, 115, 114, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 114, 114,
    46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100,
    100, 100, 100, 100, 115, 115, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 115, 115,
    114, 114, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 99, 99, 114, 114, 115, 115, 115, 115, 115, 115,
    115, 115, 115, 115, 115, 99, 99, 99, 114, 114, 114, 114, 114, 114, 114, 114, 115, 115, 115, 115, 99, 99, 99, 46,
    114, 114, 114, 114, 114, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46,
};
/* words of quorum-6: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_quorum_6[] = {
    "Keep the army by Core A.|Core A holds the signal: keep it.|Hold until the clock is at 0.", "Hold h\303\246ren hos Kerne A.|Kerne A holder signalet: hold det.|Hold til uret er nul.",
    "Core A stands when the clock is 0.", "Kerne A st\303\245r, n\303\245r uret er nul.",
    "Core A is down.|The count closes without us.|Tally has no more to say.", "Kerne A er nede.|T\303\246llingen lukkes uden os.|Tally har intet mere at sige.",
    "Army: ten tiles south of Core A.|Power comes from petals by day.|Core A holds the signal. Keep it.", "H\303\246r: ti felter syd for Kerne A.|Str\303\270m kommer fra solblade om dagen.|Kerne A holder signalet. Hold det.",
    "The Mandate comes up the ridge.|Two bulwarks and four troopers.|They count the core.", "Mandatet kommer op ad ryggen.|To bolv\303\246rker og fire astronauter.|De t\303\246ller kernen.",
    "A hopper flies in from the ridge.|Two troopers come with it.|Stand the army between.", "En hopper flyver ind fra ryggen.|To astronauter kommer med den.|Stil h\303\246ren imellem.",
    "The shadow lies over Core A now.|Petals give nothing in it.|Hold the army by the core.", "Skyggen ligger nu over Kerne A.|Solblade giver intet i den.|Hold h\303\246ren ved kernen.",
    "Four riders come up at the shaft.|They come out of the ground there.|Hold the army by the core.", "Fire ryttere kommer op ved skakten.|De kommer op af jorden der.|Hold h\303\246ren ved kernen.",
    "The shadow is back from the south.|The count is nearly closed.|Core A must stand.", "Skyggen kommer op fra syd igen.|T\303\246llingen er n\303\246sten lukket.|Kerne A m\303\245 st\303\245.",
    "The rock in the east is a wall.|It opens as dust, in a little while.|Bulwarks wait behind it.", "Klippen i \303\270st er en mur.|Den \303\245bnes til st\303\270v om lidt.|Bolv\303\246rker venter bag den.",
    "The east wall is dust now.|Bulwarks come through the gap.|Hold the army by the core.", "Muren i \303\270st er st\303\270v nu.|Bolv\303\246rker kommer gennem hullet.|Hold h\303\246ren ved kernen.",
    "The shadow is over Core A again.|It closes when the clock is at 0.|Tally waits for the last vote.", "Kerne A er i skyggen igen.|T\303\246llingen lukkes til sidst.|Tally venter p\303\245 stemmen.",
    0};
/* the goal of quorum-6: English, Danish */
static const char *const msn_goal_quorum_6[] = {
    "Core A holds until the clock is at 0", "Kerne A står, til uret er nul", 0};
static const nox_u8 msn_rules_mandate_1[218] = {
    1, 0, 0, 0, 40, 0, 0, 0, 90, 1, 0, 4, 0, 0, 0, 0, 24, 43, 56, 0, 3, 0, 0, 0,
    6, 1, 0, 0, 0, 0, 1, 180, 0, 0, 0, 0, 2, 100, 0, 0, 0, 0, 0, 1, 208, 2, 0, 0,
    0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 8, 0, 2, 24, 0, 2, 9, 255, 2, 28, 0, 2, 0, 1,
    18, 24, 0, 1, 7, 255, 2, 24, 0, 1, 7, 255, 2, 24, 0, 1, 7, 255, 2, 24, 0, 1, 6, 255,
    2, 24, 0, 1, 6, 255, 2, 24, 0, 4, 1, 0, 2, 24, 60, 3, 3, 2, 22, 24, 0, 1, 0, 255,
    22, 24, 0, 1, 0, 255, 22, 24, 0, 4, 1, 0, 22, 24, 60, 6, 3, 0, 0, 0, 120, 3, 4, 3,
    14, 28, 0, 6, 4, 0, 0, 0, 0, 1, 0, 255, 8, 10, 0, 1, 0, 255, 8, 10, 0, 4, 1, 0,
    8, 10, 60, 6, 5, 0, 0, 0, 30, 1, 1, 255, 14, 28, 0, 1, 1, 255, 14, 28, 0, 4, 2, 0,
    6, 22, 150, 1, 2, 255, 14, 28, 0, 4, 2, 0, 14, 28, 0, 6, 6, 0, 0, 0, 0, 0, 0, 0,
    0, 0,
};
static const nox_u8 msn_map_mandate_1[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 46, 46, 115, 115, 115, 115, 115, 115,
    115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 115,
    46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 115, 46, 46, 115, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 115, 115, 115, 46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 115,
    46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 115, 46, 46, 115, 115, 115, 115, 115, 115,
    115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    114, 114, 114, 114, 114, 114, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    114, 114, 114, 114, 114, 114, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of mandate-1: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_mandate_1[] = {
    "Refinery field on the dark sand.|Helium comes home by haulers.|Destroy Core B, hive, foundry.", "Raffinaderiets felt: m\303\270rkt sand.|Helium kommer hjem med h\303\270stere.|\303\230del\303\246g Kerne B, bistade, st\303\270beri.",
    "Core B, hive and foundry: gone.|We count it.", "Kerne B, bistade og st\303\270beri: v\303\246k.|Vi t\303\246ller det.",
    "The landing fell or time ran out.|We count again.", "Landingen faldt, eller tiden l\303\270b ud.|Vi t\303\246ller igen.",
    "Motes on the sand. They take helium.", "St\303\270vfnug tager helium p\303\245 m\303\270rkt sand.",
    "The west field is theirs now.|Clear it, or send the haulers far.|Choose quickly.", "Det vestlige felt er deres nu.|Ryd det, eller send h\303\270stere langt.|V\303\246lg hurtigt.",
    "The core is lit.|Keep our haulers alive.", "Kernen lyser.|Hold vores h\303\270stere i live.",
    "A stilt by the foundry door. Heavy.|Keep the troopers out of its reach.|It walks slowly.", "En stylte ved st\303\270beriets d\303\270r. Tung.|Hold astronauterne v\303\246k fra den.|Den g\303\245r langsomt.",
    0};
/* the goal of mandate-1: English, Danish */
static const char *const msn_goal_mandate_1[] = {
    "Quorum houses gone before the clock is 0", "Fjendens huse væk, før uret er nul", 0};
static const nox_u8 msn_rules_mandate_2[248] = {
    1, 0, 0, 0, 40, 0, 0, 0, 83, 1, 0, 78, 0, 128, 0, 0, 24, 43, 56, 0, 3, 0, 0, 0,
    1, 152, 2, 0, 0, 0, 10, 10, 1, 0, 0, 0, 10, 8, 1, 0, 0, 0, 0, 4, 2, 1, 0, 0,
    0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 8, 0, 2, 28, 0, 2, 10, 1, 8, 24, 0, 2, 9, 255,
    6, 30, 0, 1, 7, 255, 8, 24, 0, 1, 7, 255, 8, 24, 0, 1, 7, 255, 8, 24, 0, 1, 6, 255,
    8, 24, 0, 4, 1, 0, 16, 22, 0, 2, 3, 2, 10, 6, 0, 2, 1, 3, 16, 2, 0, 1, 0, 255,
    12, 4, 0, 1, 0, 255, 12, 4, 0, 4, 1, 0, 12, 4, 60, 1, 0, 255, 10, 6, 0, 1, 0, 255,
    10, 6, 0, 4, 1, 0, 12, 4, 30, 3, 4, 4, 18, 6, 0, 6, 3, 0, 0, 0, 10, 1, 1, 255,
    22, 4, 0, 1, 1, 255, 22, 4, 0, 1, 2, 255, 22, 4, 0, 4, 2, 0, 8, 24, 0, 6, 4, 0,
    0, 0, 140, 6, 7, 0, 0, 0, 60, 10, 0, 0, 8, 18, 0, 6, 5, 0, 0, 0, 80, 1, 2, 255,
    18, 6, 0, 1, 1, 255, 22, 4, 0, 1, 1, 255, 22, 4, 0, 4, 2, 0, 8, 24, 0, 6, 6, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_mandate_2[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46, 98,
    46, 98, 98, 46, 46, 46, 46, 46, 46, 46, 98, 98, 98, 98, 46, 46, 46, 98, 98, 98, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 46, 99, 46, 46, 46, 46,
    46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 99, 46, 46, 46, 46, 46, 46, 115, 100, 100, 100, 100, 100,
    100, 100, 100, 46, 99, 46, 46, 46, 46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 46, 99, 46, 46, 46,
    46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 46, 46, 99, 46, 46, 46, 46, 115, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 46, 99, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 99, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 114, 114,
    114, 114, 114, 114, 114, 46, 46, 46, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 46, 46, 46,
    114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 46, 46, 46,
};
/* words of mandate-2: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_mandate_2[] = {
    "Build a barracks, then gatekeepers.|Keep the refinery and landing up.|Hold until the clock is at 0.", "Byg en kaserne, s\303\245 portvagter.|Hold raffinaderi og landing oppe.|Hold ud, til uret er nul.",
    "The clock is at 0.|The refinery and the landing held.|We count it.", "Uret er nul.|Raffinaderiet og landingen holdt.|Vi t\303\246ller det.",
    "The refinery or the landing fell.|We count again.", "Raffinaderiet eller landingen faldt.|Vi t\303\246ller igen.",
    "A foundry goes up in their reach.", "Et st\303\270beri rejses i deres r\303\246kke.",
    "Sparks and a stilt from north-east.|Gatekeepers!", "Gnister og en stylte fra nord\303\270st.|Portvagter, nu.",
    "A patch by the refinery turns dust.|The field is still rich.|Keep the haulers coming.", "Et felt ved raffinaderiet blev st\303\270v.|Feltet er stadig rigt.|Hold h\303\270stere i gang.",
    "Wave two: a stilt and two sparks.", "B\303\270lge to: en stylte og to gnister.",
    "Wave one is close, north-east.|Gatekeepers stop sparks.", "B\303\270lge et er t\303\246t p\303\245, nord\303\270st.|Portvagter stopper gnister.",
    0};
/* the goal of mandate-2: English, Danish */
static const char *const msn_goal_mandate_2[] = {
    "Hold the base until the clock is at 0", "Hold basen, til uret er nul", 0};
static const nox_u8 msn_rules_mandate_3[740] = {
    1, 0, 2, 0, 40, 0, 0, 0, 150, 1, 0, 94, 0, 192, 5, 0, 24, 31, 50, 0, 1, 0, 0, 0,
    4, 8, 1, 0, 0, 0, 0, 1, 176, 4, 0, 0, 0, 4, 1, 1, 0, 0, 0, 7, 0, 0, 0, 0,
    0, 0, 0, 2, 8, 0, 2, 24, 0, 2, 10, 1, 6, 20, 0, 2, 11, 255, 6, 26, 0, 2, 9, 255,
    2, 28, 0, 1, 7, 255, 4, 8, 0, 1, 7, 255, 4, 8, 0, 1, 7, 255, 4, 8, 0, 1, 8, 255,
    4, 8, 0, 1, 6, 255, 4, 8, 0, 1, 6, 255, 4, 8, 0, 4, 1, 0, 4, 8, 0, 2, 1, 2,
    24, 16, 0, 1, 1, 255, 24, 16, 0, 1, 1, 255, 24, 16, 0, 1, 2, 255, 24, 16, 0, 4, 1, 0,
    24, 16, 150, 1, 13, 255, 14, 12, 0, 1, 13, 255, 14, 12, 0, 4, 2, 0, 4, 24, 0, 6, 3, 0,
    0, 0, 60, 1, 1, 255, 24, 16, 0, 1, 1, 255, 24, 16, 0, 1, 2, 255, 24, 16, 0, 4, 2, 0,
    4, 24, 0, 6, 4, 0, 0, 0, 30, 1, 4, 3, 16, 3, 0, 4, 1, 0, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 1, 0,
    12, 13, 0, 1, 2, 255, 16, 3, 0, 1, 2, 255, 16, 3, 0, 1, 2, 255, 16, 3, 0, 1, 2, 255,
    16, 3, 0, 1, 2, 255, 16, 3, 0, 1, 2, 255, 16, 3, 0, 1, 3, 255, 16, 3, 0, 4, 1, 0,
    12, 13, 0, 6, 5, 0, 0, 0, 90, 1, 1, 255, 16, 3, 0, 4, 2, 0, 4, 24, 0, 6, 6, 0,
    0, 0, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0,
    4, 24, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 4, 2, 0, 4, 24, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0, 4, 24, 90, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0, 4, 24, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0, 4, 24, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0, 4, 24, 90, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0,
    4, 24, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 4, 2, 0, 4, 24, 90, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255, 16, 3, 0, 1, 1, 255,
    16, 3, 0, 1, 1, 255, 16, 3, 0, 4, 2, 0, 4, 24, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_mandate_3[256] = {
    46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99,
    46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 46, 99, 46, 98, 46, 46, 98, 46, 46, 46,
    115, 115, 115, 115, 115, 115, 46, 99, 46, 46, 46, 98, 46, 46, 98, 46, 115, 115, 115, 115, 115, 115, 46, 99,
    46, 46, 46, 46, 46, 46, 46, 98, 115, 115, 115, 115, 115, 115, 46, 99, 46, 46, 98, 98, 98, 46, 46, 46,
    115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 99, 46, 98, 46, 46, 98, 98, 98, 46, 46, 114, 114, 114, 114, 114, 114, 46, 99,
    46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 46, 99, 46, 46, 98, 46, 46, 46, 46, 46,
    114, 114, 114, 114, 114, 114, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 46, 99,
    46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46,
    114, 114, 114, 114, 114, 114, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of mandate-3: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_mandate_3[] = {
    "Build an army first:|eight fighters. The watcher comes|up on the rim in four minutes.", "Byg f\303\270rst en h\303\246r:|otte k\303\246mper. \303\230je kommer op|p\303\245 randen om fire minutter.",
    "The watcher is down.|We count it.", "\303\230je er nede.|Vi t\303\246ller det.",
    "The landing fell, or time ran out.|No fighter is left.|We count again.", "Landingen faldt, eller tiden l\303\270b ud.|Ingen k\303\246mper er tilbage.|Vi t\303\246ller igen.",
    "Two riders come to the base|from the shaft. They shoot from|two tiles. Keep the bulwark whole.", "To ryttere kommer mod basen|fra skaftet. De skyder fra|to felter. Hold bolv\303\246rket helt.",
    "A stilt and two sparks come|from the mast, to the base.", "En stylte og to gnister kommer|fra masten, mod basen.",
    "A watcher is on the rim, north-east.|Eight sparks, six stilts, a lance.|It sees our base. It calls waves.", "\303\230je er p\303\245 randen i nord\303\270st.|8 gnister, 6 stylter og en lanse.|Den ser basen. Den kalder b\303\270lger.",
    "The first wave is on its way|to the base: one spark. Then two|more, and one more every 90 s.", "F\303\270rste b\303\270lge er p\303\245 vej mod basen:|en gnist. S\303\245 to mere, og en|mere hvert 90. sekund.",
    0};
/* the goal of mandate-3: English, Danish */
static const char *const msn_goal_mandate_3[] = {
    "Kill the watcher before the clock is 0", "Mål: ødelæg Øje før uret er nul", 0};
static const nox_u8 msn_rules_mandate_4[386] = {
    1, 0, 2, 0, 40, 0, 0, 0, 62, 1, 0, 254, 0, 192, 15, 0, 24, 37, 44, 0, 7, 0, 0, 0,
    1, 240, 1, 0, 0, 0, 10, 8, 1, 0, 0, 0, 0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 8, 0,
    8, 26, 0, 2, 10, 255, 12, 24, 0, 2, 12, 255, 2, 20, 0, 2, 9, 255, 2, 28, 0, 2, 15, 255,
    26, 16, 0, 1, 7, 255, 24, 20, 0, 1, 7, 255, 24, 20, 0, 1, 7, 255, 24, 20, 0, 1, 7, 255,
    24, 20, 0, 1, 8, 255, 24, 20, 0, 1, 8, 255, 24, 20, 0, 1, 6, 255, 24, 20, 0, 1, 6, 255,
    24, 20, 0, 4, 1, 0, 24, 20, 0, 2, 1, 255, 4, 2, 0, 2, 1, 255, 12, 2, 0, 2, 1, 255,
    20, 2, 0, 2, 1, 255, 18, 8, 0, 2, 3, 255, 8, 12, 0, 2, 4, 255, 12, 4, 0, 1, 0, 255,
    8, 12, 0, 1, 0, 255, 8, 12, 0, 1, 0, 255, 8, 12, 0, 1, 0, 255, 8, 12, 0, 4, 1, 0,
    8, 12, 0, 1, 1, 255, 18, 8, 0, 1, 1, 255, 18, 8, 0, 1, 2, 255, 18, 8, 0, 1, 2, 255,
    18, 8, 0, 4, 1, 0, 18, 8, 100, 3, 5, 255, 20, 8, 50, 1, 2, 255, 18, 8, 0, 1, 2, 255,
    18, 8, 0, 1, 1, 255, 18, 8, 0, 4, 2, 0, 12, 24, 0, 6, 3, 0, 0, 0, 30, 1, 3, 255,
    12, 4, 0, 4, 1, 0, 12, 4, 60, 1, 14, 255, 24, 14, 0, 1, 13, 255, 24, 14, 0, 1, 13, 255,
    24, 14, 0, 4, 2, 0, 12, 24, 0, 6, 4, 0, 0, 0, 20, 1, 3, 255, 12, 4, 0, 1, 4, 255,
    18, 8, 0, 1, 1, 255, 12, 4, 0, 1, 1, 255, 12, 4, 0, 4, 2, 0, 8, 26, 0, 6, 5, 0,
    0, 0, 40, 6, 6, 0, 0, 0, 40, 1, 2, 255, 12, 4, 0, 1, 1, 255, 12, 4, 0, 1, 1, 255,
    12, 4, 0, 1, 1, 255, 12, 4, 0, 4, 2, 0, 8, 26, 20, 6, 7, 0, 0, 0, 0, 0, 0, 0,
    0, 0,
};
static const nox_u8 msn_map_mandate_4[256] = {
    46, 46, 98, 98, 98, 46, 98, 98, 98, 46, 98, 98, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 46, 98, 46, 46, 98, 99, 46, 46, 46,
    46, 46, 46, 46, 98, 98, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115,
    46, 46, 46, 46, 99, 114, 114, 114, 46, 46, 115, 100, 100, 100, 100, 100, 100, 46, 46, 46, 99, 114, 114, 114,
    46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 46, 99, 114, 114, 114, 46, 46, 115, 100, 100, 100, 100, 100,
    100, 100, 100, 46, 99, 114, 114, 114, 46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115, 99, 114, 114, 114,
    46, 46, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 114, 114, 114, 46, 46, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 99, 114, 114, 114,
    114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 99, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114,
    114, 114, 114, 114, 99, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 99, 114, 114, 114,
    114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 99, 114, 114, 114,
};
/* words of mandate-4: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_mandate_4[] = {
    "Power is 20 of 50: build panels.|Panels give nothing in the shadow.|Hold the landing till time is up.", "Str\303\270m er 20 af 50: byg solpaneler.|Solpaneler giver intet i skyggen.|Hold landingen, til tiden er ude.",
    "The clock is at 0. Morning comes.|The landing stands.|We count it.", "Uret er nul. Morgen kommer.|Landingen st\303\245r.|Vi t\303\246ller det.",
    "The landing is down.|We count again.", "Landingen er nede.|Vi t\303\246ller igen.",
    "Wave one: two stilts and a spark.|South along the ridge road.", "B\303\270lge et: to stylter og en gnist.|Syd ad landevejen.",
    "Two riders and an ox are out.|Riders come out on the road.|Keep the refinery road clear.", "To ryttere og en okse er ude.|Ryttere kommer ud p\303\245 vejen.|Hold vejen til raffinaderiet fri.",
    "Wave two: lance, watcher, sparks.|Hold the road.", "B\303\270lge to: lanse, \303\230je, gnister.|Hold vejen.",
    "The dark comes again. Hold the road.", "Skyggen kommer igen. Hold vejen.",
    "Wave three at the landing.|The dark comes again.|Morning is near.", "B\303\270lge tre ved landingen.|Skyggen kommer igen.|Snart morgen.",
    0};
/* the goal of mandate-4: English, Danish */
static const char *const msn_goal_mandate_4[] = {
    "Hold the landing until the clock is at 0", "Hold landingen, til uret er nul", 0};
static const nox_u8 msn_rules_mandate_5[290] = {
    1, 0, 2, 0, 0, 0, 0, 0, 113, 1, 0, 0, 0, 0, 0, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    5, 1, 1, 2, 26, 0, 0, 4, 1, 1, 0, 0, 0, 1, 136, 3, 0, 0, 0, 0, 0, 1, 10, 0,
    25, 7, 0, 4, 1, 0, 25, 7, 0, 1, 7, 255, 22, 26, 0, 1, 7, 255, 22, 26, 0, 1, 7, 255,
    22, 26, 0, 1, 7, 255, 22, 26, 0, 1, 8, 255, 22, 26, 0, 1, 11, 255, 22, 26, 0, 1, 11, 255,
    22, 26, 0, 4, 1, 0, 22, 26, 0, 1, 1, 255, 19, 19, 0, 1, 1, 255, 19, 19, 0, 4, 1, 0,
    19, 19, 0, 1, 4, 255, 19, 21, 0, 4, 1, 0, 19, 21, 90, 6, 3, 0, 0, 0, 60, 10, 0, 0,
    24, 10, 0, 6, 4, 0, 0, 0, 60, 1, 13, 255, 2, 13, 0, 1, 13, 255, 2, 13, 0, 4, 2, 0,
    14, 13, 0, 6, 5, 0, 0, 0, 60, 1, 2, 255, 6, 4, 0, 1, 2, 255, 6, 4, 0, 4, 2, 0,
    14, 13, 0, 6, 6, 0, 0, 0, 60, 8, 90, 0, 16, 13, 0, 6, 7, 0, 0, 0, 30, 6, 8, 0,
    0, 0, 20, 1, 1, 255, 4, 18, 0, 1, 1, 255, 4, 18, 0, 1, 1, 255, 4, 18, 0, 4, 2, 0,
    4, 18, 20, 10, 0, 0, 2, 22, 0, 6, 9, 0, 0, 0, 30, 1, 1, 255, 28, 22, 0, 1, 1, 255,
    28, 22, 0, 1, 1, 255, 28, 22, 0, 4, 2, 0, 2, 20, 0, 6, 10, 0, 0, 0, 0, 0, 0, 0,
    0, 0,
};
static const nox_u8 msn_map_mandate_5[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 99, 99, 99, 99, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 99, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    98, 46, 46, 99, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 99, 99, 99, 99, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    98, 46, 46, 46, 46, 46, 46, 46, 99, 99, 99, 99, 99, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 99, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46,
};
/* words of mandate-5: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_mandate_5[] = {
    "Clear the sparks south of the ring.|Ortiz is the mender in the crater.|Then take her to the exit.", "Ryd gnisterne syd for ringen.|Ortiz er reparat\303\270ren i krateret.|F\303\270r hende til udgangen.",
    "Ortiz is out. The ledger is ours.|We count it.", "Ortiz er ude. Hovedbogen er vores.|Vi t\303\246ller det.",
    "Ortiz is gone, or the time ran out.|We count again.", "Ortiz er v\303\246k, eller tiden l\303\270b ud.|Vi t\303\246ller igen.",
    "Ortiz is cutting the lock.|Clear the Quorum away.", "Ortiz sk\303\246rer l\303\245sen op.|Ryd Kvorum v\303\246k.",
    "The ring is open now.|Walk her out, behind the troopers.", "Ringen er \303\245ben nu.|F\303\270r hende ud, bag astronauterne.",
    "Riders come along the road.|They shoot from two tiles.|Let them come to the troopers.", "Ryttere kommer ad vejen.|De skyder fra to felter.|Lad dem komme til astronauterne.",
    "Stilts come from the north.|They walk slowly: meet them.|Keep Ortiz back until it is clear.", "Stylter kommer fra nord.|De g\303\245r langsomt: m\303\270d dem.|Hold Ortiz bag, til vejen er ren.",
    "A stone falls on the road gap.|The short way is a trap now.|The long way is south.", "En sten falder i vejgabet.|Den korte vej er en f\303\246lde nu.|Den lange vej g\303\245r syd om.",
    "The landing gate will open.|Sparks guard it, in front.|Be ready to go through.", "Landingsporten vil \303\245bne.|Gnister vagter den, forrest.|V\303\246r klar til at g\303\245 igennem.",
    "The gate is open.|Take her through, now.", "Porten er \303\245ben.|F\303\270r hende igennem nu.",
    "A wave comes from behind.|Sparks from the east.|Hold the gate for her.", "En b\303\270lge kommer bagfra.|Gnister fra \303\270st.|Hold porten for hende.",
    0};
/* the goal of mandate-5: English, Danish */
static const char *const msn_goal_mandate_5[] = {
    "Goal: Ortiz out before the clock is at 0", "Mål: Ortiz ud før uret er nul", 0};
static const nox_u8 msn_rules_mandate_6[308] = {
    1, 0, 2, 0, 40, 30, 0, 0, 113, 15, 0, 254, 0, 192, 15, 0, 24, 37, 50, 0, 1, 0, 0, 0,
    9, 0, 1, 15, 7, 0, 1, 24, 1, 0, 0, 0, 0, 1, 136, 3, 0, 0, 0, 7, 0, 0, 0, 0,
    0, 0, 0, 2, 8, 0, 8, 24, 0, 2, 10, 255, 12, 22, 0, 2, 11, 255, 6, 24, 0, 2, 12, 255,
    2, 22, 0, 2, 9, 255, 2, 28, 0, 2, 13, 255, 8, 22, 0, 1, 7, 1, 8, 24, 0, 1, 7, 255,
    8, 24, 0, 1, 7, 255, 8, 24, 0, 1, 7, 255, 8, 24, 0, 1, 8, 255, 8, 24, 0, 1, 8, 255,
    8, 24, 0, 1, 6, 255, 8, 24, 0, 1, 10, 255, 8, 24, 0, 4, 1, 0, 12, 26, 0, 2, 0, 2,
    14, 2, 0, 1, 1, 255, 14, 2, 0, 1, 1, 255, 14, 2, 0, 1, 4, 255, 14, 2, 0, 4, 1, 0,
    14, 2, 60, 6, 7, 0, 0, 0, 60, 6, 3, 0, 0, 0, 30, 1, 2, 255, 2, 2, 0, 1, 2, 255,
    2, 2, 0, 4, 2, 0, 8, 24, 90, 1, 1, 255, 2, 2, 0, 1, 1, 255, 2, 2, 0, 4, 2, 0,
    8, 24, 0, 6, 5, 0, 0, 0, 10, 8, 160, 0, 2, 22, 0, 6, 8, 0, 0, 0, 22, 6, 4, 0,
    0, 0, 8, 6, 6, 0, 0, 0, 50, 1, 3, 255, 2, 2, 0, 1, 3, 255, 2, 2, 0, 4, 2, 0,
    8, 24, 90, 1, 2, 255, 2, 2, 0, 1, 2, 255, 2, 2, 0, 4, 2, 0, 8, 24, 180, 1, 3, 255,
    2, 2, 0, 1, 3, 255, 2, 2, 0, 4, 2, 0, 8, 24, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_mandate_6[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 100, 100,
    100, 100, 100, 100, 115, 115, 46, 46, 46, 46, 46, 115, 115, 115, 100, 100, 100, 100, 100, 100, 115, 115, 115, 46,
    46, 46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 115, 115, 46, 46, 115, 115, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 115, 115, 46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    46, 46, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 46, 46, 115, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 100, 100, 100, 115, 46, 46, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    46, 46, 99, 99, 99, 99, 99, 99, 99, 99, 46, 99, 99, 99, 99, 46, 46, 46, 99, 99, 99, 99, 99, 99,
    99, 99, 46, 99, 99, 99, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 98, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114, 114,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of mandate-6: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_mandate_6[] = {
    "Bulwarks to the north field first.|Once it wakes, stand 12 s on it.|Before the clock is at 0.", "Bolv\303\246rkerne til nordfeltet f\303\270rst.|N\303\245r den v\303\245gner: st\303\245 12 s p\303\245 den.|F\303\270r uret er nul.",
    "The switch is ours.|450 for, 450 against. Say it again.|The count stops.", "Afbryderen er vores.|450 for, 450 imod. Sig det igen.|T\303\246llingen stopper.",
    "No fighters left, or time is up.|The vote fell.|The count stands.", "Ingen k\303\246mper, eller tiden er ude.|Stemmen faldt.|T\303\246llingen st\303\245r.",
    "Tally: 450 for, 450 against.", "Tally: 450 for, 450 imod.",
    "Shadow on the north field now.", "Skyggen over nordfeltet nu.",
    "The switch wakes soon.|Troopers gather in the north field.", "Afbryderen v\303\245gner snart.|Saml astronauterne i nordfeltet.",
    "The switch is live now.|Stand twelve seconds on it.", "Afbryderen er t\303\246ndt nu.|St\303\245 tolv sekunder p\303\245 den.",
    "Menders heal the unit beside them.|4 health a second, standing still.|A service pad heals too, for sand.", "Lapper heler enheden ved siden af.|4 liv i sekundet, st\303\245r de stille.|Serviced\303\246kket heler ogs\303\245, for sand.",
    "A stone falls on the Vehicle Bay.|It will live, barely.", "En sten falder p\303\245 v\303\246rkstedet.|V\303\246rkstedet lever, knap.",
    0};
/* the goal of mandate-6: English, Danish */
static const char *const msn_goal_mandate_6[] = {
    "Goal: stand 12 seconds on the switch", "Mål: stå 12 sekunder på afbryderen", 0};
static const nox_u8 msn_rules_remnant_1[248] = {
    2, 1, 0, 0, 40, 0, 0, 0, 75, 1, 0, 0, 31, 0, 112, 0, 24, 37, 50, 0, 0, 0, 0, 0,
    1, 88, 2, 0, 0, 0, 10, 16, 1, 0, 0, 0, 0, 4, 1, 1, 0, 0, 0, 1, 96, 2, 0, 0,
    0, 0, 0, 2, 16, 0, 12, 4, 0, 2, 19, 1, 16, 4, 0, 1, 12, 255, 5, 5, 0, 1, 12, 255,
    5, 5, 0, 1, 13, 255, 13, 12, 0, 1, 13, 255, 13, 12, 60, 1, 7, 255, 15, 28, 0, 1, 7, 255,
    9, 9, 0, 12, 2, 0, 12, 4, 0, 6, 3, 0, 0, 0, 90, 1, 7, 255, 15, 28, 0, 1, 7, 255,
    9, 9, 0, 12, 2, 0, 12, 4, 0, 6, 4, 0, 0, 0, 90, 1, 7, 255, 15, 28, 0, 1, 7, 255,
    9, 9, 0, 12, 2, 0, 12, 4, 0, 6, 5, 0, 0, 0, 60, 1, 11, 2, 9, 9, 0, 1, 7, 255,
    9, 9, 0, 1, 7, 255, 9, 9, 0, 12, 2, 0, 12, 4, 0, 6, 6, 0, 0, 0, 90, 1, 7, 255,
    15, 28, 0, 1, 7, 255, 9, 9, 0, 12, 2, 0, 12, 4, 0, 6, 7, 0, 0, 0, 90, 1, 7, 255,
    15, 28, 0, 1, 7, 255, 15, 28, 0, 1, 7, 255, 9, 9, 0, 12, 2, 0, 12, 4, 0, 6, 8, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_remnant_1[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 115, 115, 115, 115, 46, 46, 46, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 99, 99, 46, 46, 99, 99, 114, 114,
    99, 99, 99, 46, 46, 99, 99, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 46, 46,
    46, 46, 46, 46, 46, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of remnant-1: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_remnant_1[] = {
    "Riders to the gate first.|The gate is the rock gap in the rim.|Hold it until the clock is at 0.", "Ryttere til porten f\303\270rst.|Porten er klippegabet i randen.|Hold den, til uret er nul.",
    "The shade has crossed the sea.|The minehead stands.", "Skyggen er g\303\245et over havet.|Minen st\303\245r.",
    "The minehead has fallen.|The gaps are open to them.", "Minen er faldet.|\303\205bningerne st\303\245r \303\245bne for dem.",
    "Troopers at the gate.|Count them.", "Astronauter ved porten.|T\303\246l dem.",
    "Two more troopers come up the road.|Riders, to the gate.", "To astronauter mere kommer op.|Rytterne til porten.",
    "More troopers come up the road.|The gate is not the only way.", "Flere astronauter kommer op.|Porten er ikke den eneste vej.",
    "A hopper brings two troopers.|They come up behind the rim.|The gate is not the only way.", "En hopper bringer to astronauter.|De kommer op bag randen.|Porten er ikke den eneste vej.",
    "The south road is full again.|Riders, to the gate.", "Sydvejen er fuld igen.|Rytterne til porten.",
    "Three troopers at the gate.|Keep the riders on the gate.", "Tre astronauter ved porten.|Hold ryttere ved porten.",
    0};
/* the goal of remnant-1: English, Danish */
static const char *const msn_goal_remnant_1[] = {
    "Minehead until the clock is at 0", "Minen står, til uret er nul", 0};
static const nox_u8 msn_rules_remnant_2[278] = {
    2, 1, 2, 0, 40, 0, 0, 0, 154, 1, 0, 0, 31, 0, 112, 0, 24, 31, 44, 0, 5, 0, 0, 0,
    6, 1, 0, 0, 0, 0, 0, 4, 1, 1, 0, 0, 0, 1, 208, 4, 0, 0, 0, 0, 0, 1, 7, 255,
    18, 9, 0, 1, 7, 255, 18, 9, 0, 4, 2, 0, 18, 9, 0, 2, 16, 0, 2, 13, 0, 2, 19, 1,
    2, 18, 0, 1, 12, 255, 10, 20, 0, 1, 12, 255, 10, 20, 0, 1, 12, 255, 10, 20, 0, 1, 13, 255,
    5, 15, 0, 1, 13, 255, 5, 15, 0, 2, 10, 2, 17, 11, 0, 2, 11, 3, 14, 25, 0, 2, 14, 255,
    20, 13, 0, 2, 14, 255, 23, 20, 0, 2, 14, 255, 13, 9, 0, 1, 6, 255, 19, 15, 0, 1, 6, 255,
    19, 15, 0, 1, 0, 255, 16, 3, 0, 1, 0, 255, 16, 3, 60, 6, 3, 0, 0, 0, 90, 1, 7, 255,
    14, 25, 0, 12, 2, 0, 17, 11, 0, 6, 4, 0, 0, 0, 90, 6, 5, 0, 0, 0, 60, 1, 8, 4,
    14, 25, 0, 12, 2, 0, 17, 11, 0, 6, 6, 0, 0, 0, 255, 9, 0, 0, 0, 0, 45, 1, 11, 5,
    4, 8, 0, 1, 7, 255, 4, 8, 0, 1, 7, 255, 4, 8, 0, 12, 2, 0, 2, 13, 0, 6, 7, 0,
    0, 0, 255, 9, 0, 0, 0, 0, 45, 1, 7, 255, 14, 25, 0, 1, 7, 255, 14, 25, 0, 12, 2, 0,
    2, 13, 0, 6, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_remnant_2[256] = {
    46, 46, 46, 99, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 99, 115, 115, 115, 115,
    115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 99, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115,
    46, 46, 46, 99, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 46, 46, 46, 99, 115, 115, 115, 115,
    115, 100, 100, 100, 100, 115, 115, 115, 46, 46, 46, 99, 115, 115, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100,
    46, 46, 46, 99, 115, 115, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 46, 46, 46, 114, 115, 115, 115, 115,
    100, 100, 100, 100, 100, 100, 100, 100, 46, 46, 46, 114, 115, 115, 115, 100, 100, 100, 100, 100, 100, 100, 100, 115,
    46, 46, 46, 99, 115, 115, 115, 115, 115, 100, 100, 100, 100, 115, 115, 115, 46, 46, 46, 99, 115, 115, 98, 115,
    115, 115, 115, 115, 115, 115, 115, 98, 46, 46, 46, 99, 115, 115, 115, 115, 98, 98, 115, 115, 115, 115, 115, 115,
    46, 46, 46, 99, 115, 115, 114, 114, 114, 114, 114, 114, 114, 114, 115, 115, 46, 46, 46, 99, 115, 115, 114, 114,
    114, 114, 114, 114, 114, 114, 115, 115, 46, 46, 46, 99, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115,
    46, 46, 46, 99, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115,
};
/* words of remnant-2: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_remnant_2[] = {
    "Build a Scrapyard first.|Its oxen break gatekeepers.|Then raze all Mandate houses.", "Byg skrotplads f\303\270rst.|Okser bryder portvagterne.|S\303\245 \303\270del\303\246g Mandatets huse.",
    "No Mandate house is left.|The dark sand is ours now.", "Intet Mandathus st\303\245r tilbage.|Det m\303\270rke sand er vores nu.",
    "The minehead has fallen.|Or the time is up.|The Mandate holds the dark sand.", "Minen er faldet.|Eller tiden er ude.|Mandatet holder m\303\270rkt sand.",
    "Haulers on the dark sand.|Our borers work beside them.", "H\303\270stere p\303\245 m\303\270rkt sand.|Vores borere arbejder ved dem.",
    "The barracks makes a trooper.|It comes out beside it.", "Kasernen laver en astronaut.|Den kommer ud ved siden af den.",
    "The Scrapyard makes oxen.|An ox hits a building hard.", "Skrotpladsen laver okser.|En okse sl\303\245r et hus h\303\245rdt.",
    "A bulwark leaves the barracks.|It goes for the dark sand.", "Et bolv\303\246rk forlader kasernen.|Det g\303\245r mod m\303\270rkt sand.",
    "A hopper brings two troopers.|They come up behind the minehead.|Turn round.", "En hopper bringer to astronauter.|De kommer op bag minen.|Vend dig om.",
    "Two troopers leave the barracks.|They march on the minehead.|Be ready.", "To astronauter forlader kasernen.|De g\303\245r mod minen.|V\303\246r klar.",
    0};
/* the goal of remnant-2: English, Danish */
static const char *const msn_goal_remnant_2[] = {
    "No Mandate base before the clock is at 0", "Intet Mandat før uret er nul", 0};
static const nox_u8 msn_rules_remnant_3[248] = {
    2, 1, 2, 37, 0, 0, 0, 0, 150, 75, 0, 0, 0, 0, 32, 1, 24, 43, 56, 0, 0, 0, 0, 0,
    5, 1, 1, 25, 23, 0, 8, 1, 3, 25, 23, 0, 1, 44, 1, 0, 0, 0, 0, 4, 1, 1, 0, 0,
    0, 1, 176, 4, 0, 0, 0, 0, 0, 1, 7, 255, 25, 23, 0, 1, 7, 255, 25, 23, 0, 1, 8, 255,
    25, 23, 0, 4, 1, 0, 25, 23, 0, 1, 4, 255, 25, 18, 0, 4, 1, 0, 25, 18, 0, 1, 7, 255,
    3, 9, 0, 1, 7, 255, 3, 9, 0, 4, 1, 0, 3, 9, 0, 1, 16, 0, 5, 5, 0, 1, 13, 255,
    5, 5, 0, 1, 13, 255, 5, 5, 0, 4, 1, 0, 5, 5, 20, 6, 3, 0, 0, 0, 40, 6, 4, 0,
    0, 0, 120, 1, 15, 255, 6, 26, 0, 1, 15, 255, 6, 26, 0, 1, 14, 255, 6, 26, 0, 4, 1, 0,
    6, 26, 0, 6, 5, 0, 0, 0, 0, 1, 7, 255, 27, 6, 0, 1, 7, 255, 27, 6, 0, 4, 1, 0,
    26, 16, 0, 6, 6, 0, 0, 0, 90, 6, 7, 0, 0, 0, 30, 1, 7, 255, 15, 28, 0, 4, 2, 0,
    25, 23, 0, 6, 8, 0, 0, 0, 90, 1, 7, 255, 15, 28, 0, 4, 2, 0, 25, 23, 0, 6, 9, 0,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_remnant_3[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 99, 99, 46, 46, 99, 99, 99, 46,
    46, 99, 99, 99, 46, 46, 99, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 98, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 98, 46, 46, 46,
    46, 46, 46, 46, 114, 114, 114, 46, 46, 46, 46, 98, 98, 98, 98, 46, 46, 46, 46, 114, 46, 46, 114, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 114, 46, 46, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of remnant-3: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_remnant_3[] = {
    "Signe (the mole) digs to the pad.|The pad is in the south-east corner.|Clear it, and hold it one minute.", "Muldvarpen Signe graver mod pladsen.|Pladsen er i syd\303\270st-hj\303\270rnet.|Ryd den, og hold den et minut.",
    "Signe is on the Last Pad.|She is alive, and the names go on.", "Signe st\303\245r p\303\245 Sidste Plads.|Hun lever, og navnene forts\303\246tter.",
    "The mole is lost, and Signe with it.|Or the clock has run out.|The names are not read.", "Muldvarpen er tabt, og Signe med.|Eller uret er l\303\270bet ud.|Navnene bliver ikke l\303\246st.",
    "Troopers and a bulwark hold the pad.|A Quorum watcher sees from north.", "Astronauter og bolv\303\246rk har pladsen.|Et \303\230je fra Kvorum ser fra nord.",
    "Two throwers and an ox come up soon.|Wait for them. Keep the mole hidden.", "To kastere og en okse kommer snart.|Vent p\303\245 dem. Hold muldvarpen skjult.",
    "Throwers and the ox are south-west.|Fetch them.", "Kastere og okse er i sydvest.|Hent dem.",
    "Troopers walk to the east gap.|It is in the east wall, mid-map.|The short way to the pad is watched.", "Astronauter g\303\245r til \303\270st\303\245bningen.|Den ligger midt i \303\270stmuren.|Den korte vej til pladsen er set.",
    "The pad is not free yet. Clear it.|Hold the pad for one minute.|Two waves come to it.", "Pladsen er ikke fri endnu. Ryd den.|Hold pladsen i et minut.|To b\303\270lger kommer.",
    "A trooper comes to the pad.|Meet it with the friends.", "En astronaut kommer til pladsen.|M\303\270d den med vennerne.",
    "The second wave is on its way.|Hold the pad.", "Den anden b\303\270lge er p\303\245 vej.|Hold pladsen.",
    0};
/* the goal of remnant-3: English, Danish */
static const char *const msn_goal_remnant_3[] = {
    "Goal: Signe on the pad, clear 60 s", "Mål: Signe på pladsen, ryd i 60 s", 0};
static const nox_u8 msn_rules_remnant_4[422] = {
    2, 0, 2, 0, 80, 0, 0, 0, 144, 1, 0, 0, 31, 0, 112, 0, 24, 31, 44, 0, 5, 0, 0, 0,
    1, 128, 4, 0, 0, 0, 0, 4, 14, 2, 0, 0, 0, 1, 136, 4, 0, 0, 0, 0, 0, 2, 16, 0,
    10, 7, 0, 2, 19, 255, 4, 2, 0, 2, 20, 255, 22, 2, 0, 2, 17, 1, 6, 7, 0, 2, 17, 2,
    16, 7, 0, 2, 17, 3, 26, 7, 0, 2, 1, 255, 6, 3, 0, 2, 1, 255, 16, 3, 0, 2, 1, 255,
    26, 3, 0, 2, 1, 255, 16, 28, 0, 2, 5, 255, 18, 27, 0, 1, 12, 255, 19, 8, 0, 1, 12, 255,
    19, 8, 0, 1, 14, 255, 16, 7, 0, 1, 14, 255, 16, 7, 0, 1, 13, 255, 16, 7, 0, 1, 13, 255,
    16, 7, 0, 4, 1, 0, 16, 7, 0, 1, 2, 255, 16, 28, 0, 1, 2, 255, 16, 28, 0, 1, 2, 255,
    16, 28, 0, 4, 2, 0, 16, 28, 0, 1, 1, 4, 16, 28, 0, 1, 1, 255, 16, 28, 0, 1, 1, 255,
    16, 28, 0, 1, 1, 255, 16, 28, 0, 6, 3, 0, 0, 0, 60, 1, 2, 255, 16, 28, 0, 1, 2, 255,
    16, 28, 0, 1, 3, 255, 16, 28, 40, 6, 4, 0, 0, 0, 39, 10, 0, 0, 16, 10, 0, 6, 5, 0,
    0, 0, 61, 1, 4, 255, 16, 14, 0, 6, 6, 0, 0, 0, 100, 4, 2, 0, 16, 9, 0, 1, 5, 255,
    16, 14, 0, 6, 7, 0, 0, 0, 254, 8, 90, 0, 26, 3, 0, 6, 8, 0, 0, 0, 246, 1, 1, 255,
    16, 28, 0, 1, 1, 255, 16, 28, 0, 1, 1, 255, 16, 28, 0, 1, 1, 255, 16, 28, 0, 1, 3, 5,
    16, 28, 0, 1, 3, 255, 16, 28, 0, 1, 3, 255, 16, 28, 0, 4, 2, 0, 6, 7, 0, 6, 9, 0,
    0, 0, 200, 1, 2, 6, 16, 28, 0, 1, 2, 255, 16, 28, 0, 1, 2, 255, 16, 28, 0, 1, 2, 255,
    16, 28, 0, 4, 2, 0, 26, 7, 0, 6, 10, 0, 0, 0, 100, 1, 2, 255, 16, 28, 0, 1, 2, 255,
    16, 28, 0, 1, 2, 255, 16, 28, 0, 1, 2, 255, 16, 28, 0, 4, 2, 0, 16, 7, 0, 6, 11, 0,
    0, 0, 44, 6, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_remnant_4[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 46, 46, 46, 98, 46, 46, 46, 46, 98, 46, 46, 98, 46, 46,
    46, 46, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 98, 46, 98, 46, 46, 46, 46, 98, 46, 46, 98, 98,
    46, 98, 46, 46, 46, 46, 46, 98, 115, 115, 98, 98, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    115, 115, 115, 115, 46, 46, 46, 46, 99, 99, 99, 99, 99, 99, 99, 99, 114, 99, 99, 99, 99, 99, 99, 99,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 114, 114, 46, 46, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of remnant-4: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_remnant_4[] = {
    "Keep two of the three field shafts|standing until the clock is at 0.|The rim by the field opens.", "Hold to af de tre feltskakter|oppe, til uret er nul.|Randen ved marken \303\245bner sig.",
    "Dawn. Two field shafts stand.|The names go on.", "Daggry. To feltskakter st\303\245r.|Navnene forts\303\246tter.",
    "Fewer than two field shafts stand.|The names are not read.", "F\303\246rre end to feltskakter st\303\245r.|Navnene bliver ikke l\303\246st.",
    "The masts are the Quorum's army.|Break the signal, and they crawl.", "Masterne er Kvorums eneste h\303\246r.|Bryd signalet, s\303\245 kravler de.",
    "The rim by the field will open soon.|Put the army on the field.", "Randen ved marken \303\245bner snart.|Stil h\303\246ren p\303\245 marken.",
    "The rim gap by the field is open.", "\303\205bningen ved marken er \303\245ben.",
    "A watcher sees the field.|Keep the shafts standing.", "Et \303\230je ser feltet.|Hold skakterne oppe.",
    "A relay carries the signal|over the rim.", "Et rel\303\246 b\303\246rer signalet|over randen.",
    "A Mandate stone is coming.|Mast 3 will fall to it.", "En sten fra Mandatet kommer.|Mast 3 falder under den.",
    "Spark and lance come through.|Hold the shafts.", "Gnist og lanse kommer igennem.|Hold skakterne.",
    "Four more stilts come north.|The shafts must hold.", "Fire stylter til kommer nordp\303\245.|Skakterne skal holde.",
    "Four more come north again.|Hold the shafts.", "Fire til kommer nordp\303\245 igen.|Hold skakterne.",
    "Dawn is near. The night is going.|Count the shafts.", "Daggry n\303\246rmer sig. Natten g\303\245r.|T\303\246l skakterne.",
    0};
/* the goal of remnant-4: English, Danish */
static const char *const msn_goal_remnant_4[] = {
    "Two field shafts stand at 0", "To feltskakter står ved 0", 0};
static const nox_u8 msn_rules_remnant_5[230] = {
    2, 1, 2, 0, 40, 0, 0, 0, 150, 1, 0, 0, 63, 0, 112, 0, 24, 31, 44, 0, 0, 0, 0, 0,
    5, 4, 1, 8, 10, 0, 0, 4, 4, 1, 0, 0, 0, 1, 176, 4, 0, 0, 0, 0, 0, 2, 16, 0,
    4, 2, 0, 2, 19, 1, 8, 2, 0, 2, 17, 255, 8, 10, 0, 2, 17, 255, 24, 10, 0, 1, 7, 255,
    10, 18, 0, 1, 7, 255, 10, 18, 0, 1, 7, 255, 10, 18, 0, 1, 7, 255, 10, 18, 0, 4, 2, 0,
    10, 18, 0, 1, 12, 255, 10, 6, 0, 1, 12, 255, 10, 6, 0, 4, 1, 0, 10, 6, 0, 1, 13, 255,
    4, 2, 0, 1, 13, 255, 4, 2, 0, 4, 1, 0, 4, 2, 0, 1, 14, 2, 10, 18, 0, 4, 1, 0,
    10, 18, 0, 1, 7, 255, 12, 10, 0, 4, 2, 0, 12, 10, 60, 6, 3, 0, 0, 0, 120, 1, 7, 255,
    10, 22, 0, 1, 7, 255, 10, 22, 0, 4, 2, 0, 10, 18, 0, 6, 5, 0, 0, 0, 120, 6, 4, 0,
    0, 0, 90, 10, 0, 0, 8, 14, 0, 6, 6, 0, 0, 0, 255, 9, 0, 0, 0, 0, 255, 9, 0, 0,
    0, 0, 100, 6, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const nox_u8 msn_map_remnant_5[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 115, 115, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100,
    100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100, 100, 100, 46, 98, 98, 46, 46, 46,
    46, 46, 100, 100, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of remnant-5: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_remnant_5[] = {
    "Wait for the rim gap to open.|Then the ledger ox goes to shaft 1.|Clear the trooper north of the rim.", "Vent p\303\245, at rand\303\245bningen \303\245bner.|S\303\245 g\303\245r hovedbog-oksen til skakt 1.|Ryd astronauten nord for randen.",
    "The ledger is in the shaft.|The Lagune goes without it.", "Hovedbogen er i skakten.|Lagunen g\303\245r uden den.",
    "The ledger is lost.|Or the time is up.|It stays with Corvane.", "Hovedbogen er tabt.|Eller tiden er ude.|Den bliver hos Corvane.",
    "Ortiz: As per our agreement,|the sea is billed.", "Ortiz: I henhold til aftalen|faktureres havet.",
    "The rim gap will open soon.|Keep the ledger on the ramp.", "Rand\303\245bningen \303\245bner snart.|Hold hovedbogen p\303\245 rampen.",
    "Two troopers go to the ramp.|Keep the ledger back.", "To astronauter g\303\245r til rampen.|Hold hovedbogen tilbage.",
    "The rim gap is open.|Take the ledger north now.", "Rand\303\245bningen er \303\245ben.|F\303\270r hovedbogen nordp\303\245 nu.",
    "The Lagune starts loading.|Little time is left on the clock.", "Lagunen begynder at laste.|Der er lidt tid tilbage.",
    0};
/* the goal of remnant-5: English, Danish */
static const char *const msn_goal_remnant_5[] = {
    "Ledger in shaft before the clock is at 0", "Hovedbogen i skakt før uret er nul", 0};
static const nox_u8 msn_rules_remnant_6[578] = {
    2, 1, 2, 0, 40, 0, 0, 0, 150, 75, 0, 0, 127, 0, 240, 3, 24, 49, 62, 0, 0, 0, 0, 0,
    1, 88, 2, 0, 0, 0, 8, 1, 2, 12, 7, 0, 8, 1, 2, 16, 9, 0, 8, 1, 2, 20, 7, 0,
    0, 1, 176, 4, 0, 0, 0, 4, 1, 1, 0, 0, 0, 0, 0, 2, 16, 0, 14, 18, 0, 2, 19, 1,
    22, 18, 0, 2, 20, 255, 18, 18, 0, 1, 7, 255, 4, 27, 0, 1, 7, 255, 4, 27, 0, 1, 7, 255,
    4, 27, 0, 1, 7, 255, 4, 27, 0, 4, 2, 0, 4, 27, 0, 1, 13, 255, 14, 18, 0, 1, 13, 255,
    14, 18, 0, 4, 1, 0, 14, 18, 0, 1, 14, 255, 14, 18, 0, 1, 14, 255, 14, 18, 0, 4, 1, 0,
    14, 18, 0, 1, 12, 255, 8, 18, 0, 1, 12, 255, 8, 18, 0, 1, 15, 255, 14, 18, 0, 1, 16, 255,
    14, 18, 0, 1, 17, 255, 14, 18, 0, 4, 1, 0, 14, 18, 60, 6, 3, 0, 0, 0, 0, 1, 7, 255,
    22, 26, 0, 1, 7, 255, 22, 26, 0, 4, 2, 0, 16, 9, 60, 6, 11, 0, 0, 0, 80, 1, 7, 255,
    22, 26, 0, 1, 7, 255, 22, 26, 0, 1, 7, 255, 22, 26, 0, 4, 2, 0, 12, 7, 0, 6, 4, 0,
    0, 0, 40, 6, 10, 0, 0, 0, 60, 1, 8, 255, 22, 26, 0, 1, 8, 255, 22, 26, 0, 4, 2, 0,
    14, 18, 80, 6, 9, 0, 0, 0, 20, 1, 9, 255, 22, 26, 0, 1, 9, 255, 22, 26, 0, 4, 2, 0,
    14, 18, 30, 6, 5, 0, 0, 0, 20, 8, 90, 0, 16, 9, 0, 6, 6, 0, 0, 0, 30, 6, 12, 0,
    0, 0, 20, 1, 7, 255, 22, 26, 0, 1, 7, 255, 22, 26, 0, 1, 7, 255, 22, 26, 0, 1, 7, 255,
    22, 26, 0, 4, 2, 0, 14, 18, 40, 6, 7, 0, 0, 0, 60, 1, 8, 255, 12, 7, 0, 1, 8, 255,
    12, 7, 0, 1, 7, 255, 12, 7, 0, 1, 7, 255, 12, 7, 0, 1, 7, 255, 12, 7, 0, 4, 2, 0,
    12, 7, 0, 6, 8, 0, 0, 0, 100, 1, 7, 255, 16, 9, 0, 1, 7, 255, 16, 9, 0, 1, 7, 255,
    16, 9, 0, 1, 7, 255, 16, 9, 0, 1, 7, 255, 16, 9, 0, 4, 2, 0, 16, 9, 100, 1, 8, 255,
    20, 7, 0, 1, 8, 255, 20, 7, 0, 1, 7, 255, 20, 7, 0, 1, 7, 255, 20, 7, 0, 1, 7, 255,
    20, 7, 0, 4, 2, 0, 20, 7, 100, 1, 8, 255, 12, 7, 0, 1, 8, 255, 12, 7, 0, 1, 7, 255,
    12, 7, 0, 1, 7, 255, 12, 7, 0, 1, 7, 255, 12, 7, 0, 4, 2, 0, 12, 7, 100, 1, 7, 255,
    16, 9, 0, 1, 7, 255, 16, 9, 0, 1, 7, 255, 16, 9, 0, 1, 7, 255, 16, 9, 0, 1, 7, 255,
    16, 9, 0, 4, 2, 0, 16, 9, 100, 1, 8, 255, 20, 7, 0, 1, 8, 255, 20, 7, 0, 1, 7, 255,
    20, 7, 0, 1, 7, 255, 20, 7, 0, 1, 7, 255, 20, 7, 0, 4, 2, 0, 20, 7, 0, 0, 0, 0,
    0, 0,
};
static const nox_u8 msn_map_remnant_6[256] = {
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 114, 114, 114, 114, 46, 46, 46, 46,
    46, 46, 46, 46, 114, 46, 46, 46, 46, 46, 46, 114, 46, 46, 46, 46, 46, 46, 46, 46, 114, 46, 46, 46,
    46, 46, 46, 114, 46, 46, 46, 46, 46, 46, 46, 46, 114, 46, 46, 46, 46, 46, 46, 114, 46, 46, 46, 46,
    46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 115, 115, 115, 115, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 99, 99, 99, 99, 99, 99, 99, 99, 46, 99, 99, 99, 99, 99, 99, 99,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 114, 114, 114, 114, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
    46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46, 46,
};
/* words of remnant-6: number, English, Danish; 0 the task, 1 won, 2 lost */
static const char *const msn_words_remnant_6[] = {
    "Build an army first.|Keep the ring's three places clear:|west, middle, east, north wall.", "Byg en h\303\246r f\303\270rst.|Hold ringens tre pladser fri:|vest, midt og \303\270st, p\303\245 nordmuren.",
    "The three places are ours.|The names are read.", "De tre pladser er vores.|Navnene er l\303\246st op.",
    "The minehead fell, or time ran out.|The names are not read.", "Minen er faldet, eller tiden er ude.|Navnene bliver ikke l\303\246st.",
    "The ship is on the radar.|It is empty, and it is coming.", "Skibet er p\303\245 radaren.|Det er tomt, og det kommer.",
    "Mandate troopers come up here.|Hold the three places: west,|middle and east, on the north wall.", "Mandatets astronauter kommer op.|Vi har tre pladser. Hold dem.",
    "A stone hits place 2 in 20 seconds.|Move your units off place 2.", "Om 20 sekunder rammer en sten|plads 2. Flyt dine fra den.",
    "A Mandate stone hits place 2.|We hold the other two places.", "En sten fra Mandatet rammer plads 2.|Vi holder de to andre pladser.",
    "The ship will be over the ring|in one minute. Get the army ready.", "Skibet er over ringen om et minut.|Stil h\303\246ren ved pladserne.",
    "The ship is over the ring.|Keep all three places clear.|For a minute.", "Skibet er over ringen.|Hold alle tre pladser fri.|I et minut.",
    "Two petrels stand on the south side.|They shoot from eight tiles.", "To stormsvaler st\303\245r p\303\245 syd-siden.|De skyder fra otte felter.",
    "Two bulwarks come to the minehead.|Keep the oxen by it.", "To bolv\303\246rker kommer til minen.|Hold okserne ved den.",
    "The whisper takes over a machine.|A machine under half health|falls to it in 4 s, within 3 tiles.", "Hvisker overtager en maskine.|En maskine under halvt liv|tages p\303\245 4 s, inden for 3 felter.",
    "Four troopers come to the minehead.|Keep the army by it.", "Fire astronauter kommer til minen.|Hold h\303\246ren ved den.",
    0};
/* the goal of remnant-6: English, Danish */
static const char *const msn_goal_remnant_6[] = {
    "Rock ring clear before the clock is 0", "Klippe-ringen fri før uret er nul", 0};
/* by side * 6 + number: the goal line (English, Danish), 0 when not made yet */
static const char *const *const nox_msn_goal[18] = {msn_goal_quorum_1, msn_goal_quorum_2, msn_goal_quorum_3, msn_goal_quorum_4, msn_goal_quorum_5, msn_goal_quorum_6, msn_goal_mandate_1, msn_goal_mandate_2, msn_goal_mandate_3, msn_goal_mandate_4, msn_goal_mandate_5, msn_goal_mandate_6, msn_goal_remnant_1, msn_goal_remnant_2, msn_goal_remnant_3, msn_goal_remnant_4, msn_goal_remnant_5, msn_goal_remnant_6};
/* by side * 6 + number; 0: not made yet */
static const nox_u8 *const nox_msn_rules[18] = {msn_rules_quorum_1, msn_rules_quorum_2, msn_rules_quorum_3, msn_rules_quorum_4, msn_rules_quorum_5, msn_rules_quorum_6, msn_rules_mandate_1, msn_rules_mandate_2, msn_rules_mandate_3, msn_rules_mandate_4, msn_rules_mandate_5, msn_rules_mandate_6, msn_rules_remnant_1, msn_rules_remnant_2, msn_rules_remnant_3, msn_rules_remnant_4, msn_rules_remnant_5, msn_rules_remnant_6};
/* by side * 6 + number; 0: not made yet */
static const nox_u8 *const nox_msn_map[18] = {msn_map_quorum_1, msn_map_quorum_2, msn_map_quorum_3, msn_map_quorum_4, msn_map_quorum_5, msn_map_quorum_6, msn_map_mandate_1, msn_map_mandate_2, msn_map_mandate_3, msn_map_mandate_4, msn_map_mandate_5, msn_map_mandate_6, msn_map_remnant_1, msn_map_remnant_2, msn_map_remnant_3, msn_map_remnant_4, msn_map_remnant_5, msn_map_remnant_6};
/* by side * 6 + number; 0: not made yet */
static const char *const *const nox_msn_words[18] = {msn_words_quorum_1, msn_words_quorum_2, msn_words_quorum_3, msn_words_quorum_4, msn_words_quorum_5, msn_words_quorum_6, msn_words_mandate_1, msn_words_mandate_2, msn_words_mandate_3, msn_words_mandate_4, msn_words_mandate_5, msn_words_mandate_6, msn_words_remnant_1, msn_words_remnant_2, msn_words_remnant_3, msn_words_remnant_4, msn_words_remnant_5, msn_words_remnant_6};

#endif
