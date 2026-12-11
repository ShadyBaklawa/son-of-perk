/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: BIGGER, a one-knob "make it bigger" macro on the master bus (after BIT, before the master drive). An
 * original effect in the spirit of one-knob mix processors: one knob turns up, together,
 *   PUNCH   a low shelf under ~110 Hz, up to +6 dB (the kick and the bass)
 *   AIR     a high shelf over ~7 kHz, up to +5 dB (the hats and the snap)
 *   GLUE    a stereo-linked compressor: its threshold falls and its ratio rises with the knob (to ~4:1, at most -12
 *           dB), a ~12 ms attack that lets each hit's front through (punch), a ~190 ms release; then make-up, up to
 *           +9 dB: it gets louder
 *   HEAT    parallel saturation: the soft clip driven up to x4, mixed in up to ~45 % (thicker, warmer)
 * The output limiter after it keeps it from clipping. 0: off, no cost. Integers only; bigger_block() once per 32. */

#define BG_LOW_G 107u                           /* SVF_G index ~110 Hz */
#define BG_HIGH_G 108u                          /* ~7.1 kHz */
#define BG_THR0 (15 * 256)                      /* the threshold at the knob's bottom, log2 Q8 of the level (~-6 dBFS) */
#define BG_THR_FALL (4 * 256)                   /* ... and how far it falls at the top (-24 dB) */
#define BG_GR_MAX (-512)                        /* -12 dB at most */
#define BG_MAKEUP 383                           /* +9 dB at the top, log2 Q8 */

static struct {
    svf_t lo[2], hi[2];
    int32_t env;                                /* the compressor's level (the louder side) */
    int32_t g, gw;                              /* its gain now and the one it moves to (Q15 x4: 131072 = x1) */
    int32_t cl, ch;                             /* the shelves' amounts, Q15 */
    int32_t drv, mx;                            /* HEAT: the drive (Q8), the mix (Q15) */
    uint8_t on, was;
} BG;
static volatile int32_t big_gr;                 /* the screen: the gain reduction, log2 Q8 (<= 0) */

/* log2(x) in Q8 (x > 0): the top bit and the next 8, straight between */
static int32_t log2q8(uint32_t x)
{
    int32_t e = 0;
    uint32_t f;
    while (e < 31 && (x >> (e + 1)) != 0u) e++;   /* (no __builtin_clz: it may need a library the firmware has not) */
    f = e >= 8 ? (x >> (e - 8)) & 255u : (x << (8 - e)) & 255u;
    return e * 256 + (int32_t)f;
}
/* 2^(g / 256) in Q15, g -1024 .. +512 */
static int32_t exp2q15(int32_t g)
{
    static const uint16_t FR[17] = {32768, 34219, 35734, 37316, 38968, 40693, 42495, 44376, 46341, 48393, 50535,
                                    52773, 55109, 57549, 60097, 62757, 65535};   /* 2^(i/16) Q15 */
    int32_t e = g >> 8, f = g & 255, i = f >> 4, r = f & 15;
    int32_t v = FR[i] + (((FR[i + 1] - FR[i]) * r) >> 4);
    return e >= 0 ? v << e : v >> -e;
}

static void bigger_reset(void)
{
    uint32_t s;
    for (s = 0; s < 2u; s++) {
        svf_set(&BG.lo[s], SVF_G[BG_LOW_G], 0); svf_reset(&BG.lo[s]);
        svf_set(&BG.hi[s], SVF_G[BG_HIGH_G], 0); svf_reset(&BG.hi[s]);
    }
    BG.env = 0; BG.g = BG.gw = 131072; big_gr = 0;
}

/* once a block: the knob into the amounts; the compressor's gain from its level */
static void bigger_block(void)
{
    int32_t a = P.fx[FX_BIG], thr, lv, over, gr, slope;
    BG.on = a != 0;
    if (!BG.on) { BG.was = 0; big_gr = 0; return; }
    if (!BG.was) { bigger_reset(); BG.was = 1; }
    BG.cl = a * 258;                            /* +6 dB at the top */
    BG.ch = a * 200;                            /* +5 dB */
    BG.drv = 256 + a * 6;                       /* x1 .. x4 */
    BG.mx = a * 116;                            /* .. 45 % */
    thr = BG_THR0 - BG_THR_FALL * a / 127;
    slope = 32768 - 32768 / (1 + 3 * a / 127 + (a > 0));   /* 1 - 1 / ratio, Q15: 2:1 .. 4:1 (ratio 1 + 3a/127, from 2) */
    lv = log2q8((uint32_t)BG.env + 1u);
    over = lv - thr;
    gr = over > 0 ? -(int32_t)(((int64_t)over * slope) >> 15) : 0;
    if (gr < BG_GR_MAX) gr = BG_GR_MAX;
    big_gr = gr;
    BG.gw = exp2q15(gr + BG_MAKEUP * a / 127) << 2;   /* Q15 x4 (up to ~x2.8 with no reduction) */
}

static inline void bigger_run2(int32_t *x, int32_t *xr)
{
    int32_t l = *x, r = *xr, al, ar, pk, sl, sr;
    if (!BG.on) return;
    /* PUNCH, AIR */
    l += MUL15(svf_run(&BG.lo[0], l, 0u), BG.cl) + MUL15(svf_run(&BG.hi[0], l, 2u), BG.ch);
    r += MUL15(svf_run(&BG.lo[1], r, 0u), BG.cl) + MUL15(svf_run(&BG.hi[1], r, 2u), BG.ch);
    /* GLUE: the level (~12 ms up, ~190 ms down), the gain gliding to the block's */
    al = l < 0 ? -l : l; ar = r < 0 ? -r : r; pk = al > ar ? al : ar;
    if (pk > BG.env) BG.env += (pk - BG.env) >> 9;
    else BG.env -= (BG.env - pk) >> 13;
    BG.g += (BG.gw - BG.g) >> 6;
    l = (int32_t)(((int64_t)l * BG.g) >> 17); r = (int32_t)(((int64_t)r * BG.g) >> 17);
    /* HEAT: parallel saturation */
    sl = soft15((int32_t)(((int64_t)l * BG.drv) >> 8)); sr = soft15((int32_t)(((int64_t)r * BG.drv) >> 8));
    l += MUL15(sl - l, BG.mx); r += MUL15(sr - r, BG.mx);
    *x = l; *xr = r;
}
