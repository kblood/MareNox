/* The game on the Amiga (main.c): the title with the logo, the campaign (the sides, six missions each: the briefing, the war,
   the win or the loss), the free war, how to play, and the language (English or Danish). Plain C89. */
#include "../../core/nox.h"
#include "../bench/tell.h"
#include "../disk/floppy_hw.h"
#include "campaign.h"
#ifdef PLAY_TEST
#include "play.h"
#endif
#include "disk.h"
#include "input.h"
#include "scene.h"
#include "screen.h"
#include "sfx.h"
#include "text.h"
#include "ui.h"
#include "war.h"
#include "words_ids.h"

#define ROW_Y 160                    /* the first row of a menu (16 lines a row, in the text area) */
#define FREE_Y 152                   /* the free war's five rows fit only from the top of the text area */
#define LOGO_Y 6                     /* the logo on the picture */

static const char *const SIDE_KEY[3] = {"quorum", "mandate", "remnant"};
static const char *const VICTORY[3] = {"quorum-victory", "mandate-victory", "remnant-victory"};

static int lang;                     /* 0 English, 1 Danish */
static int intro_seen, scenes_ready;
static int scene_skip, scene_restart;
static const nox_u8 *scenes_file;
static int free_side = 0, free_foe = 1, free_map = 0, free_level = 0;
static nox_u16 pal[32];              /* 0..15 the story's colours, 16..20 the logo's, the rest black */
static const nox_u8 *title_pic, *logo_pic;
static nox_u8 text[6][48];           /* the menus' own rows: the words with their numbers */

/* A stripe on the screen (the loading shows how far it got: stripe n is colour n + 1, from the top). */
static void stripe(int n)
{
    scr_fill(0, 16 * n, SCR_W, 12, n + 1);
}

/* Takes the fonts, the words, the palettes and the title's pictures from the disk. 0 when one is missing: then the screen
   shows the stripes up to the one that failed (its colour is the next one). Data memory is checked first. */
static int load_files(void);

/* The title's files, the motor on while they load (one spin-up for all of them). */
static int load_all(void)
{
    int r;
    dk_hold(1);
    r = load_files();
    if (!r) dk_hold(0);              /* keep the motor on for the save-track read */
    return r;
}

static int load_files(void)
{
    unsigned long size;
    const nox_u8 *f;
    volatile unsigned long *probe = (volatile unsigned long *)DATA_BASE;
    unsigned long keep = *probe;
    int i, n;

    *probe = 0xA5C3F00FUL;
    if (*probe != 0xA5C3F00FUL)
        return 0;
    *probe = keep;
    stripe(0);
    f = dk_file("font", &size);
    if (!f || txt_font(f))
        return 0;
    stripe(1);
    f = dk_file("words", &size);
    if (!f || txt_words(f))
        return 0;
    stripe(2);
    f = dk_file("palette", &size);
    if (!f)
        return 0;
    n = (int)(size / 2);
    if (n > 16)
        n = 16;
    for (i = 0; i < n; i++)
        pal[i] = (nox_u16)((f[2 * i] << 8) | f[2 * i + 1]);
    f = dk_file("logo-palette", &size);
    if (!f)
        return 0;
    for (i = 0; i < 5; i++)
        pal[16 + i] = (nox_u16)((f[2 * i] << 8) | f[2 * i + 1]);
    for (i = 21; i < 32; i++)
        pal[i] = 0;
    stripe(3);
    title_pic = dk_file("pic-00", &size);
    if (!title_pic)
        return 0;
    stripe(4);
    logo_pic = dk_file("logo", &size);
    return logo_pic != 0;
}

/* A scene or a war has drawn over the title's picture: the next menu draws it again (the logo takes seconds on a 68000,
   so the menus do not redraw it on every key). */
static int full_paint = 1;

/* The menus' screen: the title's picture and logo, the story's colours, no night, no keys waiting. The text area is
   cleared; the rows are drawn by ui_menu. */
static void menu_screen(void)
{
    told[TELL_STATE] = 0;
    scr_hide_pointer();
    scr_palette(pal, 0);
    scr_night(0, 0);
    if (full_paint) {
        scr_picture(title_pic);
        scr_logo(logo_pic, (SCR_W - 256) / 2, LOGO_Y);
        full_paint = 0;
    }
    in_flush();
    ui_clear_text();
}

