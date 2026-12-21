/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk 1.0: BIGGER (perk_big.c) and FAT (perk_fat.c), the two one-knob master effects. Off they change
 * nothing; turned up they get louder and denser without running away; the two sides stay the same when they came in
 * the same; silence stays silent; past full scale stays bounded.
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/big_test tests/big_test.c -lm && build/host/big_test */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_tables.h"
#include "perk_big.c"
#include "perk_fat.c"

static int fails;
static void check(const char *what, int ok, double got)
{
    printf("%s %s (%.2f)\n", ok ? "ok  " : "FAIL", what, got);
    if (!ok) fails++;
}
/* a drum-like test signal: a decaying 60 Hz thump every 0.5 s, a noise tick every 0.125 s, at peak ~0.6 */
static int32_t drums(uint32_t n)
{
    uint32_t a = n % 22050u, b = n % 5512u;
    double k = 18000.0 * exp(-(double)a / 3000.0) * sin(2.0 * M_PI * 60.0 * a / 44100.0);
    double h = 3000.0 * exp(-(double)b / 300.0) * (noise15() / 32768.0);
    return (int32_t)(k + h);
}
/* 3 s through one effect: RMS and peak in dB of full scale, the largest left-right difference */
static void run(int which, uint32_t amt, double *rms, double *peak, int32_t *lr)
{
    double s = 0, pk = 0;
    uint32_t i, j;
    memset(&BG, 0, sizeof BG); memset(&FT, 0, sizeof FT);
    P.fx[FX_BIG] = which == 0 ? (uint8_t)amt : 0; P.fx[FX_FAT] = which == 1 ? (uint8_t)amt : 0;
    k_rng = 12345u;
    *lr = 0;
    for (i = 0; i < 44100u * 3u; i += 32u) {
        bigger_block(); fat_block();
        for (j = 0; j < 32u; j++) {
            int32_t l = drums(i + j), r = l;
            bigger_run2(&l, &r); fat_run2(&l, &r);
            if (l != r && abs(l - r) > *lr) *lr = abs(l - r);
            if (i > 44100u) { s += (double)l * l; if (fabs(l) > pk) pk = fabs(l); }
        }
    }
    *rms = 10 * log10(s / (44100.0 * 2.0) / (32768.0 * 32768.0));
    *peak = 20 * log10(pk / 32768.0);
}

int main(void)
{
    double r0, p0, r1, p1, r2, p2;
    int32_t lr;
    int w;
    for (w = 0; w < 2; w++) {
        const char *nm = w ? "FAT" : "BIGGER";
        char t[96];
        run(w, 0, &r0, &p0, &lr);
        snprintf(t, sizeof t, "%s 0: off (the drums at %.1f dB RMS)", nm, r0);
        {
            int32_t l = 1234, r = -77;
            P.fx[FX_BIG] = P.fx[FX_FAT] = 0; bigger_block(); fat_block(); bigger_run2(&l, &r); fat_run2(&l, &r);
            check(t, l == 1234 && r == -77, l - 1234);
        }
        run(w, 64, &r1, &p1, &lr);
        snprintf(t, sizeof t, "%s 64: louder (RMS up, dB)", nm); check(t, r1 - r0 > 2.0, r1 - r0);
        run(w, 127, &r2, &p2, &lr);
        snprintf(t, sizeof t, "%s 127: louder still (RMS up, dB)", nm); check(t, r2 - r0 > 5.0 && r2 > r1, r2 - r0);
        snprintf(t, sizeof t, "%s 127: denser (the peak-to-RMS shrinks, dB)", nm); check(t, (p2 - r2) < (p0 - r0) - 2.0, (p0 - r0) - (p2 - r2));
        snprintf(t, sizeof t, "%s 127: peak bounded (under +12 dBFS before the limiter)", nm); check(t, p2 < 12.0, p2);
        snprintf(t, sizeof t, "%s: the sides the same in, the same out", nm); check(t, lr == 0, lr);
    }
    {   /* PUNCH: +6 dB at 40 Hz, next to nothing at 1 kHz (1.0 had it at ~6 kHz: +6 dB on nearly everything) */
        static const double HZ[2] = {40, 1000};
        double g[2];
        int k, i;
        for (k = 0; k < 2; k++) {
            double si = 0, so = 0;
            bigger_reset();
            for (i = 0; i < 44100; i++) {
                int32_t x = (int32_t)(8000 * sin(6.283185307 * HZ[k] * i / 44100)), y = x + MUL15(svf_run(&BG.lo[0], x, 0u), 127 * 258);
                if (i > 8820) { si += (double)x * x; so += (double)y * y; }
            }
            g[k] = 10 * log10(so / si);
        }
        check("BIGGER: PUNCH lifts 40 Hz (dB)", g[0] > 4.5, g[0]);
        check("BIGGER: PUNCH leaves 1 kHz alone (dB)", fabs(g[1]) < 1.0, g[1]);
    }
    {   /* silence, full scale */
        int32_t j, l, r, peak = 0;
        uint32_t i;
        memset(&BG, 0, sizeof BG); memset(&FT, 0, sizeof FT);
        P.fx[FX_BIG] = 127; P.fx[FX_FAT] = 127; P.fcol = 127;
        for (i = 0; i < 44100u; i += 32u) { bigger_block(); fat_block(); for (j = 0; j < 32; j++) { l = r = 0; bigger_run2(&l, &r); fat_run2(&l, &r); if (l || r) peak = 1; } }
        check("both at 127, COLOR 127: silence stays silent", peak == 0, peak);
        for (i = 0; i < 44100u * 2u; i += 32u) {
            bigger_block(); fat_block();
            for (j = 0; j < 32; j++) {
                l = (i / 100u) & 1u ? 90000 : -90000; r = noise15() * 3;
                bigger_run2(&l, &r); fat_run2(&l, &r);
                if (abs(l) > peak) peak = abs(l);
                if (abs(r) > peak) peak = abs(r);
            }
        }
        check("... past full scale in: bounded out (under 4x)", peak > 0 && peak < 131072, peak);
    }
    printf(fails ? "BIGGER / FAT: %d FAILED\n" : "BIGGER / FAT: all passed\n", fails);
    return fails != 0;
}
