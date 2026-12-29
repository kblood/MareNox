/* with: quiet */
/* The save head keeps the war's game time whole (saves.c, included here so its head functions can be checked): 72000 ticks is
 * two hours, and the save list must show 120:00, not the 16-bit counter's wrap. The head is written to pc/built/saves-test.bin
 * and read back by check_path (the core's part is not in the file, so check_path refuses it, but only after the head is read).
 * The file is removed again. No device. Prints a line a check; exit 1 when a check fails. */
#include <stdio.h>
#include <string.h>
#include "../saves.c"

#define SAVES_FILE "pc/built/saves-test.bin"
static int bad;

static void expect(const char *what, int got, int want)
{
    printf("%s: %s (got %lu, want %lu)\n", got == want ? "ok  " : "FAIL", what, (unsigned long)got, (unsigned long)want);
    if (got != want) bad++;
}

static void head_round_trip(u32 ticks)
{
    SaveInfo si, back;
    u8 hb[PC_FIXED + SAVE_SAY + 2];
    FILE *f;
    int hl;
    memset(&si, 0, sizeof si);
    si.kind = 0, si.side = 1, si.map = 2, si.level = 1, si.speed = 2;
    si.cam_x = 40, si.cam_y = 50, si.made = 300, si.lost = 7;
    si.ticks = ticks;
    si.when = 1234567;
    si.say_n = 0;
    hl = head_bytes(&si, hb);
    f = fopen(SAVES_FILE, "wb");
    if (!f) {
        printf("FAIL cannot write %s (run from the repository folder)\n", SAVES_FILE);
        bad++;
        return;
    }
    fwrite(hb, 1, (size_t)hl, f);
    fclose(f);
    memset(&back, 0, sizeof back);
    check_path(SAVES_FILE, &back);             /* refused for the missing core, after the head is read into back */
    expect("game time whole", back.ticks == ticks, 1);
    expect("made kept", back.made == 300, 1);
    expect("lost kept", back.lost == 7, 1);
    expect("time saved kept", back.when == 1234567, 1);
    expect("speed kept", back.speed == 2, 1);
    remove(SAVES_FILE);
}

int main(void)
{
    head_round_trip(72000);            /* two hours: past the 16-bit counter */
    head_round_trip(4000000000u);      /* the widest value the head keeps */
    printf("save checks: %s\n", bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
