/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: FAT, a two-knob fattener on the master bus (after BIGGER, before the master drive). An original
 * effect inspired by the workflow of Dada Life's Sausage Fattener (not affiliated with or endorsed by them):
 *   FAT     drives the bus up to +30 dB into a smooth saturating curve (a tanh), a little lopsided as it rises (even
 *           harmonics: warmth), and scales it so a hit at ~-2.5 dBFS comes out where it went in: the loud parts stay,
 *           everything quieter comes up. Compression and saturation in one: denser, louder, greasier; at the top,
 *           distortion.
 *   COLOR   tilts the highs into the curve (up to +9.5 dB over ~1.3 kHz) and takes 6 dB of them back out after it:
 *           brighter, edgier upper harmonics.
 * Both sides alike. FAT 0: off, no cost. Integers only; fat_block() once per 32. */

#define FT_HP_G 77u                             /* SVF_G index ~1.3 kHz: COLOR's tilt */
#define FT_REF 24576                            /* the level kept where it was (0.75, ~-2.5 dBFS) */
static int16_t ft_tanh[258];                    /* tanh(x), x 0 .. 4 in 256 steps, Q15 (made once: fat_reset) */
static struct {
    svf_t pre[2], post[2];
    int32_t g;                                  /* the drive, Q15 x 1 (32768 = x1 .. x32) */
    int32_t norm;                               /* the output scale, Q15 */
    int32_t bias, bias_out;                     /* the lopsidedness: in (Q15 of x), its own output (taken off) */
    int32_t cpre, cpost;                        /* COLOR: into the curve (Q15, up to x2), back out (up to x1) */
    uint8_t on, was, tab;
} FT;
static volatile int32_t fat_drive_db;           /* the screen: the drive in dB */

/* tanh, x in Q15 (32768 = 1.0), y Q15 */
static int32_t ft_sat(int32_t x)
{
    int32_t s = x < 0, i, f, y;
    uint32_t t = (uint32_t)(s ? -x : x);
    if (t >= 131072u) y = ft_tanh[256];
    else { i = (int32_t)(t >> 9); f = (int32_t)(t & 511u); y = ft_tanh[i] + (((ft_tanh[i + 1] - ft_tanh[i]) * f) >> 9); }
    return s ? -y : y;
}
static void fat_reset(void)
{
    uint32_t s;
    if (!FT.tab) {                              /* tanh(x) ~ x (27 + x^2) / (27 + 9 x^2) to x = 3, then towards 1 */
        int32_t i;
        for (i = 0; i <= 257; i++) {
            int32_t x = i * 64, x2 = (x * x) >> 12;   /* Q12: i / 64; (x (27 + x^2) at x = 3: 1.8e9, fits) */
            int32_t y = x >= 12288 ? 4096 : x * (110592 + x2) / (110592 + 9 * x2);
            ft_tanh[i] = (int16_t)(y >= 4096 ? 32767 : y * 8);
        }
        FT.tab = 1;
    }
    for (s = 0; s < 2u; s++) {
        svf_set(&FT.pre[s], SVF_G[FT_HP_G], 0); svf_reset(&FT.pre[s]);
        svf_set(&FT.post[s], SVF_G[FT_HP_G], 0); svf_reset(&FT.post[s]);
    }
}

static void fat_block(void)
{
    int32_t a = P.fx[FX_FAT], c = P.fcol, ref;
    FT.on = a != 0;
    if (!FT.on) { FT.was = 0; return; }
    if (!FT.was) { fat_reset(); FT.was = 1; }
    FT.g = exp2q15(a * 1280 / 127);             /* 2^(5 a / 127): x1 .. x32 (+30 dB) */
    fat_drive_db = a * 30 / 127;
    FT.bias = a * 26;                           /* up to ~0.1 */
    FT.bias_out = ft_sat(FT.bias);
    ref = ft_sat((int32_t)(((int64_t)FT_REF * FT.g) >> 15) + FT.bias) - FT.bias_out;   /* where FT_REF comes out */
    FT.norm = ref > 256 ? (int32_t)(((uint32_t)FT_REF << 15) / (uint32_t)ref) : 32768;
    FT.cpre = c * 516;                          /* COLOR 127: the highs x3 into the curve (+9.5 dB) */
    FT.cpost = c * 258;                         /* ... and after it the highs down to half (-6 dB): +3.5 dB net */
}

static inline int32_t fat_one(int32_t v, uint32_t s)
{
    int32_t y;
    if (FT.cpre) v += MUL15(svf_run(&FT.pre[s], v, 2u), FT.cpre);
    y = ft_sat((int32_t)(((int64_t)v * FT.g) >> 15) + FT.bias) - FT.bias_out;
    y = MUL15(y, FT.norm);
    if (FT.cpost) y -= MUL15(svf_run(&FT.post[s], y, 2u), FT.cpost) >> 1;
    return y;
}
static inline void fat_run2(int32_t *x, int32_t *xr)
{
    if (!FT.on) return;
    *x = fat_one(*x, 0u);
    *xr = fat_one(*xr, 1u);
}
