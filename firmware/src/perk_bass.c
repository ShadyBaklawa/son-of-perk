/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the bass (BS, the fifth track). A monophonic additive synth: up to 32 partials, each its own sine,
 * their levels and pitches worked out every block (32 frames) and eased in over it. Original code; the ideas follow
 * the additive bass synths of the Reaktor world (Lazerbass and friends): shape a spectrum, then bend it.
 *
 *   ALGO / MODE   nine spectra: SAW (SAW, DUAL, BRIGHT), SQUARE (SQUARE, PULSE, NARROW), SPECT (IMPULSE, TRIANGLE,
 *                 FORMANT)
 *   TUNE          the note (a step's TUNE lock: its note); DECAY the level's decay (127: held)
 *   P1 BRIGHT     the brightness: a low pass on the partials (BRIGHT 0: the fundamental alone)
 *   P2 LASER      where the periodic filter's peaks sit: sweep it (the mod envelope, the LFO) and they run through
 *                 the spectrum
 *   PART page     PARTS (4..32), BEAT (each partial drifts a little off: a slow shimmer), DISP (the partials
 *                 squeezed or stretched: inharmonic), SUB (a sine an octave down)
 *   SPECT page    the periodic filter: AMOUNT, CYCLES (peaks across the partials, 1..16), PEAK, LIN / LOG
 *   GROUP page    MASK (every 2nd..8th partial is group B), SHIFT (group B's pitch, +-4 partials), BAL (A / B),
 *                 PHASE (at a note: RESET, FREE, RANDOM)
 *   MOD page      the mod envelope (ATTACK, DECAY) and its depth on BRIGHT and LASER
 *   GLIDE page    GLIDE (a slide step's time), >CUT (the envelope on CUTOFF), ACCENT (how much more an accent
 *                 opens), and RESO is on SWITCH
 * The partials are scaled to the same loudness whatever the spectrum (a steady bass under the sweeps); the amp
 * envelope, the filter, the drive and the level are the voice's own, as every voice. */

#define NPART 32u
#define BASS_RMS 9000                           /* the partials' level (RMS, Q15) */
#define INC_TOP 0x6E000000u                     /* ~19 kHz: no partial above it (no aliasing) */

static struct {
    uint32_t ph[NPART], inc[NPART];
    int32_t amp[NPART], da[NPART], tgt[NPART];  /* the level now and its step per sample (Q23), where it goes (Q15) */
    uint32_t nr;                                /* partials rendered this block (fading ones too) */
    uint32_t sph, sinc;                         /* the sub */
    int32_t samp, sda, stgt;                    /* (Q23, Q23, Q15) */
    int32_t pitch, target;                      /* the note (n16 Q8) now, gliding, and where it goes */
    uint32_t menv, k32;                         /* the mod envelope, Q30; its decay per block */
    int32_t me;                                 /* the mod envelope now, Q15 (an accent: up to 2x) */
    int16_t buf[32];                            /* the block, rendered partial by partial */
    uint32_t bi;
    uint8_t mup, slide, acc, slide_next, note_in;   /* (note_in: a note from MIDI for the next hit, 0: the knob's) */
} BA;

static void bass_render(void);
static uint32_t isqrt32(uint32_t v)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1;
        b >>= 2;
    }
    return r;
}

/* a hit: a new note (the phases as PHASE says, the mod envelope from the start), or a slide (the pitch glides to
 * it, nothing restarts) */
static void bass_start(const uint8_t *q, uint32_t vel, int slide)
{
    uint32_t note = BA.note_in ? BA.note_in : q[VP_TUNE], k;
    BA.note_in = 0;
    if (note < 12u) note = 12u;
    if (note > 96u) note = 96u;
    BA.target = (int32_t)(note << 12);           /* n16 Q8 */
    BA.acc = (uint8_t)(vel >= 120u);
    BA.slide = (uint8_t)slide;
    if (slide) return;
    BA.pitch = BA.target;
    if (P.bv[BV_PHASE] == PH_RESET) { for (k = 0; k < NPART; k++) BA.ph[k] = 0; BA.sph = 0; }
    else if (P.bv[BV_PHASE] == PH_RANDOM) { for (k = 0; k < NPART; k++) BA.ph[k] = rnd(); BA.sph = 0; }
    BA.menv = 0;
    BA.mup = 1;
}