static void row_word(struct ui_row *row, int id, int ok)
{
    row->s = txt_word(id, lang, &row->n);
    row->ok = ok;
}

/* A single prompt for a disk operation. The picture above the text stays in place. */
static int disk_problem_as(int status, int saving, int heading)
{
    struct ui_row rows[2];
    int at = 0, n, word, choice;
    const nox_u8 *s;
    scr_palette(pal, 0);
    scr_night(0, 0);
    ui_clear_text();
    word = heading;
    s = txt_word(word, lang, &n);
    ui_centre(157, 1, s, n);
    if (status == SAVE_NO_DISK) word = AW_DK_NO_DISK;
    if (status == SAVE_WRONG_DISK) word = AW_DK_WRONG_DISK;
    if (status == SAVE_PROTECTED) word = AW_DK_PROTECTED;
    if (status == SAVE_VERIFY) word = AW_DK_VERIFY;
    if (status == SAVE_DAMAGED) word = AW_SAVE_BROKEN;
    if (status == SAVE_MISSING) word = AW_WAR_NO_SAVE;
    if (status != SAVE_IO && status != SAVE_WRITE) {      /* these two have no line of their own: the heading says it */
        s = txt_word(word, lang, &n);
        ui_centre(175, 15, s, n);
    }
    row_word(&rows[0], AW_M_RETRY, 1);
    row_word(&rows[1], saving ? AW_DK_SKIP_SAVE : AW_M_GO_ON, 1);
    told[TELL_DISK_ERROR] = (nox_u16)status;
    do {
        choice = ui_menu(rows, 2, &at, 196, ST_DISK_ERROR);
    } while (choice == UI_LEFT || choice == UI_RIGHT);
    if (choice != UI_CHOSEN || at != 0)
        return 0;
    dk_retry_disk();
    return 1;
}

static int disk_problem(int status, int saving)
{
    return disk_problem_as(status, saving, saving ? AW_DK_WRITE : AW_DK_READ);
}

static void save_progress(void)
{
    SaveData progress;
    int side, k, r, force = 0;
    for (side = 0; side < SAVE_SIDES; side++)
        for (k = 0; k < SAVE_MISSIONS; k++)
            progress.won[side][k] = won[side][k];
    progress.lang = (nox_u8)lang;
    progress.sound = (nox_u8)sfx_volume();
    do {
        r = dk_progress_write(&progress, force);
        if (r == SAVE_OK) {
            told[TELL_SAVE_COUNT]++;
            return;
        }
        if (r == SAVE_IO) force = 1;     /* Try again after an unreadable record: the player allows writing over it */
    } while (disk_problem(r, 1));
}

static void restore_progress(void)
{
    SaveData progress;
    int side, k, r, found;
    do {
        r = dk_progress_read(&progress, &found);
        if (r == SAVE_OK) {
            if (found) {
                for (side = 0; side < SAVE_SIDES; side++)
                    for (k = 0; k < SAVE_MISSIONS; k++)
                        won[side][k] = progress.won[side][k];
                lang = progress.lang;
                war_set_lang(lang);
                sfx_set_volume(progress.sound);
                told[TELL_SAVE_RESTORED] = 1;
            }
            return;
        }
    } while (disk_problem(r, 0));
}

static int retry_scene(int status)
{
    if (scene_skip) return 0;
    scene_restart = disk_problem(status, 0);
    scene_skip = !scene_restart;
    in_cancel();
    return scene_restart;
}

/* Retry a failed asset before the scene can cache it as missing. Restart to repaint behind the prompt. */
static void scene(const char *name, int state)
{
    scene_skip = 0;
    do {
        scene_restart = 0;
        dk_retry = retry_scene;
        scene_play(name, lang, state);
        dk_retry = 0;
    } while (scene_restart);
    full_paint = 1;
}

