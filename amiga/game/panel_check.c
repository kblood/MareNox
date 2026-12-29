/* Play the Mandate input fixture through the ordinary mouse and key handlers. */
#include "../../core/maps/maps.h"
#include "../bench/tell.h"
#include "../test-panel/replay.h"
#include "disk.h"
#include "input.h"
#include "screen.h"
#include "text.h"
#include "war.h"

int main(void)
{
    int word;
    tell_start();
    scr_start();
    in_start();
    dk_start();
    if (txt_font(dk_file("font", 0)) || txt_words(dk_file("words", 0)))
        return 1;                    /* the font and the words, as main.c loads them for the title and the story */
    replay_start();
    war_begin(0);
    scr_on();
    for (;;) {
        war_frame();
        for (word = REPLAY_POWER; word <= REPLAY_ATTACKING; word++)
            told[word] = (nox_u16)replay_count(word);
        told[TELL_STATE] = ST_WAR;
    }
    return 0;
}
