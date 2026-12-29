/* The campaign and the free war on the Amiga (campaign.h). The missions are the disk's blobs (amiga/disk/campaign_files.py):
   the rules run by core/mission.c, the map, and the words. Plain C89. */
#include "../../core/nox.h"
#include "../../core/mission.h"
#include "../../core/save.h"
#include "../bench/tell.h"
#include "box.h"
#include "campaign.h"
#include "disk.h"
#include "input.h"
#include "panel.h"
#include "setup.h"
#include "sfx.h"
#include "text.h"
#include "war.h"
#include "words_ids.h"

nox_u8 won[3][6];

static const nox_u8 *blobs[CAMP_MISSIONS];           /* kept once read */
static const nox_u8 MAIN[3] = {NOX_B_CORE, NOX_B_LANDING, NOX_B_MINEHEAD};

static void mission_name(char *name, int idx)
{
    static const char NAME[] = "mission-00";
    int i;
    for (i = 0; i < 11; i++) name[i] = NAME[i];
    name[8] = (char)('0' + idx / 10);
    name[9] = (char)('0' + idx % 10);
}

int camp_mission_available(int idx)
{
    char name[12];
    unsigned long size;
    if (idx < 0 || idx >= CAMP_MISSIONS) return 0;
    if (blobs[idx]) return 1;
    mission_name(name, idx);
    return dk_size(name, &size) == 0;
}

const nox_u8 *camp_mission(int idx)
{
    char name[12];

    if (idx < 0 || idx >= CAMP_MISSIONS)
        return 0;
    if (!blobs[idx]) {
        mission_name(name, idx);
        blobs[idx] = dk_file(name, 0);
    }
    return blobs[idx];
}

/* The words of the boxes: a word of the words file in the war's language, with its numbers put in (nn of them, at most 2). */
static int word_fmt(nox_u8 *out, int cap, int id, const int *nums, int nn)
{
    struct txt_arg a[2];
    int n = 0, i;
    const nox_u8 *s = txt_word(id, war_get_lang(), &n);
    if (!s)
        return 0;
    for (i = 0; i < nn && i < 2; i++) {
        a[i].is_text = 0;
        a[i].num = nums[i];
        a[i].s = 0;
        a[i].sn = 0;
    }
    return txt_format(out, cap, s, n, a, nn);
}

/* a word as it is, in the war's language, cut to cap glyphs */
static int word_plain(nox_u8 *out, int cap, int id)
{
    int n = 0, i;
    const nox_u8 *s = txt_word(id, war_get_lang(), &n);
    if (!s)
        return 0;
    if (n > cap)
        n = cap;
    for (i = 0; i < n; i++)
        out[i] = s[i];
    return n;
}

/* one of the box's choices: its text in buf[nr], the code the war returns for it */
static void add_row(struct box_row *rows, nox_u8 (*buf)[32], int *nr, int *codes, int code, int id)
{
    rows[*nr].s = buf[*nr];
    rows[*nr].n = word_plain(buf[*nr], 32, id);
    rows[*nr].ok = 1;
    codes[*nr] = code;
    (*nr)++;
}

/* our main building of side stands (the PC's main_stands: a building of the main kind, as the mission's loss counts them) */
static int main_stands(int side)
{
    int k;
    for (k = 0; k < NOX_BPS; k++)
        if (b_kind[k] == MAIN[side])
            return 1;
    return 0;
}

/* the mission's timetable puts a main building of our side in (a mission without one has none) */
static int main_in_timetable(const nox_u8 *rules, int side)
{
    const nox_u8 *t;
    if (!rules)
        return 0;
    for (t = rules + rules[18]; t[1] != NOX_MO_END; t += 6)
        if ((t[1] == NOX_MO_HOUSE || t[1] == NOX_MO_RAISE) && t[2] == MAIN[side])
            return 1;
    return 0;
}

/* How far a lost war was: the first goal of the win list that is not met, as a line in out (the helium, the things to destroy,
   the time missing). Returns its length, or 0 when no goal stands in the rules. */
static int goal_progress(const nox_u8 *rules, unsigned long secs, nox_u8 *out, int cap)
{
    const nox_u8 *c;
    int nums[2], i, gone;
    unsigned long v;
    if (!rules)
        return 0;
    for (c = rules + rules[16]; *c; c += 6) {
        v = (unsigned long)(c[1] | (c[2] << 8));
        if (c[0] == NOX_MC_HELIUM && (unsigned long)(g_he4[0] >> 2) < v) {
            nums[0] = (int)(g_he4[0] >> 2);
            nums[1] = (int)v;
            return word_fmt(out, cap, AW_M_HE_OF, nums, 2);
        }
        if (c[0] == NOX_MC_GONE) {
            for (gone = 0, i = 0; i < 8; i++)
                if ((c[1] & (1 << i)) && g_tag[i] == NOX_GONE)
                    gone++;
            if (gone < c[2]) {
                nums[0] = c[2] - gone;
                return word_fmt(out, cap, AW_M_TO_DESTROY, nums, 1);
            }
        }
        if (c[0] == NOX_MC_TIME && secs < v) {
            nums[0] = (int)((v - secs) / 60);
            nums[1] = (int)((v - secs) % 60);
            return word_fmt(out, cap, AW_M_TIME_MISSING, nums, 2);
        }
    }
    return 0;
}