/* The row text: a word with the number, then a space and a second word (for a mission's status). Returns the length. */
static int row_mission(nox_u8 *out, int cap, int num, int status)
{
    struct txt_arg a;
    int n, m, len, k;
    const nox_u8 *s;

    a.is_text = 0;
    a.num = num;
    a.s = 0;
    a.sn = 0;
    s = txt_word(AW_M_MISSION, lang, &n);
    m = txt_format(out, cap, s, n, &a, 1);
    if (m < cap)
        out[m++] = G_SPACE;
    s = txt_word(status, lang, &len);
    for (k = 0; k < len && m < cap; k++)
        out[m++] = s[k];
    return m;
}

/* The row text of a word with a text in it (%s): the side, the map, the computer's level. */
static int row_with(nox_u8 *out, int cap, int id, int word)
{
    struct txt_arg a;
    int n, m;
    const nox_u8 *s, *t;

    t = txt_word(word, lang, &a.sn);
    a.is_text = 1;
    a.num = 0;
    a.s = t;
    s = txt_word(id, lang, &n);
    m = txt_format(out, cap, s, n, &a, 1);
    return m;
}

/* The scene's names: "quorum-3" (a side's mission), "win-quorum" and "end-quorum" (a side's). */
static void scene_name(char *out, const char *a, const char *b)
{
    int i = 0;

    while (*a)
        out[i++] = *a++;
    out[i++] = '-';
    while (*b)
        out[i++] = *b++;
    out[i] = 0;
}

static void scene_mission(char *out, int side, int k)
{
    int i = 0;

    while (SIDE_KEY[side][i]) {
        out[i] = SIDE_KEY[side][i];
        i++;
    }
    out[i++] = '-';
    out[i++] = (char)('1' + k);
    out[i] = 0;
}

/* The war's pictures are read while the briefing stands (ui_page), so that the war begins without the wait. */
static int read_art(void)
{
    int repaint = 0;
    do {
        dk_clear_error();
        if (war_art()) return repaint;
        repaint = 1;
    } while (disk_problem(dk_error() ? dk_error() : SAVE_IO, 0));
    return -1;
}

/* One mission and the ones after it while they are won: the story, the briefing, the war, the win or the loss. */
static void play_from(int side, int k, const WarSave *saved)
{
    char name[24];

    if (saved) intro_seen = 1;
    while (!scenes_ready) {
        dk_clear_error();
        if (!scenes_file) scenes_file = dk_file("scenes", 0);
        scenes_ready = scene_load(scenes_file) == 0;
        if (!scenes_ready && !disk_problem(dk_error() ? dk_error() : SAVE_IO, 0))
            return;
    }
    for (;;) {
        const nox_u8 *blob;
        const nox_u8 *s, *go;
        int n, ngo, r;

        told[TELL_MISSION] = (nox_u16)(side * 6 + k + 1);
        do {
            dk_clear_error();
            blob = camp_mission(side * 6 + k);
        } while (!blob && disk_problem(dk_error() ? dk_error() : SAVE_IO, 0));
        if (!blob) return;
        if (!saved) {
            if (!intro_seen) {
                intro_seen = 1;
                scene("intro", ST_INTRO);
            }
            scene_mission(name, side, k);
            scene(name, ST_STORY);
            sfx_tune("briefing");
            scr_palette(pal, 0);                     /* a scene left early may have faded its colours to black, or be in a shadow */
            scr_night(0, 0);
            go = txt_word(AW_SAY_GO, lang, &ngo);    /* "Click or key to go on" */
            s = camp_text(blob, 0, lang, &n);        /* the task: word 0 */
            ui_clear_text();
            if (s && n && ui_page(s, n, go, ngo, ST_TASK))
                return;
            s = camp_text(blob, camp_count(blob), lang, &n);   /* the goal */
            ui_clear_text();
            if (s && ui_page(s, n, go, ngo, ST_GOAL))
                return;
            if (read_art() < 0)
                return;
        }
        r = camp_mission_war(blob, side * 6 + k, (nox_u16)scr_frames(), saved);
        saved = 0;
        full_paint = 1;
        menu_screen();
        if (r == CAMP_QUIT)
            return;
        if (r == CAMP_LOST) {
            sfx_tune("defeat");
            scene("defeat", ST_LOST);
            return;
        }
        won[side][k] = 1;
        save_progress();
        sfx_tune(VICTORY[side]);
        scene_name(name, "win", SIDE_KEY[side]);
        scene(name, ST_WON);
        if (r == CAMP_TO)
            return;
        if (k == 5) {
            scene_name(name, "end", SIDE_KEY[side]);
            scene(name, ST_STORY);
            if (won[0][5] && won[1][5] && won[2][5])
                scene("end-hidden", ST_STORY);
            return;
        }
        if (!camp_mission_available(side * 6 + k + 1))
            return;
        k++;
    }
}

