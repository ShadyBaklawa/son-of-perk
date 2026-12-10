/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: BIT, a digital destroyer on the master bus (after the delay's return, before the drive). An original
 * effect in the spirit of bit-level distortion boxes:
 *   STUTTER  a tuned buffer: HOLD loops the last SIZE (a note's period) at SPEED (backwards below 64)
 *   PRE      high pass and low pass, resonant
 *   RATE     sample-rate reduction, 12 = an octave down
 *   BITS     the signal as 8 bits: ACTIVE and INVERT masks, per-bit delays (SPREAD), nibble SWAP, a rotate (SHIFT),
 *            ERROR (only what the bits changed)
 *   CLIP     a threshold: the clipped part and the part cut off ("++"), each at its own level, either negative
 *   POST     low pass and high pass, the same resonance
 *   MIX      dry (after the stutter) / wet (with its DC taken out); 0 with no HOLD: off
 *   MOD      the LFO and an envelope follower (the input), each on one target, depth up or down
 * Stereo (0.9): one set of controls (the knobs, the envelope of both sides, the stutter's place); each side its own
 * filters, held sample, bit history, DC and stutter buffer. Both sides the same: the same as the mono BIT before.
 * Runs in the audio interrupt, a sample at a time; bit_block() once per 32. Integers only. */

#define SB_LEN 2048u
static int16_t sbuf[2][SB_LEN] __attribute__((section(".pool")));
static const uint16_t SEMI_Q16[12] = {65535, 61858, 58386, 55109, 52016, 49097, 46341, 43740, 41285, 38968, 36781, 34716};
static struct {
    uint8_t on, hp, lp, polo, pohi, swap, err, held, hw;
    int8_t shift;
    uint8_t act, inv, off[8];
    uint32_t sr_ph, sr_inc, sr_new;
    int32_t thr, gclip, gplus, mix, env, envd;
    uint32_t sw, s_start, s_len, s_rd;
    int32_t s_pos, s_spd;                       /* Q8 */
} B;
static struct { svf_t php, plp, polp, pohp; int32_t sr_hold, dc; uint8_t hist[64]; } BC[2];   /* each side's */
static volatile int32_t bit_env;                /* the screen: the envelope follower */

static int32_t bmod(uint32_t base, uint32_t lo, uint32_t hi, int32_t d) { return clampi((int32_t)base + d, (int32_t)lo, (int32_t)hi); }

/* once a block: the knobs, with the modulation, into the state */
static void bit_block(void)
{
    const uint8_t *x = P.bx;
    int32_t dl = ((lfo_now >> 8) * ((int32_t)x[BX_LDEP] - 64)) >> 6;   /* +-128: the whole range */
    int32_t de = ((B.env >> 8) * ((int32_t)x[BX_EDEP] - 64)) >> 6;
    int32_t d[NBM];
    uint32_t i, res, sr, spread;
    for (i = 0; i < NBM; i++) d[i] = 0;
    if (x[BX_LDST] < NBM) d[x[BX_LDST]] += dl;
    if (x[BX_EDST] < NBM) d[x[BX_EDST]] += de;
    B.mix = bmod(x[BX_MIX], 0, 127, d[BM_MIX]) * 258;
    B.on = B.mix > 0 || x[BX_HOLD];
    res = x[BX_RES];
    B.hp = x[BX_PHP] > 0u; B.lp = x[BX_PLP] < 127u; B.polo = x[BX_POLP] < 127u; B.pohi = x[BX_POHP] > 0u;
    for (i = 0; i < 2u; i++) {
        if (B.hp) svf_set(&BC[i].php, SVF_G[x[BX_PHP] & 127u], res);
        if (B.lp) svf_set(&BC[i].plp, SVF_G[bmod(x[BX_PLP], 0, 127, d[BM_PLP])], res);
        if (B.polo) svf_set(&BC[i].polp, SVF_G[bmod(x[BX_POLP], 0, 127, d[BM_POLP])], res);
        if (B.pohi) svf_set(&BC[i].pohp, SVF_G[x[BX_POHP] & 127u], res);
    }
    sr = (uint32_t)bmod(x[BX_SR], 0, 96, d[BM_SR] * 3 / 4);
    B.sr_inc = sr ? (uint32_t)SEMI_Q16[sr % 12u] >> (sr / 12u) : 0u;
    B.act = (uint8_t)bmod(x[BX_ACT], 0, 255, d[BM_ACT] * 2);
    B.inv = x[BX_INV];
    B.shift = (int8_t)(bmod(x[BX_SHIFT], 0, 14, d[BM_SHIFT] / 9) - 7);
    B.swap = x[BX_SWAP] & 1u; B.err = x[BX_ERR] & 1u;
    spread = (uint32_t)bmod(x[BX_SPREAD], 0, 15, d[BM_SPREAD] / 8);
    for (i = 0; i < 8u; i++) B.off[i] = (uint8_t)(spread * (7u - i) / 2u);   /* the low bits late */
    B.thr = bmod(x[BX_THR], 1, 127, d[BM_THR]) * 258;
    B.gclip = ((int32_t)x[BX_CLIP] - 64) * 1024;   /* Q15: -2 .. +2 */
    B.gplus = ((int32_t)x[BX_PLUS] - 64) * 1024;
    {
        uint32_t note = x[BX_SIZE] < 24u ? 24u : x[BX_SIZE] > 96u ? 96u : x[BX_SIZE];
        uint32_t len = 0xFFFFFFFFu / INC_NOTE[note];
        B.s_len = len < 16u ? 16u : len > SB_LEN - 32u ? SB_LEN - 32u : len;
        B.s_spd = ((int32_t)x[BX_SPEED] - 64) * 8;
    }
    bit_env = B.env;
}

/* once a sample, both sides: the envelope (of the louder side), the stutter's place, the rate's clock */
static inline void bit_step(int32_t l, int32_t r)
{
    int32_t a = l < 0 ? -l : l, ar = r < 0 ? -r : r;
    if (ar > a) a = ar;
    B.env += a > B.env ? (a - B.env) >> 6 : -((B.env >> 11) + 1);   /* ~1.5 ms up, ~45 ms down */
    if (B.env < 0) B.env = 0;
    sbuf[0][B.sw] = (int16_t)clampi(l, -32767, 32767);   /* the stutter: the input always recorded */
    sbuf[1][B.sw] = (int16_t)clampi(r, -32767, 32767);
    B.sw = (B.sw + 1u) & (SB_LEN - 1u);
    if (P.bx[BX_HOLD]) {                        /* HOLD loops the last s_len */
        int32_t span = (int32_t)(B.s_len << 8);
        if (!B.held) { B.held = 1; B.s_start = (B.sw + SB_LEN - B.s_len) & (SB_LEN - 1u); B.s_pos = 0; }
        B.s_pos += B.s_spd;
        while (B.s_pos >= span) B.s_pos -= span;
        while (B.s_pos < 0) B.s_pos += span;
        B.s_rd = (B.s_start + ((uint32_t)B.s_pos >> 8)) & (SB_LEN - 1u);
    } else B.held = 0;
    B.sr_new = 0;
    if (B.on && B.sr_inc) {
        B.sr_ph += B.sr_inc;
        if (B.sr_ph >= 65536u) { B.sr_ph -= 65536u; B.sr_new = 1; }
    }
}
/* one side (c 0 left, 1 right), after bit_step; the bit history's write place moves after both */
static inline int32_t bit_side(uint32_t c, int32_t x)
{
    int32_t dry, y, cl;
    uint32_t i;
    if (B.held) x = sbuf[c][B.s_rd];
    if (!B.on) return x;
    dry = x;
    /* pre filters */
    if (B.hp) x = svf_run(&BC[c].php, x, 2);
    if (B.lp) x = svf_run(&BC[c].plp, x, 0);
    x = clampi(x, -32767, 32767);
    /* the rate */
    if (B.sr_inc) {
        if (B.sr_new) BC[c].sr_hold = x;
        x = BC[c].sr_hold;
    }
    /* the bits */
    {
        int32_t q = clampi(x >> 8, -128, 127);
        uint32_t ob = (uint32_t)q & 0xFFu;
        BC[c].hist[B.hw] = (uint8_t)ob;
        if (B.off[0]) {
            ob = 0;
            for (i = 0; i < 8u; i++) ob |= BC[c].hist[(B.hw - B.off[i]) & 63u] & (1u << i);
        }
        ob &= B.act;
        ob ^= B.inv;
        if (B.swap) ob = ((ob << 4) | (ob >> 4)) & 0xFFu;
        if (B.shift > 0) ob = ((ob >> B.shift) | (ob << (8 - B.shift))) & 0xFFu;
        else if (B.shift < 0) ob = ((ob << -B.shift) | (ob >> (8 + B.shift))) & 0xFFu;
        y = (int32_t)(int8_t)ob * 256;
        if (B.err) y = x - y;
    }
    /* the threshold: the clipped part and what was cut off, each at its level */
    cl = clampi(y, -B.thr, B.thr);
    y = MUL15(cl, B.gclip) + MUL15(y - cl, B.gplus);
    y = clampi(y, -65535, 65535);
    /* post filters */
    if (B.polo) y = svf_run(&BC[c].polp, y, 0);
    if (B.pohi) y = svf_run(&BC[c].pohp, y, 2);
    /* no DC: a rotated or inverted bit turns quiet into a constant (14 Hz high pass) */
    BC[c].dc += (y - BC[c].dc) >> 9;
    y -= BC[c].dc;
    return dry + MUL15(clampi(y, -65535, 65535) - dry, B.mix);
}
static inline void bit_run2(int32_t *l, int32_t *r)
{
    bit_step(*l, *r);
    *l = bit_side(0, *l);
    *r = bit_side(1, *r);
    if (B.on) B.hw = (uint8_t)((B.hw + 1u) & 63u);
}

static void bx_default(uint8_t *x)
{
    static const uint8_t X0[NBX] = {255, 0, 7, 0,  0, 0, 0, 0,  127, 96, 96, 20,  0, 127, 127, 0,  0, 60, 96, 0,
                                    BM_OFF, 64, BM_OFF, 64};
    uint32_t i;
    for (i = 0; i < NBX; i++) x[i] = X0[i];
}
