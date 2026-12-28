/* The panel's words: English and Danish, one table. Index = the TX_ id. Danish letters are written AE, OE, AA
   until the panel's alphabet has slots for the real ones (AE, OE and AA are the only forms the 3 x 5 font can show now). */
#ifndef TEXTS_H
#define TEXTS_H

enum {
    TX_SAND,
    TX_HELIUM,
    TX_POWER,
    TX_MAP,
    TX_CHOSEN,
    TX_HEALTH,
    TX_ORDER,
    TX_COUNT
};

static const char *const texts_en[TX_COUNT] = {
    "SAND", "HELIUM", "POWER", "MAP", "CHOSEN", "HEALTH", "ORDER"
};

static const char *const texts_da[TX_COUNT] = {
    "SAND", "HELIUM", "STROEM", "KORT", "VALGT", "LIV", "ORDRE"
};

#endif
