/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: a project saved before the bass loads as it was. Compares a 0.7 project (four tracks, BIT) with what
 * the firmware saved after loading it: every drum track, voice, LFO depth, the master section, BIT, the tempo; the
 * bass silent (no steps), its settings the defaults.
 *   proj_migrate_check OLD NEW [v05]     (v05: OLD is a 0.5 project, saved before BIT: BIT must be off) */
#include <stdio.h>
#include <string.h>
#include "perk_model.h"

static int fails;
static void check(const char *what, int ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); if (!ok) fails++; }

int main(int argc, char **argv)
{
    static project4_t o;
    static project_t n;
    FILE *f;
    uint32_t a, t, s, v05 = argc > 3;
    size_t got;
    memset(&o, 0, sizeof o);
    if (argc < 3 || !(f = fopen(argv[1], "rb"))) { printf("usage: OLD NEW [v05]\n"); return 2; }
    got = fread(&o, 1, sizeof o, f); fclose(f);
    if (!(f = fopen(argv[2], "rb"))) { printf("FAIL no NEW\n"); return 1; }
    check("the new save is a five-track project", fread(&n, 1, sizeof n, f) == sizeof n && n.magic == PROJ_MAGIC);
    fclose(f);
    check("the old file is a 0.5 / 0.7 project", o.magic == PROJ4_MAGIC && (got == sizeof o || got == PROJ4_SIZE_V05));
    {
        int same = 1;
        for (a = 0; a < NPAT; a++)
            for (t = 0; t < NTRK4; t++) {
                same &= !memcmp(n.pat[a].step[t], o.pat[a].step[t], NSTEP);
                same &= !memcmp(n.pat[a].xstep[t], o.pat[a].xstep[t], NSTEP);
                same &= !memcmp(n.pat[a].lock[t], o.pat[a].lock[t], sizeof o.pat[a].lock[t]);
            }
        check("16 patterns: the four drum tracks' steps, extras and locks as they were", same);
    }
    {
        int none = 1;
        for (a = 0; a < NPAT; a++) for (s = 0; s < NSTEP; s++) none &= n.pat[a].step[TRK_BASS][s] == 0;
        check("the bass has no steps (silent)", none);
    }
    check("loops, clocks, directions, shuffle, groove as they were",
          !memcmp(n.start, o.start, 4) && !memcmp(n.len, o.len, 4) && !memcmp(n.clk, o.clk, 4) && !memcmp(n.dir, o.dir, 4) &&
          !memcmp(n.shuf, o.shuf, 4) && !memcmp(n.groove, o.groove, 4));
    check("tempo, chain, glide, mute, solo as they were",
          n.bpm == o.bpm && n.chain == o.chain && n.glide == o.glide && n.mute == o.mute && n.solo == o.solo);
    check("the four voices and their LFO depths as they were",
          !memcmp(n.vp, o.vp, sizeof o.vp) && !memcmp(n.ldep, o.ldep, sizeof o.ldep));
    check("the master section and the LFO as they were", !memcmp(n.fx, o.fx, NFX));
    if (v05) check("saved before BIT: BIT off", n.bx[BX_MIX] == 0 && n.bx[BX_HOLD] == 0);
    else check("BIT as it was", !memcmp(n.bx, o.bx, NBX));
    check("the bass: a voice of its own (a level, a note), 16 steps long", n.vp[TRK_BASS][VP_LEVEL] > 0 && n.vp[TRK_BASS][VP_TUNE] >= 24 && n.len[TRK_BASS] == 16);
    printf(fails ? "MIGRATE CHECK FAILED (%d)\n" : "MIGRATE CHECK PASSED\n", fails);
    return fails != 0;
}
