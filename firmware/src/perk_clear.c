/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: CLEAR, a one-knob mix cleaner on the master bus (after BIT, before the drive). An original effect in the
 * spirit of adaptive "spectral rebalancing" processors: it listens to the mix in 12 bands (0.68 octave apart,
 * 63 Hz .. 11 kHz), works out what the mix's own spectrum would be without its bumps (a smooth curve:
 * its tilt, a little of its neighbours), and as it plays turns down the bands that stick out (mud, boxiness, harsh build-ups)
 * and lifts the ones buried under them. AMOUNT (0: off, no cost) sets how far: at 127 all the way down to the curve and half way up to it,
 * cuts up to -9 dB, lifts (half as keen) up to +4.5 dB (less in the lowest bands, and none where there is nearly nothing). Its
 * gains are kept to an average of 0 dB by loudness, so turning it up cleans the mix rather than making it louder.
 *
 * How: it listens through 12 state-variable band passes on the two sides summed (so the stereo picture stays where it
 * was) and changes the sound with 12 bells (constant-Q peaking filters, Q 1.6, the same centres) in a row on each side:
 * no latency. The levels follow over ~370 ms (a phrase, not each hit: no pumping), the gains glide over ~46 ms. Runs in the audio interrupt, a sample at a time; clear_block() once per 32. Integers only. */

#define NCB 12u                                 /* the bands: 63 Hz .. 11 kHz, 0.68 octave apart */
#define NCB_HALF 10u                            /* the lowest 10 listen at half the rate (the two sides' sum, two samples
                                                 * averaged), the top two at the full rate */
static const uint16_t CB_HZ[NCB] = {63, 101, 162, 259, 415, 665, 1065, 1707, 2735, 4382, 7020, 11247};
/* g = tan(pi fc / fs), Q16: the bells (and the top two listening bands); the listening bands at fs / 2 */
static const uint32_t CB_G[NCB] = {294, 471, 755, 1210, 1938, 3107, 4984, 8009, 12932, 21148, 35811, 67644};
static const uint32_t CB_GH[NCB_HALF] = {588, 943, 1510, 2420, 3880, 6228, 10026, 16261, 26913, 47212};
#define CB_RES 95u                              /* the listening bands' width: k ~0.53, Q ~1.9 */
#define CB_K15 20480                            /* the bells' k at 0 dB (Q15: 0.63, Q 1.6) */
#define CB_NORM 190                             /* the gains x this / 256 (the bells' skirts add up ~1.6x: tests/clear_test.c) */
#define CB_CUT (-383)                           /* -9 dB in log2 Q8 (256 = 6.02 dB) */
#define CB_LIFT 191                             /* +4.5 dB */
#define CB_FLOOR (11 * 256)                     /* bands more than ~66 dB under the loudest: no lift */

static struct {
    svf_t a[NCB];                               /* the listening band passes (both sides summed) */
    svf_t f[2][NCB];                            /* each side's bells */
    int32_t m1[NCB];                            /* each bell's band, added: k (A^2 - 1), Q15 */
    int32_t acc[NCB];                           /* this block's sum of |band|, both sides */
    int32_t env[NCB];                           /* the levels (x256), ~370 ms */
    int32_t gs[NCB];                            /* the gains now, log2 Q16 (gliding) */
    int32_t mh;                                 /* the half rate: the sample before */
    uint8_t on, was, ph;
} CL;
static volatile int32_t clear_gain[NCB];       /* the screen: each band's gain, log2 Q8 */

/* log2(x) in Q8 (x > 0): the top bit and the next 8, straight between */
static int32_t log2q8(uint32_t x)
{
    int32_t e = 0;
    while (e < 31 && (x >> (e + 1)) != 0u) e++;   /* (no __builtin_clz: it may need a library the firmware has not) */
    uint32_t f = e >= 8 ? (x >> (e - 8)) & 255u : (x << (8 - e)) & 255u;
    return e * 256 + (int32_t)f;
}
/* 2^(g / 256) in Q15, g -512 .. +256 (0.25x .. 2x) */
static int32_t exp2q15(int32_t g)
{
    static const uint16_t FR[17] = {32768, 34219, 35734, 37316, 38968, 40693, 42495, 44376, 46341, 48393, 50535,
                                    52773, 55109, 57549, 60097, 62757, 65535};   /* 2^(i/16) Q15 */
    int32_t e = g >> 8, f = g & 255, i = f >> 4, r = f & 15;
    int32_t v = FR[i] + (((FR[i + 1] - FR[i]) * r) >> 4);
    return e >= 0 ? v << e : v >> -e;
}

/* a bell (Simper's): the SVF with k = k0 / A, its band pass added at k (A^2 - 1): A^2 at the centre, the same width
 * up and down. ga: the gain, log2 Q8 */