/* The missions of one side: six rows, each with its status. Esc goes back. */
static void side_menu(int side)
{
    struct ui_row rows[6];
    int k, at = 0, r;

    for (;;) {
        menu_screen();
        for (k = 0; k < 6; k++) {
            int reached = k == 0 || won[side][k - 1];
            int made = camp_mission_available(side * 6 + k);
            int status = !made ? AW_M_NOTYET : won[side][k] ? AW_M_WON : reached ? AW_M_TODO : AW_M_LOCKED;
            int len = row_mission(text[k], sizeof text[k], k + 1, status);
            rows[k].s = text[k];
            rows[k].n = len;
            rows[k].ok = made && (won[side][k] || reached);
        }
        r = ui_menu(rows, 6, &at, ROW_Y, ST_MISSIONS);
        if (r == UI_BACK)
            return;
        if (r == UI_CHOSEN)
            play_from(side, at, 0);
    }
}

static void campaign_menu(void)
{
    struct ui_row rows[3];
    int at = 0, i, r;

    for (;;) {
        menu_screen();
        for (i = 0; i < 3; i++)
            row_word(&rows[i], AW_SIDE_QUORUM + i, 1);
        r = ui_menu(rows, 3, &at, ROW_Y, ST_SIDES);
        if (r == UI_BACK)
            return;
        if (r == UI_CHOSEN)
            side_menu(at);
    }
}

static void free_menu(void)
{
    struct ui_row rows[5];
    int at = 0, r;

    for (;;) {
        int len;
        menu_screen();
        len = row_with(text[0], sizeof text[0], AW_M_YOU, AW_SIDE_QUORUM + free_side);
        rows[0].s = text[0], rows[0].n = len, rows[0].ok = 1;
        len = row_with(text[1], sizeof text[1], AW_M_ENEMY, AW_SIDE_QUORUM + free_foe);
        rows[1].s = text[1], rows[1].n = len, rows[1].ok = 1;
        len = row_with(text[2], sizeof text[2], AW_M_MAP, AW_MAP_0 + free_map);
        rows[2].s = text[2], rows[2].n = len, rows[2].ok = 1;
        len = row_with(text[3], sizeof text[3], AW_M_LEVEL, AW_LVL_0 + free_level);
        rows[3].s = text[3], rows[3].n = len, rows[3].ok = 1;
        row_word(&rows[4], AW_M_START, 1);
        r = ui_menu(rows, 5, &at, FREE_Y, ST_FREE);
        if (r == UI_BACK)
            return;
        if (r == UI_CHOSEN && at == 4) {
            if (read_art() < 0)
                continue;
#ifdef PLAY_TEST
            camp_free_war(free_side, free_foe, free_map, free_level, PLAY_SEED);   /* the same war as the host's replay */
#else
            camp_free_war(free_side, free_foe, free_map, free_level, (nox_u16)scr_frames());
#endif
            full_paint = 1;
            menu_screen();
        } else if (r == UI_CHOSEN || r == UI_LEFT || r == UI_RIGHT) {
            int step = r == UI_LEFT ? 2 : 1;             /* one back is two on, of three */
            if (at == 0)
                free_side = (free_side + step) % 3;
            else if (at == 1)
                free_foe = (free_foe + step) % 3;
            else if (at == 2)
                free_map = (free_map + (r == UI_LEFT ? 7 : 1)) % 8;
            else if (at == 3)
                free_level = (free_level + step) % 3;
            if (free_side == free_foe)                   /* a side does not fight itself: the rules refuse such a war (as pc/game.c) */
                free_foe = (free_foe + step) % 3;
        }
    }
}

#define HOW_PAGES 7                           /* the pages of How to play (words AW_HOW_1 .. AW_HOW_7, as on the PC) */