/* Esc in a war: Leave, Go on (selected first), or Save. */
static int leave_box(void)
{
    static nox_u8 head[40], leave[40], go[32];
    struct box_text lines[1];
    struct box_row rows[3];
    int pick;
    lines[0].s = head;
    lines[0].n = word_plain(head, sizeof head, AW_LEAVE_HEAD);
    lines[0].colour = PC_CYAN2;
    rows[0].s = leave;
    rows[0].n = word_plain(leave, sizeof leave, AW_LEAVE_LEAVE);
    rows[0].ok = 1;
    rows[1].s = go;
    rows[1].n = word_plain(go, sizeof go, AW_M_GO_ON);
    rows[1].ok = 1;
    rows[2].s = txt_word(AW_M_SAVE, war_get_lang(), &rows[2].n);
    rows[2].ok = 1;
    told[TELL_LEAVE] = 1;
    pick = box_show(lines, 1, rows, 3, 1);
    told[TELL_LEAVE] = pick == 0 ? 2 : pick == 1 ? 3 : 4;
    return pick;
}

static int save_result(int status, int slot)
{
    struct box_text lines[2];
    struct box_row rows[2];
    nox_u8 message[40];
    int lang = war_get_lang(), n = 1, word = 0;
    lines[0].colour = PC_CYAN2;
    rows[0].ok = rows[1].ok = 1;
    war_redraw_now();
    if (status == SAVE_OK) {
        int number = slot + 1;
        lines[0].s = message;
        lines[0].n = word_fmt(message, sizeof message, AW_SAVE_DONE, &number, 1);
        rows[0].s = txt_word(AW_M_GO_ON, lang, &rows[0].n);
        box_show(lines, 1, rows, 1, 0);
        return 0;
    }
    told[TELL_DISK_ERROR] = (nox_u16)status;
    lines[0].s = txt_word(AW_WAR_WRITE, lang, &lines[0].n);
    if (status == SAVE_NO_DISK) word = AW_DK_NO_DISK;
    if (status == SAVE_WRONG_DISK) word = AW_DK_WRONG_DISK;
    if (status == SAVE_PROTECTED) word = AW_DK_PROTECTED;
    if (status == SAVE_IO) word = AW_WAR_OLD_READ;     /* the place's old save did not read: Try again may write over it */
    /* SAVE_WRITE: the drive refused the write; the header says the war could not be saved, and no old copy is blamed. */
    if (status == SAVE_VERIFY) word = AW_DK_VERIFY;
    if (word) {
        lines[1].s = txt_word(word, lang, &lines[1].n);
        lines[1].colour = PC_WHITE;
        n++;
    }
    rows[0].s = txt_word(AW_M_RETRY, lang, &rows[0].n);
    rows[1].s = txt_word(AW_DK_SKIP_SAVE, lang, &rows[1].n);
    return box_show(lines, n, rows, 2, 1) == 0;
}

static void save_war(int mission)
{
    struct box_text head;
    struct box_row rows[WAR_SAVE_SLOTS];
    nox_u8 names[WAR_SAVE_SLOTS][32];   /* txt_format keeps 12 of them free for a number */
    WarSave info;
    unsigned long made, lost;
    int i, slot, status, force;
    head.s = txt_word(AW_M_SAVE_HEAD, war_get_lang(), &head.n);
    head.colour = PC_CYAN2;
    for (i = 0; i < WAR_SAVE_SLOTS; i++) {
        int number = i + 1;
        rows[i].s = names[i];
        rows[i].n = word_fmt(names[i], sizeof names[i], AW_WAR_SLOT, &number, 1);
        rows[i].ok = 1;
    }
    war_redraw_now();
    slot = box_show(&head, 1, rows, WAR_SAVE_SLOTS, 0);
    if (slot < 0) return;
    war_counts(&made, &lost);
    info.made = (unsigned short)made;
    info.lost = (unsigned short)lost;
    info.checksum = nox_checksum();
    info.mission = (unsigned char)(mission + 1);
    info.x = (unsigned char)cam_x;
    info.y = (unsigned char)cam_y;
    info.speed = (unsigned char)(pnl_running_speed() | (pnl_speed() ? 0 : WAR_SAVE_PAUSED));
    info.battle = (unsigned char)sfx_battle_left();
    force = 0;
    for (;;) {
        status = dk_war_write(slot, &info, force);
        if (!save_result(status, slot)) return;
        if (status == SAVE_IO) force = 1;     /* Try again after an unreadable copy: the player allows writing over it */
        dk_retry_disk();
    }
}