/* the block's partials (and the mod envelope, the glide) */
static void bass_block(const uint8_t *q)
{
    const uint8_t *bv = P.bv;
    const int16_t *spec;
    uint32_t i, n, nprev = BA.nr, inc0, kc8, cyc8, pw, m, energy = 0, e, gain;
    int32_t c, sh, gA, gB, amt, posq, bright, d, binc;
    /* the glide (a slide step), in 1/16 semitones Q8 */
    if (BA.slide && BA.pitch != BA.target) {
        uint32_t g = bv[BV_GLIDE], tb = 2u + g * g / 12u;   /* its time constant in blocks: ~1.5 ms .. ~1 s */
        int32_t diff = BA.target - BA.pitch, st = (int32_t)(((int64_t)diff * (int32_t)(65536u / tb)) >> 16);
        if (st == 0) st = diff > 0 ? 1 : -1;
        BA.pitch = (diff > 0 ? BA.pitch + st > BA.target : BA.pitch + st < BA.target) ? BA.target : BA.pitch + st;
    } else if (!BA.slide) BA.pitch = BA.target;
    inc0 = inc_n16(BA.pitch >> 8);
    /* the mod envelope: a linear attack, an exponential decay */
    if (BA.mup) {
        uint32_t a = bv[BV_MATK], fr = 44u * (1u + a * a / 32u);   /* up to ~0.5 s */
        uint32_t st = a ? ENV_ONE / fr * 32u : ENV_ONE;
        BA.menv = BA.menv + st >= ENV_ONE ? ENV_ONE : BA.menv + st;
        if (BA.menv >= ENV_ONE) BA.mup = 0;
    } else {
        uint32_t k = DECAY_K[bv[BV_MDEC] > 126u ? 126u : bv[BV_MDEC]];
        for (i = 0; i < 5u; i++) k = (uint32_t)(((uint64_t)k * k) >> 32);   /* k^32: a block */
        BA.menv = bv[BV_MDEC] >= 127u ? BA.menv : env_dec(BA.menv, k);
    }
    BA.me = (int32_t)(BA.menv >> 15);
    if (BA.acc) BA.me += BA.me * (int32_t)bv[BV_ACC] / 127;
    /* what the knobs and the envelope ask */
    bright = clampi((int32_t)q[VP_P1] + ((BA.me * ((int32_t)bv[BV_M2BRT] - 64)) >> 14), 0, 127);
    kc8 = 256u + (uint32_t)(bright * bright) * 39u * 256u / 16129u;   /* the brightness: partial 1 .. 40, Q8 */
    posq = (int32_t)q[VP_P2] * 258 + ((BA.me * ((int32_t)bv[BV_M2PF] - 64)) >> 6);   /* LASER: in cycles, Q15 */
    amt = (int32_t)bv[BV_PFAMT] * 258;
    cyc8 = 256u + (uint32_t)bv[BV_PFCYC] * 15u * 256u / 127u;
    pw = 1u + (uint32_t)bv[BV_PFPEAK] * 7u / 127u;
    d = (int32_t)bv[BV_DISP] - 64;
    c = d * (d < 0 ? -d : d) * 634 / 4096;     /* dispersion: partial k moves by c k (k - 1), Q16 */
    m = bv[BV_MASK] > 7u ? 7u : bv[BV_MASK];
    sh = ((int32_t)bv[BV_SHIFT] - 64) * 4096;
    gA = bv[BV_BAL] <= 64u ? 32767 : (int32_t)(127u - bv[BV_BAL]) * 520;
    gB = bv[BV_BAL] >= 64u ? 32767 : (int32_t)bv[BV_BAL] * 512;
    binc = (int32_t)((uint32_t)bv[BV_BEAT] * bv[BV_BEAT] * 36u);   /* up to ~6 Hz off */
    spec = &BASS_SPEC[((q[VP_ALGO] % 3u) * 3u + q[VP_MODE] % 3u) * NPART];
    n = 4u + (uint32_t)bv[BV_PARTS] * 28u / 127u;
    /* last block's ramps arrived */
    for (i = 0; i < nprev; i++) BA.amp[i] = BA.tgt[i] * 256;
    BA.samp = BA.stgt * 256;
    for (i = 0; i < n; i++) {
        uint32_t k = i + 1u, inc, x, x2, x4, inB = m && k % (m + 1u) == 0u;
        int32_t a = spec[i], r = (int32_t)(k << 16) + c * (int32_t)(k * (k - 1u));
        if (inB) r += sh;
        inc = r > 4096 ? (uint32_t)(((uint64_t)inc0 * (uint32_t)r) >> 16) : 0u;
        inc += (uint32_t)((binc * BEAT_SPREAD[i]) >> 8);   /* (below 0: wraps to the top, left out below) */
        if (r <= 4096 || inc >= INC_TOP || inc < 64u) a = 0;
        BA.inc[i] = inc;
        if (!a) { BA.tgt[i] = 0; continue; }
        /* the brightness: 1 / (1 + (k / kc)^4) */
        x = (k << 16) / kc8;
        if (x > 2048u) x = 2048u;               /* (k / kc <= 8: x^4 fits in 32 bits) */
        x2 = x * x >> 8; x4 = x2 * x2 >> 8;
        a = MUL15(a, (int32_t)((32767u << 8) / (256u + x4)));
        /* the periodic filter: peaks every so many partials (LIN) or octaves (LOG), moved by LASER */
        if (amt) {
            uint32_t u = bv[BV_PFLOG] ? (uint32_t)LOG2_Q8[k] * cyc8 / 5u : k * cyc8 * 8u, j;   /* cycles, Q16 */
            int32_t h = (32767 + sin15((u << 16) + ((uint32_t)posq << 17) + 0x40000000u)) >> 1, hp = h;
            for (j = 1; j < pw; j++) hp = MUL15(hp, h);
            a = MUL15(a, 32767 - amt + MUL15(amt, hp));
        }
        a = MUL15(a, inB ? gB : gA);
        BA.tgt[i] = a;
        energy += (uint32_t)((a >> 4) * (a >> 4));
    }
    for (; i < nprev; i++) BA.tgt[i] = 0;        /* (fewer partials than before: those fade out) */
    /* the same loudness whatever the spectrum (up to 6x for a thin one) */
    e = isqrt32(energy) << 4;
    gain = e ? (uint32_t)BASS_RMS * 5793u / e : 4096u;   /* Q12 (5793: 4096 sqrt 2, a sine's peak over its RMS) */
    if (gain > 6u * 4096u) gain = 6u * 4096u;
    for (i = 0; i < n; i++) BA.tgt[i] = clampi((int32_t)(((int64_t)BA.tgt[i] * gain) >> 12), -32767, 32767);
    BA.nr = n > nprev ? n : nprev;
    for (i = 0; i < BA.nr; i++) BA.da[i] = (BA.tgt[i] * 256 - BA.amp[i]) >> 5;   /* (exact: 32 frames a block) */
    /* the sub: a sine an octave down */
    BA.sinc = inc0 >> 1;
    BA.stgt = (int32_t)bv[BV_SUB] * 160;
    BA.sda = (BA.stgt * 256 - BA.samp) >> 5;
    bass_render();
}

