/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: RUMBLE and PUMP, the low end of a techno record made from V1's own hits (on the bus before BIT, so BIT,
 * BIGGER, FAT, the drive and the compressor all take it).
 *   RUMBLE  how much. The kick, low passed, goes down a line with three taps, 1, 2 and 3 16ths of the tempo later (the
 *           roll between the beats), and into a small dark reverb (four lines, a Hadamard mix) that smears them; that
 *           is filtered, driven, high passed at ~35 Hz and ducked by each new kick, so the kick itself stays clean.
 *   LENGTH  the reverb's decay, 0.15 .. 3 s
 *   TONE    the low pass, ~150 Hz (only felt) .. ~1.2 kHz (a growl), and the drive with it
 *   PUMP    each kick pushes everything else down (the other voices, the bass, the delay's return), and it swells back
 *           over 3 1/2 16ths, most of a beat: a sidechain
 * Both follow V1's hits, not its level: any V1 sound works, a muted V1 does nothing. The line and the reverb run at an
 * eighth of the rate (5.5 kHz) and only while RUMBLE is up. RUMBLE and PUMP 0: off, the mix untouched. Integers only. */

#define RU_LEN 8192u                            /* the line: 1.49 s (3/16 down to ~30 BPM) */
#define RU_D 523u                               /* the reverb's longest line */
static int16_t ru_z[RU_LEN] POOL, ru_v[4][RU_D] POOL;
static const uint16_t RU_N[4] = {239, 313, 401, 523};
static struct {
    uint32_t w, vi[4];                          /* write places */
    uint32_t tap;                               /* a 16th, in the line's samples */
    int32_t lp1, lp2, y0, y1, hp;               /* into the line; its output (two points, straight between); DC and sub out */
    int32_t fb[4];                              /* the reverb's gains, Q15 */
    int32_t amt, drv, cut;                      /* the level (Q15), the drive (Q8), TONE's index gliding (Q8) */
    int32_t dk, pk, dg, pg;                     /* the ducks: 32767 at a kick, falling; the gains, smoothed (Q15) */
    int32_t dstep, pstep, pdep;                 /* how far they fall a sample (Q8 kept in dk, pk); PUMP's depth, Q15 */
    svf_t f1, f2;
    uint8_t on, pump, was, seen;
} RU;
static volatile int32_t ru_peak;                /* the screen: the rumble's level, falling slowly */

static inline int32_t ru_mulz(int32_t a, int32_t b)   /* towards zero: the reverb's tail dies */
{
    int32_t x = a * b;                          /* (|a| < 2^15, |b| < 2^15) */
    return x < 0 ? -(-x >> 15) : x >> 15;
}
static void rumble_reset(void)
{
    uint32_t i, k;
    for (i = 0; i < RU_LEN; i++) ru_z[i] = 0;
    for (k = 0; k < 4u; k++) { for (i = 0; i < RU_D; i++) ru_v[k][i] = 0; RU.vi[k] = 0; }
    RU.w = 0; RU.lp1 = RU.lp2 = RU.y0 = RU.y1 = RU.hp = 0;
    RU.cut = 0;
    svf_reset(&RU.f1); svf_reset(&RU.f2);
}
/* once a block */
static void rumble_block(void)
{
    uint32_t k, a = P.rum[RM_AMT], l = P.rum[RM_LEN], x10 = tempo_x10 ? tempo_x10 : 1200u;
    int32_t want = (34 + (int32_t)P.rum[RM_TONE] * 40 / 127) << 8;   /* SVF_G index */
    uint32_t hit = kick_hits, s16 = 6615000u / x10;   /* a 16th in frames */
    RU.pump = P.rum[RM_PUMP] != 0u;
    if (a && !RU.was) rumble_reset();
    RU.was = RU.on = a != 0u;
    ru_peak -= ru_peak >> 6;
    if (!a && !RU.pump) { RU.seen = (uint8_t)hit; RU.dk = RU.pk = 0; RU.dg = RU.pg = 32767; return; }
    if ((uint8_t)hit != RU.seen) { RU.seen = (uint8_t)hit; RU.dk = RU.pk = 32767 << 8; }   /* a kick */
    RU.dstep = (int32_t)((32767u << 8) / (s16 + s16 / 4u + 1u));   /* the rumble: back after 5/4 of a 16th */
    RU.pstep = (int32_t)((32767u << 8) / (3u * s16 + s16 / 2u + 1u));   /* the rest: after 3 1/2 */
    RU.pdep = (int32_t)P.rum[RM_PUMP] * 250;
    if (!RU.on) return;
    RU.tap = s16 / 8u;
    if (RU.tap < 8u) RU.tap = 8u;
    if (RU.tap > (RU_LEN - 2u) / 3u) RU.tap = (RU_LEN - 2u) / 3u;
    {   /* 60 dB down after ms: a line of N samples (at 5.5 kHz) loses 463 N / ms, log2 Q8 */
        uint32_t ms = 150u + l * l * 2850u / 16129u;
        for (k = 0; k < 4u; k++) RU.fb[k] = exp2q15(-(int32_t)(463u * RU_N[k] / ms));
    }
    RU.amt = (int32_t)(a * 90u);                /* (0.35 at the top: the kick stays on top) */
    RU.drv = 512 + (int32_t)P.rum[RM_TONE] * 14;   /* x2 .. x9 */
    RU.cut = RU.cut ? RU.cut + ((want - RU.cut) >> 4) : want;
    svf_set(&RU.f1, SVF_G[RU.cut >> 8], 50);
    svf_set(&RU.f2, SVF_G[clampi((RU.cut >> 8) + 12, 0, 127)], 0);
}
/* a sample of the line and the reverb (at an eighth of the rate) */
static int32_t rumble_low(int32_t in)
{
    uint32_t k, t = RU.tap;
    int32_t r[4], s, tp, y;
    ru_z[RU.w] = (int16_t)clip15(in);
    tp = (ru_z[(RU.w - t) & (RU_LEN - 1u)] * 7 + ru_z[(RU.w - 2u * t) & (RU_LEN - 1u)] * 6 +
          ru_z[(RU.w - 3u * t) & (RU_LEN - 1u)] * 7) >> 3;
    RU.w = (RU.w + 1u) & (RU_LEN - 1u);
    for (k = 0; k < 4u; k++) r[k] = ru_mulz(ru_v[k][RU.vi[k]], RU.fb[k]);
    s = r[0] + r[1] + r[2] + r[3];
    y = tp / 2 + (r[0] + r[1] - r[2] + r[3]) / 2;
    s /= 2;
    for (k = 0; k < 4u; k++) {                  /* (a Householder mix: each line less half the sum) */
        ru_v[k][RU.vi[k]] = (int16_t)clip15(r[k] - s + ((k & 1u) ? -tp : tp) / 3);
        RU.vi[k] = RU.vi[k] + 1u < RU_N[k] ? RU.vi[k] + 1u : 0u;
    }
    return y;
}
/* a sample of the mix: i its place in the block, *x *xr the bus with V1 in it */
static inline void rumble_run2(uint32_t i, int32_t *x, int32_t *xr)
{
    int32_t kl, kr;
    if (!RU.on && !RU.pump) return;
    kl = MUL15(kick_l[i], 21000); kr = MUL15(kick_r[i], 21000);   /* (as app_audio scales the mix) */
    if (RU.pump) {                              /* all but V1 down, back in a straight line */
        int32_t e = RU.pk >> 8, g = 32767 - MUL15(e, RU.pdep);
        RU.pg += (g - RU.pg) >> 6;              /* (~1.5 ms: no click) */
        RU.pk = RU.pk > RU.pstep ? RU.pk - RU.pstep : 0;
        *x = kl + MUL15(*x - kl, RU.pg);
        *xr = kr + MUL15(*xr - kr, RU.pg);
    }
    if (RU.on) {
        int32_t v, e = RU.dk >> 8;
        RU.lp1 += (((kl + kr) / 2 - RU.lp1) * 9) >> 7;   /* two poles at ~500 Hz */
        RU.lp2 += ((RU.lp1 - RU.lp2) * 9) >> 7;
        if ((i & 7u) == 0u) { RU.y0 = RU.y1; RU.y1 = rumble_low(MUL15(RU.lp2 * 2, e)); }   /* (cut to a 16th: a
                                                 * long kick rolls as short ones) */
        v = RU.y0 + (((RU.y1 - RU.y0) * (int32_t)(i & 7u)) >> 3);
        v = svf_run(&RU.f1, v, 0u);
        v = soft15((int32_t)(((int64_t)v * RU.drv) >> 8));
        v = svf_run(&RU.f2, v, 0u);             /* (the drive's top rounded off) */
        RU.hp += (v * 16 - RU.hp) >> 8;         /* ~28 Hz (Q4: no dead band) */
        v -= RU.hp >> 4;
        RU.dg += (32767 - e - RU.dg) >> 6;
        RU.dk = RU.dk > RU.dstep ? RU.dk - RU.dstep : 0;
        v = MUL15(MUL15(v, RU.dg), RU.amt);
        if ((v < 0 ? -v : v) > ru_peak) ru_peak = v < 0 ? -v : v;
        *x += v; *xr += v;
    }
}
