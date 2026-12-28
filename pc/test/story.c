/* with: quiet */
/* The story: ten moments of five scenes, drawn as story_play draws them, then a whole scene played with answers.
 *   python pc/build.py test story
 *   ./pc/built/test-story.exe test-results/story/moments.txt     (shots: the script of the moments, see test-results/story)
 * Each moment is drawn, then one plat_frame: the script's shot writes it to a PNG. story.c is included here, not
 * built beside it: build.py names objects by file stem, and both files are called story.c. */
#include <stdio.h>
#include "../story.c"

static const struct {
    const char *scene;
    int lang;                             /* 0 English, 1 Danish */
    u32 combo;                            /* the answers: bit i = pick i + 1 is 2 */
    u32 ms;                               /* the scene's time: frame * 80 ms (12.5 frames a second) */
} MOMENT[] = {
    {"intro", 1, 0, 14500},               /* 181, the skip hint card, all typed */
    {"intro", 0, 0, 14500},               /* 181, the same in English */
    {"intro", 1, 0, 4800},                /* 60 */
    {"intro", 0, 0, 34400},               /* 430 */
    {"end-quorum", 1, 0, 16000},          /* 200, first answer */
    {"end-quorum", 1, 1, 20800},          /* 260, second answer */
    {"defeat", 1, 0, 4800},               /* 60 */
    {"defeat", 0, 0, 2400},               /* 30 */
    {"quorum-2", 0, 0, 4800},             /* 60 */
    {"quorum-2", 1, 0, 24000},            /* 300 */
    {"remnant-3", 1, 0, 7200},            /* 90 */
    {"remnant-3", 0, 0, 16000}            /* 200 */
};

int main(int argc, char **argv)
{
    int i, bad = 0;
    if (plat_start(argc, argv)) return 1;
    if (pak_start()) {
        printf("no MARENOX.DAT: python pc/pack.py\n");
        return 1;
    }
    base_palette();
    for (i = 0; i < (int)(sizeof MOMENT / sizeof *MOMENT); i++) {
        int r = story_still(MOMENT[i].scene, MOMENT[i].lang, MOMENT[i].combo, MOMENT[i].ms);
        printf("moment %2d %-12s lang %d combo %u at %6u ms: %s\n", i + 1, MOMENT[i].scene, MOMENT[i].lang,
               (unsigned)MOMENT[i].combo, (unsigned)MOMENT[i].ms, r ? "NO SUCH SCENE" : "drawn");
        if (r) bad++;
        plat_frame();
    }
    printf("moments: %d of %d drawn\n", (int)(sizeof MOMENT / sizeof *MOMENT) - bad, (int)(sizeof MOMENT / sizeof *MOMENT));
    /* playback: the script's keys answer the choose of end-quorum (Danish), then Esc leaves intro (English) */
    lang = 1;
    i = story_play("end-quorum");
    printf("play end-quorum da: returned %d\n", i);
    lang = 0;
    i = story_play("intro");
    printf("play intro en: returned %d\n", i);
    plat_end();
    return bad ? 1 : 0;
}
