/* with: saves.c view.c hand.c quiet */
/* Saved games, checked without a window: the free war and a mission of each side are played 1500 ticks, saved, played 1500 more,
 * loaded, and played 1500 more: the state must be the same as the first time (the core's bytes, read out with nox_save). Then
 * the files are damaged byte by byte at 200 places, cut short, made longer and given a foreign text: each must be refused by
 * save_info, and the good one still loads after that. Run it with MARENOX_SANITIZE=1 too. Prints one line a check; exit 1 on a
 * failed check. The files go to plat_save_file: the folder of NOX_DATA, or pc/built. */
#include <stdio.h>
#include <string.h>
#include "pc.h"
#include "../../core/missions.h"
#include "../../core/maps/maps.h"
#include "../../core/save.h"

static int fails;
static u32 sum_a, sum_b;
static void sum_put(const void *bytes, nox_u16 n)
{
    const u8 *b = bytes;
    while (n--) {
        sum_a = (sum_a + *b) & 0xFFFF;
        sum_b = (sum_b + sum_a) & 0xFFFF;
        b++;
    }
}

/* the whole state of the war as one number (the core's bytes, through save.h) */
static u32 state_sum(int idx, const u8 *row)
{
    sum_a = 1, sum_b = 0;
    if (row) nox_save_mission((nox_u8)idx, row);
    nox_save(sum_put);
    return sum_a | sum_b << 16;
}