static void bell_set(uint32_t b, int32_t ga)
{
    uint32_t g16 = CB_G[b], s;
    int32_t a = exp2q15(ga >> 1), a2 = exp2q15(ga);   /* A, A^2 (Q15) */
    int32_t k15 = (int32_t)(((uint32_t)CB_K15 << 15) / (uint32_t)a);   /* (32-bit divisions only: the chip has no 64-bit one) */
    int64_t gk = ((int64_t)g16 * (int64_t)(g16 + (uint32_t)k15 * 2u)) >> 16;
    uint32_t den = 65536u + (uint32_t)(gk > 0x7F000000 ? 0x7F000000 : gk);
    int32_t a1 = (int32_t)(0x80000000u / den), a2c = (int32_t)(((int64_t)g16 * a1) >> 16), a3 = (int32_t)(((int64_t)g16 * a2c) >> 16);
    for (s = 0; s < 2u; s++) { svf_t *f = &CL.f[s][b]; f->a1 = a1; f->a2 = a2c; f->a3 = a3; f->k = k15; }
    CL.m1[b] = (int32_t)(((int64_t)k15 * (a2 - 32768)) >> 15);   /* k (A^2 - 1), Q15 */
}
static void clear_reset(void)
{
    uint32_t s, b;
    for (b = 0; b < NCB; b++) {
        svf_set(&CL.a[b], b < NCB_HALF ? CB_GH[b] : CB_G[b], CB_RES); svf_reset(&CL.a[b]);
        for (s = 0; s < 2u; s++) svf_reset(&CL.f[s][b]);
        bell_set(b, 0);
        CL.acc[b] = 0; CL.env[b] = 0; CL.gs[b] = 0; clear_gain[b] = 0;
    }
}

/* once a block: the levels, the curve they should follow, the gains */
static void clear_block(void)
{
    uint32_t amt = P.fx[FX_CLEAR], b;
    int32_t lv[NCB], g[NCB], cap[NCB], top = 0;
    int32_t sw = 0, swg = 0;                    /* (at most 12 x 256 x 383) */
    CL.on = amt != 0u;
    if (!CL.on) { CL.was = 0; return; }
    if (!CL.was) { clear_reset(); CL.was = 1; }
    for (b = 0; b < NCB; b++) {
        int32_t a = CL.acc[b] > 0x7FFFFF ? 0x7FFFFF : CL.acc[b];
        CL.env[b] += ((a << 8) - CL.env[b]) >> 9;   /* ~370 ms */
        CL.acc[b] = 0;
        lv[b] = log2q8((uint32_t)CL.env[b] + 256u);
        if (lv[b] > top) top = lv[b];
    }
    {   /* the curve: a straight line through the bands that sound (the mix's tilt), with each band's
         * neighbours (2 each side, not itself): 3/4 the line, 1/4 the neighbours */
        int32_t n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;   /* (int32: at most ~12 x 11 x 8000) */
        int32_t slope = 0, icpt = 0;
        for (b = 0; b < NCB; b++)
            if (lv[b] > top - CB_FLOOR) { n++; sx += (int32_t)b; sy += lv[b]; sxx += (int32_t)(b * b); sxy += (int32_t)b * lv[b]; }
        if (n >= 3) {
            int32_t num = n * sxy - sx * sy, den = n * sxx - sx * sx;   /* den > 0 with 3 bands or more */
            slope = (num / den) * 256 + ((num % den) * 256) / den;   /* Q8 per band */
            icpt = (sy - ((slope * sx) >> 8)) / n;
        } else icpt = top;
        for (b = 0; b < NCB; b++) {
            int32_t i, s = 0, m = 0, line = icpt + ((slope * (int32_t)b) >> 8), tgt, d;
            for (i = (int32_t)b - 2; i <= (int32_t)b + 2; i++)
                if (i >= 0 && i < (int32_t)NCB && i != (int32_t)b) { s += lv[i]; m++; }
            tgt = (3 * line + s / m) >> 2;
            d = tgt - lv[b];                    /* > 0: buried, < 0: sticks out */
            d = (d * (int32_t)amt) / (127 * (d < 0 ? 1 : 2));   /* cuts all the way, lifts half */
            cap[b] = b < 1u ? CB_LIFT / 3 : b < 2u ? CB_LIFT * 2 / 3 : CB_LIFT;
            if (lv[b] <= top - CB_FLOOR) cap[b] = 0;
            g[b] = clampi(d, CB_CUT, cap[b]);
            {   /* weights for the loudness: each band's level, as the square root of its power (so the bass doesn't
                 * decide alone): 2^((lv - top) / 512), Q8 */
                int32_t w = exp2q15(clampi((lv[b] - top) >> 1, -512, 0)) >> 7;
                sw += w; swg += w * g[b];
            }
        }
    }
    {
        int32_t mean = sw ? swg / sw : 0;
        for (b = 0; b < NCB; b++) {
            int32_t gt = clampi(g[b] - mean, CB_CUT, cap[b]);
            CL.gs[b] += ((gt << 8) - CL.gs[b]) >> 6;   /* ~46 ms */
            clear_gain[b] = CL.gs[b] >> 8;
            bell_set(b, (clear_gain[b] * CB_NORM) >> 8);
        }
    }
}

static inline void clear_run2(int32_t *x, int32_t *xr)
{
    uint32_t b;
    int32_t l = *x, r = *xr, m, v;
    if (!CL.on) return;
    m = (l + r) >> 1;
    if ((CL.ph ^= 1u) == 0u) {                  /* every other sample: the lower bands, at half the rate */
        int32_t mm = (m + CL.mh) >> 1;
        for (b = 0; b < NCB_HALF; b++) {
            v = MUL15(svf_run(&CL.a[b], mm, 1u), CL.a[b].k);   /* (x k: unity at the centre) */
            CL.acc[b] += 2 * (v < 0 ? -v : v);
        }
    } else CL.mh = m;
    for (b = NCB_HALF; b < NCB; b++) {
        v = MUL15(svf_run(&CL.a[b], m, 1u), CL.a[b].k);
        CL.acc[b] += v < 0 ? -v : v;
    }
    for (b = 0; b < NCB; b++) {
        l += MUL15(svf_run(&CL.f[0][b], l, 1u), CL.m1[b]);
        r += MUL15(svf_run(&CL.f[1][b], r, 1u), CL.m1[b]);
    }
    *x = l; *xr = r;
}
