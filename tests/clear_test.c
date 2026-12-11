/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk 1.0: CLEAR, the one-knob mix cleaner (firmware/src/perk_clear.c). Off it changes nothing; a band's bell
 * is its gain at its centre; the bells together are about flat; a bump in the mix gets cut and a dip lifted, the
 * average staying near 0 dB; the two sides stay the same when they came in the same; silence and full scale are safe.
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/clear_test tests/clear_test.c -lm && build/host/clear_test */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_tables.h"
#include "perk_clear.c"

static int fails;
static void check(const char *what, int ok, double got)
{
    printf("%s %s (%.2f)\n", ok ? "ok  " : "FAIL", what, got);
    if (!ok) fails++;
}
/* a sine through the bells as they are set: its gain in dB */
static double sine_db(double hz)
{
    double pi = 0, po = 0;
    uint32_t n, b, s;
    for (s = 0; s < 2u; s++) for (b = 0; b < NCB; b++) svf_reset(&CL.f[s][b]);
    CL.on = 1;
    for (n = 0; n < 22050u; n++) {
        int32_t x = (int32_t)(8000.0 * sin(2.0 * M_PI * hz * n / 44100.0)), l = x, r = x;
        clear_run2(&l, &r);
        if (n > 11025u) { pi += (double)x * x; po += (double)l * l; }
    }
    return 10.0 * log10(po / pi);
}
static void bells(int32_t all, int32_t one, int32_t which)
{
    uint32_t b;
    for (b = 0; b < NCB; b++) bell_set(b, (int32_t)b == which ? one : all);
}
/* noise, with a resonant bump (or a notch) at hz: CLEAR at full for 4 s; the bands' gains at the end */
static void run_noise(double hz, int bump, double *g, int32_t *maxdiff)
{
    svf_t f;
    uint32_t i, j, b;
    double w = tan(M_PI * hz / 44100.0) * 65536.0;
    svf_set(&f, (uint32_t)w, 110); svf_reset(&f);
    memset(&CL, 0, sizeof CL);
    P.fx[FX_CLEAR] = 127;
    *maxdiff = 0;
    for (i = 0; i < 44100u * 4u; i += 32u) {
        clear_block();
        for (j = 0; j < 32u; j++) {
            int32_t x = noise15() >> 2, bp = MUL15(svf_run(&f, x, 1u), f.k), l, r;
            x = bump ? x + 3 * bp : x - bp;     /* +12 dB at hz, or a notch */
            l = r = x;
            clear_run2(&l, &r);
            if (l - r > *maxdiff || r - l > *maxdiff) *maxdiff = l > r ? l - r : r - l;
        }
    }
    for (b = 0; b < NCB; b++) g[b] = clear_gain[b] * 6.0206 / 256.0;
}

int main(void)
{
    double g[NCB], lo = 99, hi = -99;
    int32_t md;
    uint32_t i;
    /* off */
    {
        int32_t l = 12345, r = -2345;
        P.fx[FX_CLEAR] = 0; clear_block(); clear_run2(&l, &r);
        check("AMOUNT 0: the sound goes through untouched", l == 12345 && r == -2345, l - 12345);
    }
    /* the bells */
    P.fx[FX_CLEAR] = 127; clear_block();
    bells(0, -383, 6);
    check("one band at -9 dB: -9 dB at its centre (1065 Hz)", fabs(sine_db(CB_HZ[6]) + 9.0) < 0.6, sine_db(CB_HZ[6]));
    check("... and nothing two octaves away", fabs(sine_db(CB_HZ[6] / 4.0)) < 0.6, sine_db(CB_HZ[6] / 4.0));
    bells(0, 191, 3);
    check("one band at +4.5 dB: +4.5 dB at its centre (259 Hz)", fabs(sine_db(CB_HZ[3]) - 4.5) < 0.6, sine_db(CB_HZ[3]));
    bells((256 * CB_NORM) >> 8, 0, -1);         /* +6 dB, as clear_block() would set it: x CB_NORM */
    for (i = 0; i < 40u; i++) {
        double d = sine_db(120.0 * pow(2.0, i * 6.0 / 40.0));   /* 120 Hz .. 7.7 kHz */
        if (d < lo) lo = d;
        if (d > hi) hi = d;
    }
    check("all bands +6 dB: about +6 dB, 120 Hz .. 7.7 kHz (lowest)", lo > 4.5 && lo < 7.5, lo);
    check("... (highest)", hi > 5.0 && hi < 8.5, hi);
    /* a bump and a dip */
    run_noise(1065.0, 1, g, &md);
    check("a +12 dB bump at 1 kHz: cut there", g[6] < -3.0, g[6]);
    check("... the others less touched", fabs(g[1]) < 3.0 && fabs(g[10]) < 4.5, g[1]);
    check("the two sides the same in, the same out", md == 0, md);
    run_noise(2735.0, 0, g, &md);
    check("a notch at 2.7 kHz: lifted there", g[8] > 0.8, g[8]);
    /* silence, full scale */
    {
        int32_t peak = 0, j, l, r;
        memset(&CL, 0, sizeof CL);
        for (i = 0; i < 44100u; i += 32u) { clear_block(); for (j = 0; j < 32; j++) { l = r = 0; clear_run2(&l, &r); if (l || r) peak = 1; } }
        check("silence stays silent", peak == 0, peak);
        for (i = 0; i < 44100u * 2u; i += 32u) {
            clear_block();
            for (j = 0; j < 32; j++) {
                l = (i / 100u) & 1u ? 90000 : -90000; r = noise15() * 3;   /* a square past full scale, loud noise */
                clear_run2(&l, &r);
                if ((l < 0 ? -l : l) > peak) peak = l < 0 ? -l : l;
                if ((r < 0 ? -r : r) > peak) peak = r < 0 ? -r : r;
            }
        }
        check("past full scale in: bounded out (under 3x)", peak > 0 && peak < 270000, peak);
    }
    printf(fails ? "CLEAR: %d FAILED\n" : "CLEAR: all passed\n", fails);
    return fails != 0;
}