/* the block (32 frames), partial by partial (each one's phase and level stay in registers: much the cheapest way);
 * a silent partial costs nothing. The strongest (the first eight) read the sine interpolated, the rest straight from
 * the table: clean enough, and cheaper. Q15, before the voice's envelope, filter and drive */
static void bass_render(void)
{
    int32_t acc[32];
    uint32_t j, k, n = BA.nr;
    for (j = 0; j < 32u; j++) acc[j] = 0;
    for (k = 0; k < n; k++) {
        uint32_t ph = BA.ph[k], inc = BA.inc[k];
        int32_t a = BA.amp[k], da = BA.da[k];
        if (!a && !da) { BA.ph[k] = ph + inc * 32u; continue; }
        if (k < 8u) for (j = 0; j < 32u; j++) { ph += inc; a += da; acc[j] += ((a >> 8) * sin15(ph)) >> 6; }
        else for (j = 0; j < 32u; j++) { ph += inc; a += da; acc[j] += ((a >> 8) * SINE_T[ph >> 22]) >> 6; }
        BA.ph[k] = ph; BA.amp[k] = a;
    }
    if (BA.samp | BA.sda) {
        uint32_t ph = BA.sph, inc = BA.sinc;
        int32_t a = BA.samp, da = BA.sda;
        for (j = 0; j < 32u; j++) { ph += inc; a += da; acc[j] += ((a >> 8) * sin15(ph)) >> 6; }
        BA.sph = ph; BA.samp = a;
    }
    for (j = 0; j < 32u; j++) BA.buf[j] = (int16_t)soft15(acc[j] >> 9);
    BA.bi = 0;
}
static inline int32_t bass_src(void) { return BA.buf[BA.bi++ & 31u]; }