/* The end box's lines: at most this many (the box_text array of war_end). A line past the last is not added. The most a box has
   is 7: the head, the draw line (a free war only, which has no mission text), time, built, lost, one or two lines of the reason,
   and the goal. */
#define END_LINES 8

/* Adds a line to the end box (lines, nl lines so far) and returns the new count; nothing is written past END_LINES. */
static int end_line(struct box_text *lines, int nl, const nox_u8 *s, int n, int colour)
{
    if (nl >= END_LINES)
        return nl;
    lines[nl].s = s;
    lines[nl].n = n;
    lines[nl].colour = colour;
    return nl + 1;
}

/* The end of a war, in a box over the map: Victory or Defeat, the time used, the units made and lost; a lost war gives the
   reason and the goal's progress. The choices: a won mission with a next one (Next, then To missions), a won one without (Go on),
   a lost mission (Try again, To missions), a free war (Go on). Esc gives the last choice. Returns the code for the campaign. */
static int war_end(int res, const nox_u8 *blob, int idx)
{
    static nox_u8 head[24], drawn[48], t_time[40], t_made[40], t_lost[40], why[160], goal[48], t_row[3][32];
    struct box_text lines[END_LINES];
    struct box_row rows[3];
    int codes[3], nums[2], nl = 0, nr = 0, pick, has_next = 0, k, len, p = 0, parts = 1, keep, why_id = -1, nw = 0, gn, n;
    int draw = idx < 0 && res != CAMP_WON && nox_winner() == NOX_DRAW;   /* a free war both sides lost in one tick; a mission's draw is a defeat */
    const nox_u8 *rules = 0, *map = 0, *say = 0;
    unsigned long made = 0, lost = 0, secs = nox_ticks() / 10;

    war_counts(&made, &lost);
    n = word_plain(head, sizeof head, res == CAMP_WON ? AW_M_VICTORY : draw ? AW_M_DRAW : AW_M_DEFEAT);
    nl = end_line(lines, nl, head, n, PC_CYAN2);
    if (draw) {
        n = word_plain(drawn, sizeof drawn, AW_M_DRAW_LINE);
        nl = end_line(lines, nl, drawn, n, PC_WHITE);
    }
    nums[0] = (int)(secs / 60);
    nums[1] = (int)(secs % 60);
    n = word_fmt(t_time, sizeof t_time, AW_M_TIME, nums, 2);
    nl = end_line(lines, nl, t_time, n, PC_WHITE);
    nums[0] = (int)made;
    n = word_fmt(t_made, sizeof t_made, AW_M_MADE, nums, 1);
    nl = end_line(lines, nl, t_made, n, PC_WHITE);
    nums[0] = (int)lost;
    n = word_fmt(t_lost, sizeof t_lost, AW_M_LOST, nums, 1);
    nl = end_line(lines, nl, t_lost, n, PC_WHITE);

    if (res != CAMP_WON) {
        if (blob && camp_parts(blob, &rules, &map))
            say = camp_text(blob, 2, war_get_lang(), &nw);
        if (g_limit && secs >= g_limit)
            why_id = AW_M_WHY_TIME;
        else if (!say || (main_in_timetable(rules, g_side[0]) && !main_stands(g_side[0])))
            why_id = g_side[0] == 1 ? AW_M_WHY_LANDING : g_side[0] == 2 ? AW_M_WHY_MINEHEAD : AW_M_WHY_CORE;
        if (why_id >= 0) {
            n = word_plain(why, sizeof why, why_id);
            nl = end_line(lines, nl, why, n, PC_WHITE);
        } else {
            /* the mission's own words of the loss, all but the last part (We count again), at most two parts */
            len = nw < (int)sizeof why - 1 ? nw : (int)sizeof why - 1;
            for (k = 0; k < len; k++) {
                why[k] = say[k];
                if (say[k] == G_BAR)
                    parts++;
            }
            keep = parts > 1 ? parts - 1 : 1;
            if (keep > 2)
                keep = 2;
            for (k = 0; k < keep && p <= len; k++) {
                int st = p;
                while (p < len && why[p] != G_BAR)
                    p++;
                nl = end_line(lines, nl, why + st, p - st, PC_WHITE);
                p++;
            }
        }
        gn = goal_progress(rules, secs, goal, sizeof goal);
        if (gn > 0)
            nl = end_line(lines, nl, goal, gn, PC_WHITE);
    }

    if (res == CAMP_WON && idx >= 0) {
        has_next = idx % 6 < 5 && camp_mission_available(idx + 1);
        if (has_next) {
            nums[0] = idx % 6 + 2;
            rows[nr].s = t_row[nr];
            rows[nr].n = word_fmt(t_row[nr], sizeof t_row[nr], AW_M_NEXT_MISSION, nums, 1);
            rows[nr].ok = 1;
            codes[nr++] = CAMP_WON;
            add_row(rows, t_row, &nr, codes, CAMP_TO, AW_M_TO_MISSIONS);
        } else {
            add_row(rows, t_row, &nr, codes, CAMP_WON, AW_M_GO_ON);
        }
    } else if (res != CAMP_WON && idx >= 0) {
        add_row(rows, t_row, &nr, codes, CAMP_AGAIN, AW_M_RETRY);
        add_row(rows, t_row, &nr, codes, CAMP_LOST, AW_M_TO_MISSIONS);
    } else {
        add_row(rows, t_row, &nr, codes, res, AW_M_GO_ON);
    }
    told[TELL_STATE] = ST_END;                 /* the end box: its own state (the war's state is not on the screen) */
    pick = box_show(lines, nl, rows, nr, 0);
    if (pick < 0)
        pick = nr - 1;                       /* Esc: the last choice */
    return codes[pick];
}