/* the pages of How to play: the help page clears the whole screen, so the title's picture is painted again after it */
static void how_pages(void)
{
    int page = 0, n, kn, r;
    const nox_u8 *s, *keys;

    for (;;) {
        s = txt_word(AW_HOW_1 + page, lang, &n);
        keys = txt_word(AW_HOW_KEYS, lang, &kn);
        r = ui_help(s, n, page, HOW_PAGES, keys, kn, ST_HELP);
        if (r == 0)
            return;
        if (r < 0) {
            if (page > 0)
                page--;
        } else if (page == HOW_PAGES - 1) {
            return;
        } else {
            page++;
        }
    }
}

static void how_to(void)
{
    how_pages();
    full_paint = 1;
}

/* Continue the side with the most consecutive wins and a mission still open. */
static int next_mission(void)
{
    int side, k, next = -1, best = 0;
    for (side = 0; side < SAVE_SIDES; side++) {
        for (k = 0; k < SAVE_MISSIONS && won[side][k]; k++)
            ;
        if (k > best && k < SAVE_MISSIONS && camp_mission_available(side * SAVE_MISSIONS + k)) {
            best = k;
            next = side * SAVE_MISSIONS + k;
        }
    }
    return next;
}

static void resume_war(int slot)
{
    WarSave info;
    const nox_u8 *blob, *rules = 0, *map;
    int r, mission;
    do {
        r = dk_war_read(slot, &info);
        if (r == SAVE_OK) {
            mission = info.mission - 1;
            if (mission >= 0) {
                dk_clear_error();
                blob = camp_mission(mission);
                if (!blob || !camp_parts(blob, &rules, &map))
                    r = dk_error() ? dk_error() : SAVE_DAMAGED;
            }
            if (r == SAVE_OK && read_art() < 0)
                return;
            if (r == SAVE_OK)
                r = dk_war_load(&info, rules);
            if (r == SAVE_OK) {
                if (mission >= 0)
                    play_from(mission / SAVE_MISSIONS, mission % SAVE_MISSIONS, &info);
                else
                    camp_free_resume(&info);
                full_paint = 1;
                return;
            }
        }
    } while (disk_problem_as(r, 0, AW_WAR_READ));
}

/* A save place opens its war when its copy reads (SAVE_OK), or when it is damaged (the player is told so). Missing saves,
   a wrong disk and an unreadable copy give a grey row. */
static int war_ready(int r)
{
    return r == SAVE_OK || r == SAVE_DAMAGED;
}

/* Whether some save place opens a war (war_ready). The title reads the disk for this only when no mission is open. */
static int any_war(void)
{
    WarSave info;
    int slot, ready = 0;
    dk_hold(1);
    for (slot = 0; slot < WAR_SAVE_SLOTS && !ready; slot++)
        ready = war_ready(dk_war_read(slot, &info));
    dk_hold(0);
    return ready;
}

static void continue_game(int next)
{
    struct ui_row rows[WAR_SAVE_SLOTS + 1];
    WarSave info;
    int slot, at = 0, r, available;
    available = 0;
    dk_hold(1);
    for (slot = 0; slot < WAR_SAVE_SLOTS; slot++) {
        struct txt_arg number;
        r = dk_war_read(slot, &info);
        row_word(&rows[slot], AW_WAR_SLOT, war_ready(r));
        number.is_text = 0;
        number.num = slot + 1;
        number.s = 0;
        number.sn = 0;
        rows[slot].n = txt_format(text[slot], sizeof text[slot], rows[slot].s, rows[slot].n, &number, 1);
        rows[slot].s = text[slot];
        available |= rows[slot].ok;
    }
    dk_hold(0);
    menu_screen();
    if (available) {
        row_word(&rows[WAR_SAVE_SLOTS], AW_WAR_CAMPAIGN, next >= 0);
        do {
            r = ui_menu(rows, WAR_SAVE_SLOTS + 1, &at, ROW_Y, ST_TITLE);
        } while (r == UI_LEFT || r == UI_RIGHT);
        if (r != UI_CHOSEN) return;
        if (at < WAR_SAVE_SLOTS) {
            resume_war(at);
            return;
        }
    }
    if (next >= 0)
        play_from(next / SAVE_MISSIONS, next % SAVE_MISSIONS, 0);
    else {
        int n, nk;
        const nox_u8 *s = txt_word(AW_WAR_NO_SAVE, lang, &n);
        const nox_u8 *keys = txt_word(AW_SAY_GO, lang, &nk);
        ui_page(s, n, keys, nk, ST_TITLE);
    }
}

