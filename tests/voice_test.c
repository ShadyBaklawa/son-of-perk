/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: every voice's 9 sounds (V3, V4: 12; the bass: 9) and a drone sound, stay under full scale and end.
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/voice_test tests/voice_test.c && build/host/voice_test */
#include <stdio.h>
#include <string.h>
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_voice.c"

static int run(uint32_t v, uint32_t algo, uint32_t mode, const uint8_t *q, int verbose)
{
    int32_t mix[32], snd[32];
    uint32_t i, b, peak = 0, last = 0, tpk = 0, n = 44100u * 3u / 32u;
    uint64_t e = 0;
    memset(V, 0, sizeof V);
    memcpy(P.vp[v], q, NVP);
    P.vp[v][VP_ALGO] = (uint8_t)algo; P.vp[v][VP_MODE] = (uint8_t)mode;
    voices_render(mix, snd, 0);
    voice_trigger(v, 127, 0);
    for (b = 0; b < n; b++) {
        memset(mix, 0, sizeof mix); memset(snd, 0, sizeof snd);
        voices_render(mix, snd, 32);
        for (i = 0; i < 32u; i++) {
            uint32_t a = (uint32_t)(mix[i] < 0 ? -mix[i] : mix[i]);
            if (a > peak) { peak = a; tpk = b * 32u + i; }
            if (a > 300u) last = b * 32u + i;
            e += (uint64_t)a * a;
        }
    }
    if (verbose)
        printf("V%u %-6s %-9s peak %5u at %3u ms  sounds %4u ms  %s\n", v + 1, ALGO_NAME[engine_of(v, P.vp[v])], MODE_NAME[engine_of(v, P.vp[v])][mode],
               peak, tpk / 44u, last / 44u, V[v].on ? "STILL ON" : "");
    if (peak < 4000u || peak > 32767u || last < 441u) { printf("  FAIL: too quiet, too loud or too short\n"); return 1; }
    if (V[v].on) { printf("  FAIL: never ends\n"); return 1; }
    if (tpk > 44100u / 4u) { printf("  FAIL: the peak comes late (a drum's attack at P 60: well under 250 ms)\n"); return 1; }
    return 0;
}

int main(void)
{
    static const uint8_t Q[NTRK][NVP] = {
        {40, 70, 60, 50, 127, 0, 0, 127, 0, 0, VCF_LP, 0}, {64, 70, 60, 60, 127, 0, 0, 127, 0, 0, VCF_LP, 0},
        {64, 70, 60, 60, 127, 0, 0, 127, 0, 0, VCF_LP, 0}, {64, 70, 60, 60, 127, 0, 0, 127, 0, 0, VCF_LP, 0},
        {33, 70, 60, 40, 127, 0, 0, 127, 0, 0, VCF_LP, 0}};   /* (the bass: TUNE is the note, A1) */
    /* the bass's own settings: the periodic filter on, the mod envelope on BRIGHT and LASER, a sub */
    static const uint8_t BV0[NBV] = {90, 20, 70, 40,  90, 30, 40, 0,  2, 80, 64, PH_RESET,  0, 50, 104, 94,  40, 84, 64, 50};
    uint32_t v, a, m, fail = 0;
    memcpy(P.bv, BV0, NBV);
    for (v = 0; v < NTRK; v++)
        for (a = 0; a < (v < NDRUM ? NALGO(v) : 3u); a++)
            for (m = 0; m < 3u; m++) fail += (uint32_t)run(v, a, m, Q[v], 1);
    /* DIGI's clock follows TUNE up to once a sample (it stopped at note 127 before: TUNE 76 and up the same) */
    {
        uint32_t tu, cl[2];
        for (tu = 0; tu < 2u; tu++) {
            int32_t mix[1], snd[1], h;
            uint32_t s;
            memset(V, 0, sizeof V);
            memcpy(P.vp[3], Q[3], NVP); P.vp[3][VP_ALGO] = 3; P.vp[3][VP_MODE] = 0; P.vp[3][VP_DECAY] = 127;
            P.vp[3][VP_TUNE] = tu ? 96 : 76;
            voice_trigger(3, 127, 0);
            h = V[3].holdc; cl[tu] = 0;
            for (s = 0; s < 4410u; s++) { mix[0] = snd[0] = 0; voices_render(mix, snd, 1); if (V[3].holdc != h) { cl[tu]++; h = V[3].holdc; } }
        }
        printf("DIGI clocks in 0.1 s: TUNE 76 %u, TUNE 96 %u (at most 4410)\n", cl[0], cl[1]);
        if (cl[1] <= cl[0] * 3u / 2u || cl[1] > 4410u) { printf("  FAIL: TUNE 96 not clocked faster than TUNE 76, or more than once a sample\n"); fail++; }
    }
    /* a drone: DECAY 127 holds it */
    {
        uint8_t q[NVP];
        int32_t mix[32], snd[32];
        uint32_t b, i, peak = 0;
        memcpy(q, Q[0], NVP); q[VP_DECAY] = 127;
        memset(V, 0, sizeof V);
        memcpy(P.vp[0], q, NVP);
        voice_trigger(0, 127, 0);
        for (b = 0; b < 44100u * 4u / 32u; b++) {
            memset(mix, 0, sizeof mix);
            voices_render(mix, snd, 32);
            if (b > 44100u * 3u / 32u) for (i = 0; i < 32u; i++) if ((uint32_t)(mix[i] < 0 ? -mix[i] : mix[i]) > peak) peak = (uint32_t)(mix[i] < 0 ? -mix[i] : mix[i]);
        }
        printf("drone (V1 DECAY 127): peak after 3 s %u\n", peak);
        if (peak < 4000u) { printf("  FAIL: the drone died\n"); fail++; }
    }
    printf(fail ? "VOICE TEST FAILED (%u)\n" : "VOICE TEST PASSED\n", fail);
    return fail != 0;
}
