/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the master section, in stereo (0.9; before it the mix was mono, and with every PAN in the middle it
 * still is: both sides the same, as before).
 *
 *   DELAY   a bucket-brigade-style echo: SHORT (1 .. 60 ms: chorus, flange, slapback), LONG (40 ms .. 1 s) or PING
 *           (LONG, its echoes left and right in turn, up to ~0.5 s apart), the
 *           time glides when it changes (a tape / BBD pitch bend), saturating feedback (it can run away, softly),
 *           DARK or BRIGHT repeats (VINTAGE: darker, with the hiss and wobble of an old BBD), its own sine LFO on the
 *           time; SYNC sets the time in notes of the tempo (straight, triplet, dotted: 1/32 .. 1/1D, up to ~1 s).
 *           Fed by each voice's SEND; LEVEL is its return.
 *   COMP    a peak compressor: THRESH, AMOUNT (0: off .. a limiter), RELEASE, GAIN (make-up)
 *   MASTER  DRIVE (soft clip, 0: none), VOLUME, the limiter: both sides alike (the louder one leads).
 *   (RUMBLE and PUMP, then BIT, BIGGER and FAT sit between the delay's return and the drive: perk_rumble.c, perk_bit.c, perk_big.c, perk_fat.c) */

#define POOL __attribute__((section(".pool")))
#define DL_LEN 45056u                           /* ~1.02 s */
static int16_t dl_buf[DL_LEN] POOL;
#include "perk_rumble.c"
static struct {
    uint32_t w, lph;                            /* write index; the LFO's phase */
    int32_t t_q8, lp, hp, lpa;                  /* the read time now (frames Q8, gliding); the loop's tone filters (lpa: PING's left) */
    int32_t cenv, cgain;                        /* compressor: the level it follows, the gain now (Q15) */
} D = {.cgain = 32767};
/* the output: VOLUME (64 = x1, 127 = ~x4, as KALK's GAIN: the FM-1 needs it at drum crest factors), then a peak
 * limiter (instant, ~12 ms back) to 1.35x and the soft clip, which rounds that into full scale */
#define LIM_CEIL 44000
static volatile int32_t out_peak;               /* the screen: the master output's peak, falling slowly */
static int32_t lim_env = LIM_CEIL;              /* the output limiter: the level it follows (instant up, ~12 ms down) */

/* SYNC: the delay's time in sixths of a 16th: 1/32 1/16T 1/16 1/8T 1/16D 1/8 1/4T 1/8D 1/4 1/2T 1/4D 1/2 1/1T 1/2D
 * 1/1 1/1D */
#define NDSYNC 17u
static const uint8_t DSYNC6[NDSYNC] = {0, 3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72, 96, 144};
static uint32_t dl_target_q8(void)              /* frames, Q8 */
{
    uint32_t x = P.fx[FX_DTIME], lo, hi;
    if (P.fx[FX_DSYNC] && P.fx[FX_DSYNC] < NDSYNC) {   /* a sixth of a 16th: 44100 * 60 / (BPM * 24) frames */
        uint32_t f = DSYNC6[P.fx[FX_DSYNC]] * 1102500u / (tempo_x10 ? tempo_x10 : 1200u);   /* (< 2^28) */
        return (f < 44u ? 44u : f > DL_LEN - 8u ? DL_LEN - 8u : f) << 8;
    }
    if (P.fx[FX_DRANGE]) { lo = 1764u; hi = 44100u; } else { lo = 44u; hi = 2646u; }
    return (lo + (hi - lo) * x * x / 16129u) << 8;
}

/* RANGE PING: two taps on the one line, at t (left) and 2t (right), the feedback from the second: t L, 2t R, 3t L ... */
#define DR_PING 2u
static inline int32_t dl_read(int32_t t)        /* frames Q8 back from the write place, interpolated */
{
    int32_t ti = t >> 8, fr = (t & 255) << 7, a, b;
    uint32_t r = (D.w + DL_LEN - (uint32_t)ti) % DL_LEN;
    a = dl_buf[r]; b = dl_buf[r ? r - 1u : DL_LEN - 1u];
    return a + MUL15(b - a, fr);
}
static void fx_render(int32_t *mix, int32_t *mixr, const int32_t *send, int32_t *out, uint32_t n)
{
    uint32_t i, fb = P.fx[FX_DFB], ret = P.fx[FX_DRET], depth = P.fx[FX_DDEPTH];
    int32_t opk = 0;
    rumble_block();
    bit_block();
    bigger_block();
    fat_block();
    int32_t fbq = (int32_t)(fb * 290u);         /* 0 .. ~1.12 */
    int32_t retq = (int32_t)(ret * ret * 32767u / 16129u);
    uint32_t vint = P.fx[FX_DTONE] == 2u;       /* VINTAGE */
    uint32_t ping = P.fx[FX_DRANGE] == DR_PING;
    int32_t tone = P.fx[FX_DTONE] == 1u ? 26000 : vint ? 6000 : 9000;   /* the loop's low pass: BRIGHT / DARK / VINTAGE */
    uint32_t lfo_inc = 2000u + (uint32_t)P.fx[FX_DRATE] * P.fx[FX_DRATE] * 59u;   /* ~0.02 .. 10 Hz */
    int32_t target = (int32_t)dl_target_q8();
    int32_t mdepth = (int32_t)(((uint32_t)target >> 8) * depth / 400u + depth * 3u);   /* frames */
    int32_t tmax = (int32_t)((ping ? (DL_LEN - 4u) / 2u : DL_LEN - 4u) << 8);
    /* compressor */
    uint32_t thr = P.fx[FX_CTHR], amt = P.fx[FX_CAMT];
    int32_t thrq = 1200 + (int32_t)(thr * thr * 31000u / 16129u);
    uint32_t rel_k = 32767u - (40u + (127u - P.fx[FX_CREL]) * 6u);   /* per sample, Q15 */
    int32_t make = 32767 + (int32_t)P.fx[FX_CGAIN] * 520;   /* up to ~3x */
    uint32_t md = P.fx[FX_MDRIVE];
    int32_t mdg = 256 + (int32_t)(md * md * 10u * 256u / 16129u);
    int32_t vol = (int32_t)((uint32_t)P.fx[FX_VOL] * P.fx[FX_VOL]);   /* Q12 */
    int32_t want = 32767;
    int32_t fb1 = fbq > 32767 ? 32767 : fbq;     /* PING: the right tap one feedback down, the loop two: t, 2t, 3t at 1, fb, fb^2 */
    if (ping) fbq = MUL15(fbq, fbq) + (fbq > 32767 ? fbq - 32767 : 0);

    for (i = 0; i < n; i++) {
        int32_t x = mix[i], xr = mixr[i], d = 0;
        /* ---- the delay */
        if (ret || fb || send[i]) {
            int32_t t, dfb;
            D.t_q8 += (target - D.t_q8) >> 11;  /* the glide */
            D.lph += lfo_inc;
            t = D.t_q8 + ((sin15(D.lph) * mdepth) >> 7);
            if (vint) t += noise15() >> 8;      /* (VINTAGE: a clock that wanders a little) */
            if (t < 512) t = 512;
            if (t > tmax) t = tmax;
            d = dl_read(t);
            dfb = ping ? dl_read(2 * t) : d;    /* (PING: the right tap, and the loop, at 2t) */
            D.lp += MUL15(dfb - D.lp, tone);    /* the repeats darker each time */
            D.hp += (D.lp - D.hp) >> 9;         /* and no rumble */
            {
                int32_t in = send[i] + MUL15(D.lp - D.hp, fbq);
                if (vint) in += noise15() >> 11; /* (and its hiss: ~-65 dB, more as the feedback builds) */
                dl_buf[D.w] = (int16_t)soft15(in);
            }
            D.w = D.w + 1u < DL_LEN ? D.w + 1u : 0u;
            if (ping) {
                if (vint) { D.lpa += MUL15(d - D.lpa, tone); d = D.lpa; }
                x += MUL15(d, retq);
                xr += MUL15(MUL15(vint ? D.lp : dfb, fb1), retq);
            } else {
                d = MUL15(vint ? D.lp : d, retq);
                x += d; xr += d;
            }
        }
        /* ---- RUMBLE, PUMP (perk_rumble.c) */
        rumble_run2(i, &x, &xr);
        /* ---- BIT (perk_bit.c) */
        bit_run2(&x, &xr);
        /* ---- BIGGER (perk_big.c) */
        bigger_run2(&x, &xr);
        /* ---- FAT (perk_fat.c) */
        fat_run2(&x, &xr);
        /* ---- master drive */
        if (md) { x = soft15((int32_t)(((int64_t)x * mdg) >> 8)); xr = soft15((int32_t)(((int64_t)xr * mdg) >> 8)); }
        /* ---- compressor (the louder side for both) */
        if (amt) {
            int32_t ax = x < 0 ? -x : x, axr = xr < 0 ? -xr : xr;
            if (axr > ax) ax = axr;
            if (ax > D.cenv) D.cenv += (ax - D.cenv) >> 4;   /* ~0.4 ms attack */
            else D.cenv = (int32_t)(((int64_t)D.cenv * rel_k) >> 15);
            if ((i & 7u) == 0u) {
                want = 32767;
                if (D.cenv > thrq) {
                    int32_t full = (thrq << 15) / D.cenv;   /* a limiter's gain (32-bit: thrq < 2^16) */
                    want = 32767 - (int32_t)(((32767 - full) * (int32_t)amt) / 127);
                }
            }
            D.cgain += (want - D.cgain) >> 6;
            x = MUL15(x, D.cgain); xr = MUL15(xr, D.cgain);
            x = (int32_t)(((int64_t)x * make) >> 15); xr = (int32_t)(((int64_t)xr * make) >> 15);
        }
        x = (int32_t)(((int64_t)x * vol) >> 12); xr = (int32_t)(((int64_t)xr * vol) >> 12);
        {
            int32_t ax = x < 0 ? -x : x, axr = xr < 0 ? -xr : xr;
            if (axr > ax) ax = axr;
            if (ax > lim_env) lim_env = ax;
            else if (lim_env > LIM_CEIL) lim_env -= (lim_env >> 9) + 1;
            if (lim_env > LIM_CEIL) {
                int32_t lg = (LIM_CEIL << 15) / lim_env;
                x = (int32_t)(((int64_t)x * lg) >> 15); xr = (int32_t)(((int64_t)xr * lg) >> 15);
            }
        }
        x = soft15(x); xr = soft15(xr);
        if ((x < 0 ? -x : x) > opk) opk = x < 0 ? -x : x;
        if ((xr < 0 ? -xr : xr) > opk) opk = xr < 0 ? -xr : xr;
        out[2u * i] = x;
        out[2u * i + 1u] = xr;
    }
    out_peak = opk > out_peak ? opk : out_peak - (out_peak >> 4);
}