static struct ui_row title_rows[6];
static int war_known;                    /* the save places have been read at least once (title_war) */
static int war_found;                    /* a save place opens a war, by that read */
static unsigned long war_read_at;        /* dk_war_writes() at that read: a war saved since means the places are read again */

/* The title's check of the save places for Continue (ui_menu_after: the rows are on the screen, Continue grey, while it
   reads). Enables Continue when a war is saved; returns 1 when the row changed, so the menu draws it again. */
static int title_war(void)
{
    int found = any_war();
    int changed = title_rows[5].ok != found;
    title_rows[5].ok = found;
    war_found = found;
    war_known = 1;
    war_read_at = dk_war_writes();
    return changed;
}

static void title_menu(void)
{
    struct ui_row *rows = title_rows;
    struct txt_arg volume;
    int at = 0, r, before_lang = lang, before_sound = sfx_volume();

    for (;;) {
        int next = next_mission(), check;
        menu_screen();
        sfx_tune("title");
        /* Continue needs a won mission or a saved war. With no mission open, the save places are read once, after the rows are
           drawn (Continue grey until then), and read again only after a war was saved since (dk_war_writes). */
        check = next < 0 && (!war_known || war_read_at != dk_war_writes());
        row_word(&rows[0], AW_M_CAMPAIGN, 1);
        row_word(&rows[1], AW_M_FREE, 1);
        row_word(&rows[2], AW_M_HOWTO, 1);
        row_word(&rows[3], AW_M_LANG, 1);
        row_word(&rows[4], AW_M_SOUND, 1);
        volume.is_text = 0;
        volume.num = sfx_volume();
        volume.s = 0;
        volume.sn = 0;
        rows[4].n = txt_format(text[4], sizeof text[4], rows[4].s, rows[4].n, &volume, 1);
        rows[4].s = text[4];
        row_word(&rows[5], AW_M_CONTINUE, next >= 0 || (!check && war_found));     /* grey when neither a won mission nor a saved war is open */
        told[TELL_LANG] = (nox_u16)lang;
        r = ui_menu_after(rows, 6, &at, ROW_Y, ST_TITLE, check ? title_war : 0);
        if (at == 4 && (r == UI_CHOSEN || r == UI_LEFT || r == UI_RIGHT)) {
            int change = r == UI_LEFT ? -1 : 1;
            sfx_set_volume((sfx_volume() + change + 9) % 9);
        } else if (at == 3 && r == UI_CHOSEN) {
            lang = !lang;
            war_set_lang(lang);
        } else if (r == UI_BACK || r == UI_CHOSEN) {
            if (lang != before_lang || sfx_volume() != before_sound) {
                save_progress();
                before_lang = lang;
                before_sound = sfx_volume();
            }
            if (r == UI_BACK) continue;
            if (at == 0)
                campaign_menu();
            else if (at == 1)
                free_menu();
            else if (at == 2)
                how_to();
            else if (at == 5)
                continue_game(next);
        }
    }
}

int main(void)
{
    tell_start();                    /* no operating system: its interrupts and DMA are off */
    scr_start();
    in_start();
    dk_start();
    nox_floppy_poll = in_poll;
    ui_meanwhile = read_art;
    sfx_start();
    /* while the files load: a stripe for each file that came (stripe n is colour n + 1); a failure stops it there */
    pal[1] = 0x0FFF;
    pal[2] = 0x0F00;
    pal[3] = 0x00F0;
    pal[4] = 0x000F;
    pal[5] = 0x0FF0;
    pal[6] = 0x0F0F;
    scr_palette(pal, 0);             /* scr_start has cleared the screen */
    scr_on();
    told[TELL_STATE] = ST_LOADING;
    if (!load_all())
        for (;;)
            scr_frame();
    restore_progress();
    dk_hold(0);
    title_menu();
    return 0;
}
