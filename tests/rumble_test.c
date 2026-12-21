/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: RUMBLE and PUMP (perk_rumble.c): off leaves the mix untouched; the rolls land on the 16ths between the
 * kicks at any tempo; the kick ducks them; TONE and LENGTH do what they say; PUMP dips all but V1; everything bounded;
 * it dies to silence.
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/rumble_test tests/rumble_test.c -lm && build/host/rumble_test */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_voice.c"
#include "perk_seq.c"
#include "perk_bit.c"
#include "perk_big.c"
#include "perk_fat.c"
#include "perk_fx.c"

static int fails;
static void check(const char *what, int ok, double got)
{
    printf("%s %s (%.1f)\n", ok ? "ok  " : "FAIL", what, got);
    if (!ok) fails++;
}
static double db(double x) { return 10 * log10(x + 1e-9); }
static double roll[8], all, high, dip, peak, tail;   /* the rumble alone: per 1/8 of a beat; over ~300 Hz; PUMP's gain */
static int touched;
/* 5 s of four to the floor; other: a steady level beside the kick, for PUMP. The last second: stopped */
static void run(uint32_t bpm, uint32_t amt, uint32_t len, uint32_t tone, uint32_t pump, int32_t other)
{
    double beat = 44100.0 * 60 / bpm, lp = 0;
    uint32_t t, i, n, cnt = 0, end = (uint32_t)(beat * 12), stop = end + 44100u * 4u;
    memset(&P, 0, sizeof P); memset(&RU, 0, sizeof RU); RU.pg = RU.dg = 32767; memset(V, 0, sizeof V); memset(&S, 0, sizeof S);
    for (t = 0; t < NPAT; t++) memset(P.pat[t].lock, NOLOCK, sizeof P.pat[t].lock);
    for (t = 0; t < NTRK; t++) { P.len[t] = 16; P.clk[t] = CLK_X1; P.vp[t][VP_LEVEL] = 118; P.vp[t][VP_CUT] = 127; }
    P.vp[0][VP_TUNE] = 40; P.vp[0][VP_DECAY] = 52; P.vp[0][VP_P1] = 70; P.vp[0][VP_P2] = 30; P.chain = 1;
    for (i = 0; i < NSTEP; i += 4u) P.pat[0].step[0][i] = ST_ON;
    tempo_x10 = bpm * 10u; tempo_inc = tempo_x10 * 253624u / 100000u; cur_pat = 0; play_req = 1; playing = 0;
    P.rum[RM_AMT] = (uint8_t)amt; P.rum[RM_LEN] = (uint8_t)len; P.rum[RM_TONE] = (uint8_t)tone; P.rum[RM_PUMP] = (uint8_t)pump;
    memset(roll, 0, sizeof roll); all = high = peak = tail = 0; dip = 1; touched = 0;
    for (n = 0; n < stop; n += 32u) {
        int32_t m[32] = {0}, mr[32] = {0}, s[32] = {0};
        if (n >= end && playing) stop_req = 1;
        seq_tick(32); voices_render2(m, mr, s, 32); rumble_block();
        for (i = 0; i < 32u; i++) {
            int32_t k = MUL15(m[i], 21000), x = k + other, xr = x;
            double r;
            rumble_run2(i, &x, &xr);
            if (x != k + other || xr != x) touched = 1;
            r = (x - k) / 32768.0;
            if (fabs(r) > peak) peak = fabs(r);
            if (other) { if (r * 32768.0 / other < dip) dip = r * 32768.0 / other; continue; }
            lp += (r - lp) * 0.0427;
            if (n > beat * 4 && n < end) { roll[(uint32_t)(fmod((n + i) / beat, 1) * 8)] += r * r; all += r * r; high += (r - lp) * (r - lp); cnt++; }
            if (n + 4410u > stop && fabs(r) > tail) tail = fabs(r);
        }
    }
    for (i = 0; i < 8u && cnt; i++) roll[i] = db(roll[i] * 8 / cnt);
    if (cnt) { all = db(all / cnt); high = db(high / cnt); }
}

int main(void)
{
    static const uint32_t BPM[4] = {40, 100, 128, 170};
    uint32_t i;
    double a, b, h;
    run(128, 0, 70, 64, 0, 0); check("RUMBLE 0, PUMP 0: the mix untouched", !touched, touched);
    for (i = 0; i < 4u; i++) {
        char t[96];
        run(BPM[i], 100, 40, 64, 0, 0);
        snprintf(t, sizeof t, "%u BPM: rolls on all three 16ths, over their gaps (the least, dB)", (unsigned)BPM[i]);
        a = fmin(fmin(roll[2] - roll[3], roll[4] - roll[5]), roll[6] - roll[7]); check(t, a > 1.5 && roll[2] > -40, a);
        snprintf(t, sizeof t, "%u BPM: ducked at the kick (under the first roll, dB)", (unsigned)BPM[i]);
        check(t, roll[0] < roll[2] - 10, roll[2] - roll[0]);
    }
    run(128, 50, 70, 64, 0, 0); a = all; run(128, 127, 70, 64, 0, 0); check("RUMBLE 50 -> 127: louder (dB)", all - a > 6, all - a);
    run(128, 100, 0, 64, 0, 0); a = roll[7]; run(128, 100, 127, 64, 0, 0); check("LENGTH 0 -> 127: the gaps fill (dB)", roll[7] - a > 10, roll[7] - a);
    run(128, 100, 70, 0, 0, 0); b = all; h = high; run(128, 100, 70, 127, 0, 0);
    check("TONE 0 -> 127: more over 300 Hz (dB)", high - h > 10 && all > b, high - h);
    run(128, 127, 127, 127, 0, 0); check("all at 127: bounded (peak under full scale)", peak < 1.0, peak);
    check("... stopped: silent after 4 s", tail < 0.0005, tail * 32768);
    run(128, 0, 70, 64, 127, 8000); check("PUMP 127: the rest down to under a quarter at the kick", dip < 0.25 && dip >= 0, dip);
    run(128, 0, 70, 64, 40, 8000); check("PUMP 40: down by about a third", dip > 0.6 && dip < 0.8, dip);
    printf(fails ? "RUMBLE: %d FAILED\n" : "RUMBLE: all passed\n", fails);
    return fails != 0;
}