/* The test's win (Help) goes straight back, as before the end box: camp_skip. A free war is the first one only for its tips
   (free_done: the first free war was played to its end). */
static int camp_skip, free_done;

/* The war until it ends: the rules are ticked by war_frame; Esc asks whether to leave (CAMP_QUIT when it is left). The result
   is the player's (slot 0). blob: the mission's, or NULL for a free war. */
static int run_war(int state, const nox_u8 *blob, int mission, const WarSave *saved)
{
    camp_skip = 0;
    war_begin(0);
    war_mission(blob);
    if (saved) {
        cam_move(saved->x, saved->y);
        pnl_restore_speed(saved->speed & 7, saved->speed & WAR_SAVE_PAUSED);
        sfx_restore_battle(saved->battle);
        war_restore_counts(saved->made, saved->lost);
        war_say_close();
        war_resume_clock();
    } else {
        war_look_at_ours();
    }
    pnl_tip(!saved && blob == 0 && !free_done);
    for (;;) {
        int k;

        if (nox_winner() != NOX_NONE)
            break;
        war_frame();
        told[TELL_TICKS] = nox_ticks();
        told[TELL_SIDE] = g_side[0];
        told[TELL_STATE] = (nox_u16)state;
        if (!war_take_key(&k))
            k = -1;
        if (k == KEY_ESC) {
            int pick = leave_box();
            if (pick == 0)
                return CAMP_QUIT;
            if (pick == 2)
                save_war(mission);
            war_redraw();
            war_resume_clock();
        }
#ifdef CAMP_TEST
        if (k == KEY_HELP) {             /* the test's win: the progress and the scenes after it */
            camp_skip = 1;
            return CAMP_WON;
        }
        if (k == KEY_F1)                 /* the test's loss: the end box with Try again and To missions */
            return CAMP_LOST;
        if (k == KEY_F2)                 /* the test's win with its end box: Next and To missions */
            return CAMP_WON;
#endif
    }
    return nox_winner() == g_side[0] ? CAMP_WON : CAMP_LOST;
}

/* One mission: the war, then its end box. Try again plays the same war once more. idx: the mission's number (side * 6 + k). */
int camp_mission_war(const nox_u8 *blob, int idx, nox_u16 seed, const WarSave *saved)
{
    const nox_u8 *rules, *map;
    int r;

    if (!camp_parts(blob, &rules, &map))
        return CAMP_LOST;
    for (;;) {
        if (!saved) {
            if (nox_mission(rules, map, seed))
                return CAMP_LOST;
            nox_save_mission((nox_u8)idx, rules);
        }
        r = run_war(ST_WAR, blob, idx, saved);
        saved = 0;
        if (r == CAMP_QUIT || camp_skip)
            return r;
        r = war_end(r, blob, idx);
        if (r != CAMP_AGAIN)
            return r;
    }
}

int camp_free_resume(const WarSave *saved)
{
    int r = run_war(ST_FREEWAR, 0, -1, saved);
    if (r == CAMP_QUIT)
        return r;
    free_done = 1;
    if (camp_skip)
        return r;
    return war_end(r, 0, -1);
}

int camp_free_war(int side, int foe, int map, int level, nox_u16 seed)
{
    nox_start(war_map(map), (nox_u8)side, (nox_u8)foe, (nox_u8)(seed % NOX_SUN_LOOP), seed);
    nox_put_bld(MAIN[side], 3, 3);
    nox_put_bld(MAIN[foe], 26, 27);
    nox_computer(1);
    nox_level(1, (nox_u8)level);
    return camp_free_resume(0);
}