static void check(int ok, const char *what)
{
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static void ticks(int n)
{
    while (n-- > 0) nox_tick();
}


/* a free war: Quorum against Mandate on the open map */
static void free_start(void)
{
    nox_start(map_open, 0, 1, (nox_u8)(4242 % NOX_SUN_LOOP), 4242);
    nox_put_bld(NOX_B_CORE, 3, 3);
    nox_put_bld(NOX_B_LANDING, 26, 27);
    nox_computer(1);
    nox_level(1, 1);
}

static void save_pc(int place, int kind, int idx, int side, int map)
{
    SaveInfo si;
    memset(&si, 0, sizeof si);
    si.kind = kind;
    si.idx = idx;
    si.side = side;
    si.map = map;
    si.level = 1;
    si.speed = 2;
    si.cam_x = 96;
    si.cam_y = 48;
    si.made = 3;
    si.lost = 1;
    si.say_n = 0;
    check(save_write(place, &si, kind ? nox_msn_rules[idx] : 0) == 0, "the save is written");
}

/* the same check for one war: 1500 ticks, save, 1500 more (the sum S), load, 1500 more (must be S again) */
static void round_trip(const char *name, int place, int kind, int idx, int side, int map)
{
    SaveInfo si;
    u32 s1, s2;
    const u8 *row = kind ? nox_msn_rules[idx] : 0;
    ticks(1500);
    save_pc(place, kind, idx, side, map);
    ticks(1500);
    s1 = state_sum(idx, row);
    check(save_info(place, &si) == 0, "the save is read back whole");
    check(si.kind == kind && si.side == side && si.idx == (kind ? idx : 0) && si.map == map && si.made == 3 && si.lost == 1,
          "the head comes back as it went in");
    check(si.speed == 2 && si.cam_x == 96 && si.cam_y == 48 && si.level == 1, "speed, camera and level come back");
    check(save_load(place, &si, row) == 0, "the save loads");
    ticks(1500);
    s2 = state_sum(idx, row);
    printf("     %s: %08lx after 3000 ticks, %08lx after load and 1500 more\n", name, (unsigned long)s1, (unsigned long)s2);
    check(s1 == s2, name);
}

/* the saved file, byte by byte */
static long read_file(const char *path, u8 *buf, long max)
{
    FILE *f = fopen(path, "rb");
    long n;
    if (!f) return -1;
    n = (long)fread(buf, 1, (size_t)max, f);
    fclose(f);
    return n;
}

static void write_file(const char *path, const u8 *buf, long n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(buf, 1, (size_t)n, f);
    fclose(f);
}

static void damage_checks(void)
{
    static u8 good[200000], bad[200000];
    static SaveInfo tmp;
    long n, k, pos, cut[4];
    int refused = 0, i;
    const char *from = plat_save_file("NOX1.SAV"), *to = plat_save_file("NOX2.SAV");
    n = read_file(from, good, (long)sizeof good);
    check(n > 40, "a save file is there to damage");
    if (n <= 40) return;
    for (k = 0; k < 200; k++) {
        pos = k * n / 200;
        memcpy(bad, good, (size_t)n);
        bad[pos] = (u8)(bad[pos] ^ (u8)(k % 255 + 1));
        write_file(to, bad, n);
        if (save_info(1, &tmp) != 0) refused++;
    }
    check(refused == 200, "damaged at 200 places: every one is refused");
    cut[0] = 0, cut[1] = 5, cut[2] = n / 2, cut[3] = n - 1;
    refused = 0;
    for (i = 0; i < 4; i++) {
        write_file(to, good, cut[i]);
        if (save_info(1, &tmp) != 0) refused++;
    }
    check(refused == 4, "cut short: refused");
    memcpy(bad, good, (size_t)n);
    write_file(to, bad, n + 1);
    bad[n] = 0x5A;
    check(save_info(1, &tmp) != 0, "a byte too long: refused");
    write_file(to, (const u8 *)"this is not a saved game at all, it is a text", 46);
    check(save_info(1, &tmp) != 0, "a foreign text: refused");
    save_clear(1);
    check(save_info(1, &tmp) == SAVE_NONE, "a cleared place is empty");
    check(save_info(0, &tmp) == 0, "the good save is still whole");
}

static int there(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != 0;
}

/* the old save is kept until the new one stands, and a change that stopped half way is finished at the start (save_recover) */
static void swap_checks(void)
{
    static u8 good[200000];
    static SaveInfo tmp;
    char sav[300], old[300], nw[300];
    long n;
    strcpy(sav, plat_save_file("NOX2.SAV"));
    strcpy(old, plat_save_file("NOX2.OLD"));
    strcpy(nw, plat_save_file("NOX2.NEW"));
    free_start();
    save_pc(1, 0, 0, 0, 0);
    n = read_file(sav, good, (long)sizeof good);
    check(n > 40 && !there(old) && save_info(1, &tmp) == 0, "a save put in place leaves no old one");
    if (n <= 40) return;
    remove(sav);
    write_file(old, good, n);
    save_recover();
    check(there(sav) && !there(old) && save_info(1, &tmp) == 0, "a stop with the old one moved away: the old one comes back");
    remove(sav);
    write_file(nw, good, n);
    write_file(old, good, n);
    save_recover();
    check(there(sav) && !there(old) && !there(nw), "a stop after the new one was written: the new one is the save");
    write_file(old, good, n);
    save_recover();
    check(there(sav) && !there(old) && save_info(1, &tmp) == 0, "a left over old one beside a save is removed");
    remove(sav);
    remove(nw);
    write_file(nw, good, 100);
    write_file(old, good, n);
    save_recover();
    check(there(sav) && !there(old) && save_info(1, &tmp) == 0, "a cut new one is left alone and the old one comes back");
    remove(nw);
    save_clear(1);
}

int main(void)
{
    static SaveInfo si;
    free_start();
    round_trip("free war, Quorum against Mandate", 0, 0, 0, 0, 0);
    if (nox_mission(nox_msn_rules[0], nox_msn_map[0], 77)) {
        printf("FAIL the mission does not start\n");
        return 1;
    }
    round_trip("mission quorum-1", 1, 1, 0, 0, 0);
    if (nox_mission(nox_msn_rules[6], nox_msn_map[6], 78)) {
        printf("FAIL the mission does not start\n");
        return 1;
    }
    round_trip("mission mandate-1", 2, 1, 6, 1, 0);
    if (nox_mission(nox_msn_rules[12], nox_msn_map[12], 79)) {
        printf("FAIL the mission does not start\n");
        return 1;
    }
    round_trip("mission remnant-1", 3, 1, 12, 2, 0);
    check(save_info(3, &si) == 0 && si.kind == 1 && si.idx == 12, "the mission's number is in the head");
    free_start();
    round_trip("free war again", 0, 0, 0, 0, 0);
    damage_checks();
    swap_checks();
    if (fails) printf("%d FAILED\n", fails);
    else printf("all checks passed\n");
    return fails ? 1 : 0;
}
