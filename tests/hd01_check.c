/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk 0.8: the HD-01 extras, from what the firmware saved after a script (tests/hd01_check.sh).
 *   hd01_check rotate|clear|velo|cc|same BASE NEW     BASE: the project saved untouched, NEW: after the script */
#include <stdio.h>
#include <string.h>
#include "perk_model.h"

static int fails;
static void check(const char *what, int ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }
static int load(const char *fn, project_t *p)
{
    FILE *f = fopen(fn, "rb");
    size_t n;
    if (!f) return 0;
    n = fread(p, 1, sizeof *p, f);
    fclose(f);
    return n == sizeof *p && p->magic == PROJ_MAGIC;
}
static int track_same(const project_t *a, const project_t *b, uint32_t pt, uint32_t t)
{
    return !memcmp(a->pat[pt].step[t], b->pat[pt].step[t], NSTEP) && !memcmp(a->pat[pt].xstep[t], b->pat[pt].xstep[t], NSTEP) &&
           !memcmp(a->pat[pt].vel[t], b->pat[pt].vel[t], NSTEP) && !memcmp(a->pat[pt].lock[t], b->pat[pt].lock[t], sizeof a->pat[pt].lock[t]);
}

int main(int argc, char **argv)
{
    static project_t a, b;
    uint32_t s, t;
    if (argc < 4) { printf("usage: hd01_check MODE BASE NEW\n"); return 2; }
    check("both saves are 0.8 projects", load(argv[2], &a) && load(argv[3], &b));
    if (!strcmp(argv[1], "rotate")) {           /* SEQ > FEEL > ROTATE +1 on V1 (16 steps): every step one later */
        int ok = 1;
        for (s = 0; s < NSTEP; s++) {
            uint32_t d = (s + 1u) % NSTEP;
            ok &= b.pat[0].step[0][d] == a.pat[0].step[0][s] && b.pat[0].xstep[0][d] == a.pat[0].xstep[0][s] &&
                  !memcmp(b.pat[0].lock[0][d], a.pat[0].lock[0][s], NKNOB);
        }
        check("rotate: V1's steps, extras and locks one step later", ok);
        for (t = 1; t < NTRK; t++) ok &= track_same(&a, &b, 0, t);
        check("rotate: the other tracks as they were", ok);
    } else if (!strcmp(argv[1], "clear")) {     /* SEL + REC twice on V1 */
        int ok = 1;
        for (s = 0; s < NSTEP; s++) {
            ok &= b.pat[0].step[0][s] == 0 && b.pat[0].xstep[0][s] == 0 && b.pat[0].vel[0][s] == 0;
            for (t = 0; t < NKNOB; t++) ok &= b.pat[0].lock[0][s][t] == NOLOCK;
        }
        check("clear: V1's steps, extras and locks all gone", ok);
        ok = 1;
        for (t = 1; t < NTRK; t++) ok &= track_same(&a, &b, 0, t);
        for (t = 0; t < NTRK; t++) ok &= track_same(&a, &b, 1, t);
        check("clear: the other tracks and patterns as they were", ok);
    } else if (!strcmp(argv[1], "velo")) {      /* MULTI, VELO REC: channel 2, note 60, velocity 40, recorded */
        int found = 0;
        for (s = 0; s < NSTEP; s++)
            if (b.pat[0].vel[1][s] == 40u && b.pat[0].lock[1][s][VP_TUNE] == 69u && (b.pat[0].step[1][s] & ST_ON)) found = 1;
        check("MIDI MULTI + VELO REC: V2's step with velocity 40 and the note's TUNE (69)", found);
    } else if (!strcmp(argv[1], "cc")) {        /* CC 62 127: V3's ALGO 4 (CHORD); then CC IN OFF: CC 16 ignored */
        check("CC 62: V3's algorithm 4", b.vp[2][VP_ALGO] == 3u);
        check("CC IN OFF: CC 16 left V1's TUNE alone", b.vp[0][VP_TUNE] == a.vp[0][VP_TUNE]);
    } else if (!strcmp(argv[1], "algos")) {     /* V3, SWITCH, SEL + ALGO all the way up: each voice its own last */
        check("SEL + ALGO: V1, V2 at their 3rd", b.vp[0][VP_ALGO] == 2u && b.vp[1][VP_ALGO] == 2u);
        check("SEL + ALGO: V3, V4 at their 4th", b.vp[2][VP_ALGO] == 3u && b.vp[3][VP_ALGO] == 3u);
    } else if (!strcmp(argv[1], "same")) {
        check("the project is the new one (as the untouched save)", !memcmp(&a, &b, sizeof a));
    } else { printf("FAIL unknown mode\n"); return 2; }
    printf(fails ? "HD01 CHECK FAILED (%d)\n" : "HD01 CHECK PASSED\n", fails);
    return fails != 0;
}
