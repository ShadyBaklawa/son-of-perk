/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the four voices, all synthesised. Every voice has the same eight knobs (TUNE DECAY P1 P2, CUTOFF DRIVE
 * SEND LEVEL) and three switches (ALGO, MODE, VCF). Each voice has three algorithms of three modes (V3 and V4 a fourth): 42
 * sounds.
 *
 *   V1  FOLD   sine + pitch env + wavefolder        modes: no transient / noise transient / pulse transient
 *       WAVE   a morphing wave + pitch env          modes: ANALOG (sine tri saw square) / PHASE (bend) / STEP
 *       FM     a 2-operator FM kick                 modes: ratio 1 / 2 / 3.5
 *   V2  FOLD, WAVE as V1, tuned higher
 *       CPLX   FM with a free modulator             modes: its wave SINE / TRI / SQUARE
 *   V3  SNARE  two sines + noise                    modes: TIGHT / FAT / RIM
 *       CLAP   bursts of band-passed noise          modes: 2 / 3 / 4 bursts
 *       STRING plucked (Karplus-Strong)             modes: excited by NOISE / CLICK / FM
 *       CHORD  four oscillators, a chord            modes: STAB / STRUM / WIDE   (a fourth algorithm)
 *   V4  NOISE  noise                                modes: WHITE / CRUSH / RING
 *       METAL  six squares                          modes: CLOSED / OPEN / RIDE
 *       CYMBAL inharmonic FM + noise                modes: BELL / GONG / CRASH
 *       DIGI   digital noise: shift registers, bytes modes: LONG / SHORT / BYTES (a fourth algorithm)
 *   BS  the bass (perk_bass.c): additive, a note per step   SAW / SQUARE / SPECT, three spectra each
 *
 * DECAY at the top (127) holds the voice open: a drone. The filter is a state-variable LP / BP / HP with a little
 * resonance; DRIVE is a dry / wet overdrive. An accented step plays at full level, the others a little softer.
 * Runs in the audio interrupt: voice_trigger() at a step, voices_render() every block. Reads P.vp (bytes). */

enum { A_V1FOLD, A_V1WAVE, A_V1FM, A_V2FOLD, A_V2WAVE, A_V2CPLX, A_SNARE, A_CLAP, A_STRING, A_NOISE, A_METAL, A_CYM,
       A_BSAW, A_BSQR, A_BSPEC, A_CHORD, A_DIGI, NENG };
#define KS_LEN 2048u

typedef struct {
    uint8_t on, eng, mode, vcf, cut, bursts, drone, res;
    uint32_t ph, ph2, mph[6], inc, inc2;
    uint32_t env, ek, att;                      /* amplitude Q30: attack step (0: none), decay */
    uint32_t penv, pk;                          /* pitch envelope Q30 */
    uint32_t nenv, nk;                          /* noise / transient / FM index envelope Q30 */
    uint32_t t, next_burst, spacing, click;     /* frames since the hit; clap bursts; the pulse transient */
    int32_t base16, dc, last, lp, hp, hold, holdc;
    int32_t dg, dmix, dbias, lv, snd;           /* drive Q8, its wet share Q15, bias; level, send Q15 */
    svf_t f, bp;
    uint32_t ks_n, ks_i;                        /* string: its length, where we are */
    uint32_t cinc[4];                           /* CHORD: its four notes' increments (a block's); DIGI: [0] the register */
    uint32_t t2;                                /* DIGI: the byte loop's place */
    int32_t ks_z;
    uint8_t q[NVP];                             /* the knobs as they sound now: the voice's, a step's lock, the LFO */
    uint8_t lk[NKNOB];                          /* the last step's locks (NOLOCK: none) */
    int32_t qs[NKNOB];                          /* the eight knobs gliding, Q16 */
    uint8_t qok;
    int32_t vel;                                /* the hit's level, Q15 */
    int32_t mq;                                 /* how muted it is (MUTE as SOUND), Q15: 0 heard .. 32767 silent */
} voice_t;
static voice_t V[NTRK];
static int16_t ks_buf[KS_LEN];                  /* V3's string */
static int32_t kick_l[32], kick_r[32];          /* V1 alone, as it went into the mix (RUMBLE, PUMP: perk_rumble.c) */
static uint8_t kick_hits;                       /* ... and its hits, counted */
static volatile uint8_t hit_flash[NTRK];        /* the screen: a voice was struck */
/* the screen's telemetry: each voice's peak (falling slowly) and a scope of its last ~260 ms (a point every 8 blocks:
 * the loudest sample in them, signed) */
#define SCOPE_N 48u
static volatile int16_t scope[NTRK][SCOPE_N];
static volatile uint8_t scope_w;
static volatile int32_t vpeak[NTRK];
static int32_t scope_acc[NTRK];
static uint8_t scope_div;
static volatile int32_t lfo_now;                /* the LFO now, Q15 (perk_seq.c), and its master level */
static volatile uint8_t voice_mute;             /* the voices silenced (MUTE as SOUND: muted, or not soloed), a bit each */
#include "perk_bass.c"

/* the knobs as they sound: the voice's own, or the last step's lock; GLIDE eases the eight knobs toward that; then
 * the LFO, at each knob's own depth */
static void voice_eff(uint32_t v)
{
    voice_t *o = &V[v];
    const uint8_t *src = P.vp[v];
    uint32_t i, g = P.glide;
    int32_t k16 = 30 + (int32_t)((127u - (g > 127u ? 127u : g)) * (127u - (g > 127u ? 127u : g)) * (127u - (g > 127u ? 127u : g)) / 32u);
    for (i = NKNOB; i < NVP; i++) o->q[i] = src[i];
    for (i = 0; i < NKNOB; i++) {
        int32_t tv = (int32_t)(o->lk[i] != NOLOCK ? o->lk[i] : src[i]) << 16;
        if (!g || !o->qok || (v == TRK_BASS && i == VP_TUNE)) o->qs[i] = tv;   /* (the bass's note: its own glide) */
        else o->qs[i] += (int32_t)(((int64_t)(tv - o->qs[i]) * k16) >> 16);
        o->q[i] = (uint8_t)clampi((o->qs[i] + 32768) >> 16, 0, 127);
        if (lfo_now && P.ldep[v][i] && P.ldep[v][i] != LDEP_0) {
            int32_t x = (int32_t)o->q[i] + ((lfo_now * ((int32_t)P.ldep[v][i] - (int32_t)LDEP_0)) >> 15);   /* up to +-63 */
            o->q[i] = (uint8_t)clampi(x, 0, i == VP_DECAY ? 126 : 127);
        }
    }
    o->qok = 1;
}

static const int16_t TUNE_LO[NTRK] = {22, 34, 40, 64, 0};   /* TUNE 0..127 spans 4 octaves from here (MIDI notes) */
static const char *const ALGO_NAME[NENG] = {"FOLD", "WAVE", "FM", "FOLD", "WAVE", "CPLX", "SNARE", "CLAP", "STRING",
                                            "NOISE", "METAL", "CYMBAL", "SAW", "SQUARE", "SPECT", "CHORD", "DIGI"};
static const char *const MODE_NAME[NENG][3] = {
    {"CLEAN", "NOISE TR", "PULSE TR"}, {"ANALOG", "PHASE", "STEP"}, {"RATIO 1", "RATIO 2", "RATIO 3.5"},
    {"CLEAN", "NOISE TR", "PULSE TR"}, {"ANALOG", "PHASE", "STEP"}, {"SINE", "TRI", "SQUARE"},
    {"TIGHT", "FAT", "RIM"}, {"2 CLAPS", "3 CLAPS", "4 CLAPS"}, {"NOISE", "CLICK", "FM"},
    {"WHITE", "CRUSH", "RING"}, {"CLOSED", "OPEN", "RIDE"}, {"BELL", "GONG", "CRASH"},
    {"SAW", "DUAL", "BRIGHT"}, {"SQUARE", "PULSE", "NARROW"}, {"IMPULSE", "TRIANGLE", "FORMANT"},
    {"STAB", "STRUM", "WIDE"}, {"LONG", "SHORT", "BYTES"}};
static const char *const P_NAME[NENG][2] = {
    {"P.ENV", "FOLD"}, {"P.ENV", "WAVE"}, {"P.ENV", "FM"}, {"P.ENV", "FOLD"}, {"P.ENV", "WAVE"}, {"FM", "MOD HZ"},
    {"SNAP", "TONE"}, {"SPREAD", "TONE"}, {"DAMP", "TONE"}, {"ATTACK", "TONE"}, {"NOISE", "SPREAD"},
    {"BELL", "BRIGHT"}, {"BRIGHT", "LASER"}, {"BRIGHT", "LASER"}, {"BRIGHT", "LASER"}, {"WAVE", "CHORD"},
    {"TIMBRE", "ATTACK"}};

/* the engine of a voice's ALGO: three each, V3 and V4 a fourth (CHORD, DIGI) */
static uint32_t engine_of(uint32_t v, const uint8_t *q)
{
    uint32_t a = q[VP_ALGO];
    if (a >= 3u && v == 2u) return A_CHORD;
    if (a >= 3u && v == 3u) return A_DIGI;
    return v * 3u + (a > 2u ? 2u : a);
}
/* CHORD: the notes above the root (semitones), P2 picks one of eight */
static const uint8_t CHORDS[8][3] = {{7, 12, 19}, {4, 7, 12}, {3, 7, 12}, {5, 7, 12}, {4, 7, 11}, {3, 7, 10}, {2, 7, 14}, {3, 6, 9}};
static const char *const CHORD_NAME[8] = {"5TH", "MAJ", "MIN", "SUS4", "MAJ7", "MIN7", "SUS2", "DIM"};

/* fold a signal of any size back into +-32767: a triangle */
static inline int32_t fold15(int32_t x)
{
    uint32_t m = (uint32_t)(x + 32768) & 131071u;
    return clip15(m < 65536u ? (int32_t)m - 32768 : 98304 - (int32_t)m);
}

static uint32_t decay_k(uint32_t d) { return DECAY_K[d > 126u ? 126u : d]; }

/* ---- the block's knob values: read once a block (32 frames) */
static void voice_params(uint32_t v)
{
    voice_t *o = &V[v];
    const uint8_t *q;
    uint32_t cut, vcf, d, lv;
    voice_eff(v);
    q = o->q;
    cut = q[VP_CUT]; vcf = q[VP_VCF] > 2u ? 0u : q[VP_VCF], d = q[VP_DRIVE], lv = q[VP_LEVEL];
    o->base16 = ((int32_t)TUNE_LO[v] + (int32_t)q[VP_TUNE] * 48 / 127) * 16;
    if (v == TRK_BASS) {                        /* the bass: its partials, and its envelope on the cutoff */
        uint32_t res = P.bv[BV_RES] * 118u / 127u;   /* (RESO 127: a Q of ~6, a squelch, never a whistle) */
        if (o->on) bass_block(q);
        cut = (uint32_t)clampi((int32_t)cut + ((BA.me * ((int32_t)P.bv[BV_M2CUT] - 64)) >> 14), 0, 127);
        if (cut != o->cut || vcf != o->vcf || res != o->res) {
            svf_set(&o->f, SVF_G[cut], res);
            o->cut = (uint8_t)cut; o->vcf = (uint8_t)vcf; o->res = (uint8_t)res;
        }
    } else if (cut != o->cut || vcf != o->vcf) {
        svf_set(&o->f, SVF_G[cut], 24u);
        o->cut = (uint8_t)cut; o->vcf = (uint8_t)vcf;
    }
    o->dg = 256 + (int32_t)(d * d * 15u * 256u / 16129u);
    o->dmix = (int32_t)(d * 4u > 127u ? 127u : d * 4u) * 258;
    o->dbias = (int32_t)d * 40;
    o->lv = (int32_t)(lv * lv * 32767u / 16129u);
    o->snd = (int32_t)q[VP_SEND] * 258;
    {                                           /* DECAY at the top: a drone, the VCA held open */
        uint32_t dr = q[VP_DECAY] >= 127u;
        if (dr && !o->drone && v == TRK_BASS && !o->on) {   /* (the bass: a note to hold) */
            o->on = 1; o->eng = (uint8_t)engine_of(v, q); o->mode = q[VP_MODE] % 3u;
            o->env = 0; o->att = ENV_ONE / 88u; o->vel = 100 * 258;
            bass_start(q, 100, 0);
            bass_block(q);
        }
        if (dr && !o->drone) { o->on = 1; o->eng = (uint8_t)engine_of(v, q); o->mode = q[VP_MODE] % 3u; if (!o->inc) o->inc = inc_n16(o->base16); }
        o->drone = (uint8_t)dr;
    }
}

/* ---- a hit */
/* vel: 0..127 (an accent 127, a plain step 100); locks: the step's knob values (0: none, as for a key or MIDI) */
static void voice_trigger(uint32_t v, uint32_t vel, const uint8_t *locks)
{
    voice_t *o = &V[v];
    const uint8_t *q;
    uint32_t i, dec, p1, p2;
    for (i = 0; i < NKNOB; i++) o->lk[i] = locks ? locks[i] : NOLOCK;
    voice_eff(v);
    q = o->q;
    dec = q[VP_DECAY]; p1 = q[VP_P1]; p2 = q[VP_P2];
    o->vel = (int32_t)(vel > 127u ? 127u : vel) * 258;
    o->mq = (voice_mute >> v & 1u) ? 32767 : 0;   /* (MUTE as SOUND: as it is now, not where it was when it ended) */
    if (v == TRK_BASS) {                        /* the bass: a new note, or a slide into one (nothing restarts) */
        int slide = BA.slide_next && o->on;
        BA.slide_next = 0;
        o->eng = (uint8_t)engine_of(v, q);
        o->mode = q[VP_MODE] % 3u;
        if (!slide) { o->dc = o->last; o->env = 0; o->t = 0; svf_reset(&o->f); }   /* in over 2 ms, the old note fading
                                                 * out (the filter's too: its state starts again) */
        o->att = ENV_ONE / 88u;                 /* (a slide: back up from where it is) */
        o->ek = decay_k(dec);
        o->on = 1;
        bass_start(q, vel, slide);             /* (its partials: at the block, voice_params) */
        hit_flash[v] = 1;
        return;
    }
    if (v == 0u) kick_hits++;
    o->dc = o->last;                            /* the old sound fades out over ~1 ms: no click */
    o->eng = (uint8_t)engine_of(v, q);
    o->mode = q[VP_MODE] % 3u;
    o->on = 1;
    o->t = 0;
    o->ph = o->ph2 = 0;
    o->env = ENV_ONE; o->att = 0;
    o->ek = decay_k(dec);
    o->penv = ENV_ONE; o->pk = DECAY_K[v < 2u ? 30 : 18];
    o->nenv = ENV_ONE; o->nk = DECAY_K[6];
    o->click = 0;
    o->hold = 0; o->holdc = 0;
    switch (o->eng) {
    case A_V1FOLD: case A_V2FOLD:
        if (o->mode == 2u) o->click = 66;       /* the pulse transient: 1.5 ms */
        break;
    case A_V1FM: case A_V2CPLX: o->nk = DECAY_K[v == 0u ? 40 : 34]; break;
    case A_SNARE:
        o->nk = DECAY_K[10 + p1 * 70u / 127u];  /* SNAP: the noise's own decay */
        o->pk = DECAY_K[8];
        if (o->mode == 2u) o->ek = decay_k(dec / 3u);   /* RIM: a short body */
        break;
    case A_CLAP:
        o->bursts = (uint8_t)(o->mode + 2u);
        o->spacing = 130u + p1 * 1000u / 127u;  /* SPREAD: 3 .. 26 ms between the claps */
        o->next_burst = o->spacing;
        o->nk = DECAY_K[5];
        svf_set(&o->bp, SVF_G[clampi(70 + (int32_t)q[VP_TUNE] / 3 + (int32_t)p2 / 6, 0, 127)], 70u);
        svf_reset(&o->bp);
        break;
    case A_STRING: {
        uint32_t n, inc = inc_n16(o->base16);
        n = inc ? 0xFFFFFFFFu / inc : KS_LEN - 1u;
        if (n < 4u) n = 4u;
        if (n > KS_LEN - 1u) n = KS_LEN - 1u;
        o->ks_n = n; o->ks_i = 0; o->ks_z = 0;
        {
            int32_t lp = 0, a = 2000 + (int32_t)p2 * 240;   /* TONE: the exciter's brightness */
            uint32_t fph = 0, finc = (uint32_t)(((uint64_t)inc * 59u) >> 4);   /* FM: 3.7x the note */
            for (i = 0; i < n; i++) {
                int32_t x;
                if (o->mode == 0u) x = noise15() * 2;
                else if (o->mode == 1u) x = i < 2u + p2 / 16u ? 30000 : 0;
                else { x = sin15(fph + (uint32_t)(sin15(fph >> 1) * (int32_t)p2 * 300)); fph += finc; }
                lp += MUL15(a, x - lp);
                ks_buf[i] = (int16_t)clip15(o->mode == 1u ? x : lp);
            }
        }
        break;
    }
    case A_NOISE:
        if (p1) { o->att = (uint32_t)(ENV_ONE / (40u + p1 * p1 * 160u / 127u)); o->env = 0; }   /* ATTACK: up to 60 ms */
        break;
    case A_METAL:
        if (o->mode == 0u) o->ek = decay_k(dec * 2u / 3u);   /* CLOSED: shorter */
        for (i = 0; i < 6u; i++) o->mph[i] = rnd();
        break;
    case A_CYM: o->nk = DECAY_K[20 + p1 / 3u]; o->ph2 = 0; break;
    case A_CHORD: for (i = 0; i < 4u; i++) o->mph[i] = 0; break;
    case A_DIGI:
        o->cinc[0] = 0x5A5Au; o->hold = 0; o->holdc = 0; o->ph = 0; o->t2 = 0;
        if (p2) { o->att = (uint32_t)(ENV_ONE / (40u + p2 * p2 * 69u / 127u)); o->env = 0; }   /* ATTACK: 1 .. ~200 ms */
        break;
    }
    if (o->drone) o->env = ENV_ONE;
    hit_flash[v] = 1;
}

/* metal: six square waves at fixed odd ratios (our own set), spread by P2 */
static const uint16_t METAL_R[6] = {256, 371, 418, 539, 612, 785};   /* Q8 */

/* one sample of a voice's source (before the filter and the drive), Q15 */
static inline int32_t voice_src(voice_t *o, uint32_t v)
{
    const uint8_t *q = o->q;
    int32_t p1 = q[VP_P1], p2 = q[VP_P2], x = 0;
    int32_t pe = (int32_t)(o->penv >> 15);      /* Q15 */
    int32_t ne = (int32_t)(o->nenv >> 15);
    uint32_t inc;
    switch (o->eng) {
    case A_V1FOLD: case A_V2FOLD:
        inc = inc_n16(o->base16 + ((pe * p1 * 6) >> 15));   /* P.ENV: up to +48 semitones (n16: 6 * 127) */
        o->ph += inc;
        x = sin15(o->ph);
        x = fold15((int32_t)(((int64_t)x * (256 + p2 * p2 * 7 / 64)) >> 8));   /* FOLD: up to ~8x into the folder */
        if (o->mode == 1u) x += MUL15(noise15() * 2, ne) * 7 / 10;
        if (o->click) { o->click--; x += (o->click & 4u) ? 22000 : -22000; }
        break;
    case A_V1WAVE: case A_V2WAVE: {
        uint32_t ph;
        inc = inc_n16(o->base16 + ((pe * p1 * 6) >> 15));
        o->ph += inc;
        ph = o->ph;
        if (o->mode == 0u) {                    /* ANALOG: sine > triangle > saw > square */
            int32_t seg = p2 * 3 / 128, fr = (p2 * 3 - seg * 127) * 258, a, b;   /* fr Q15 */
            int32_t sh[4];
            sh[0] = sin15(ph); sh[1] = tri15(ph);   /* (the saw and the square band-limited: PolyBLEP) */
            sh[2] = seg >= 1 ? saw_bl(ph, inc) : 0; sh[3] = seg >= 2 ? sqr_bl(ph, inc, 26000) : 0;
            a = sh[seg]; b = sh[seg < 3 ? seg + 1 : 3];
            x = a + MUL15(b - a, clampi(fr, 0, 32767));
        } else if (o->mode == 1u) {             /* PHASE: the sine's first half squeezed into less of the cycle */
            uint32_t d = 0x80000000u - (uint32_t)p2 * 16400000u;   /* down to ~1/40 of the cycle */
            uint32_t pp;
            if (ph < d) pp = (uint32_t)(((uint64_t)(ph >> 16) * (0x80000000u / (d >> 16))));
            else pp = 0x80000000u + (uint32_t)(((uint64_t)((ph - d) >> 16) * (0x80000000u / ((0u - d) >> 16))));
            x = sin15(pp);
        } else {                                /* STEP: the sine in 32 .. 2 steps */
            uint32_t bits = 5u - (uint32_t)p2 * 4u / 127u, mask = ~((1u << (32u - bits)) - 1u);
            x = sin15((ph & mask) + (1u << (31u - bits)));
        }
        break;
    }
    case A_V1FM: {
        static const uint8_t R[3] = {16, 32, 56};   /* Q4 */
        int32_t m;
        inc = inc_n16(o->base16 + ((pe * p1 * 6) >> 15));
        o->ph2 += (uint32_t)(((uint64_t)inc * R[o->mode]) >> 4);
        m = sin15(o->ph2);
        o->ph += inc;
        x = sin15(o->ph + (uint32_t)(int32_t)(((int64_t)m * p2 * 657 * ne) >> 15));
        break;
    }
    case A_V2CPLX: {
        int32_t m;
        uint32_t minc;
        inc = inc_n16(o->base16 + ((pe * 192) >> 15));
        minc = inc_n16(o->base16 + (p2 - 64) * 9);   /* MOD HZ: -36 .. +36 semitones from the note */
        o->ph2 += minc;
        m = o->mode == 0u ? sin15(o->ph2) : o->mode == 1u ? tri15(o->ph2) : (o->ph2 < 0x80000000u ? 32767 : -32767);
        o->ph += inc;
        x = sin15(o->ph + (uint32_t)(int32_t)(((int64_t)m * p1 * 657 * (8192 + (ne * 3 >> 2))) >> 15));
        break;
    }
    case A_SNARE: {
        static const uint8_t R[3] = {24, 21, 38};   /* the second head, Q4 */
        int32_t body, n;
        inc = inc_n16(o->base16 + ((pe * 80) >> 15));
        o->ph += inc;
        o->ph2 += (uint32_t)(((uint64_t)inc * R[o->mode]) >> 4);
        body = (sin15(o->ph) * 3 + sin15(o->ph2) * 2) / 5;
        n = noise15() * 2;
        o->lp += (n - o->lp) >> 2;              /* the noise a little brighter: what the low pass misses */
        n = n - o->lp;
        body = MUL15(body, (int32_t)(o->env >> 15));
        n = MUL15(n, ne);
        x = (body * (127 - p2) + n * (p2 + 20)) / 127;
        return clip15(x);                               /* (its own envelopes: the body's is DECAY) */
    }
    case A_CLAP: {
        int32_t n = noise15() * 2, b;
        if (o->bursts > 1u && o->t >= o->next_burst) { o->bursts--; o->next_burst += o->spacing; o->nenv = ENV_ONE; }
        b = svf_run(&o->bp, n, 1u);
        x = MUL15(b * 2, ne);
        if (o->bursts <= 1u) x += MUL15(b * 2, (int32_t)(o->env >> 15));
        return clip15(x);
    }
    case A_STRING: {
        int32_t s0 = ks_buf[o->ks_i], s1 = ks_buf[o->ks_i + 1u < o->ks_n ? o->ks_i + 1u : 0u], y;
        int32_t damp = 6000 + p1 * 210;         /* DAMP: how much of the loop's average (more: darker) */
        y = s0 + MUL15(((s0 + s1) >> 1) - s0, damp);
        y = MUL15(y, o->drone ? 32700 : 32640);
        ks_buf[o->ks_i] = (int16_t)clip15(y);
        o->ks_i = o->ks_i + 1u < o->ks_n ? o->ks_i + 1u : 0u;
        x = s0;
        break;
    }
    case A_NOISE: {
        int32_t n = noise15() * 2;
        if (o->mode == 1u) {                    /* CRUSH: held at TUNE's rate, few bits */
            o->ph += inc_n16(o->base16 + 24 * 16);
            if ((o->ph >> 31) != (uint32_t)o->holdc) { o->holdc = (int32_t)(o->ph >> 31); o->hold = n & ~0x1FFF; }
            n = o->hold;
        } else if (o->mode == 2u) {             /* RING: noise times a sine */
            o->ph += inc_n16(o->base16 + 12 * 16);
            n = MUL15(n, sin15(o->ph)) * 2;
        }
        o->lp += MUL15(n - o->lp, 3000 + p2 * 230);   /* TONE: dark .. bright */
        x = p2 > 100 ? n - (o->lp >> 2) : o->lp;
        break;
    }
    case A_METAL: {
        uint32_t i, sp = 256u + (uint32_t)p2 * 2u;
        int32_t s = 0, n;
        inc = inc_n16(o->base16 + 12 * 16);
        for (i = 0; i < 6u; i++) {
            uint32_t r = 256u + (((uint32_t)METAL_R[i] - 256u) * sp >> 8);
            uint32_t dt = (uint32_t)(((uint64_t)inc * r) >> 8);
            o->mph[i] += dt;
            s += sqr_bl(o->mph[i], dt, 5000);   /* (band-limited: PolyBLEP) */
        }
        if (o->mode == 2u) { o->ph += inc >> 1; s = s * 3 / 4 + sin15(o->ph) / 3; }   /* RIDE: a bell under it */
        n = noise15();
        s = (s * (127 - p1) + n * p1) / 127;    /* NOISE: the squares or noise */
        o->lp += (s - o->lp) >> 1;
        x = (s - o->lp) * 2;                    /* high passed */
        break;
    }
    case A_BSAW: case A_BSQR: case A_BSPEC: x = bass_src(); break;
    case A_CHORD: {                             /* four notes; WAVE: sine > triangle > saw > square */
        const uint8_t *c = CHORDS[(uint32_t)p2 * 8u / 128u];
        int32_t seg = p1 * 3 / 128, fr = clampi((p1 * 3 - seg * 127) * 258, 0, 32767), s = 0;
        uint32_t i, n = 4u;
        if ((o->t & 31u) == 0u) {               /* (the notes' increments: once a block) */
            int32_t root = o->base16 + ((pe * 48) >> 15), lo = o->mode == 2u ? -12 * 16 : 0;
            o->cinc[0] = inc_n16(root + lo);
            for (i = 0; i < 3u; i++) o->cinc[i + 1u] = inc_n16(root + (int32_t)c[i] * 16 + (o->mode == 2u && i == 2u ? 12 * 16 : 0));
        }
        if (o->mode == 1u) { n = 1u + o->t / 700u; if (n > 4u) n = 4u; }   /* STRUM: a note every 16 ms */
        for (i = 0; i < n; i++) {
            uint32_t dt = o->cinc[i] + (o->mode == 2u ? i * 40000u : 0u), ph = (o->mph[i] += dt);   /* (WIDE: a little apart) */
            int32_t a, b;                       /* (the saw and the square band-limited: PolyBLEP) */
            int32_t sh0 = seg == 0 ? sin15(ph) : seg == 1 ? tri15(ph) : saw_bl(ph, dt);
            int32_t sh1 = seg == 0 ? tri15(ph) : seg == 1 ? saw_bl(ph, dt) : sqr_bl(ph, dt, 26000);
            a = sh0; b = sh1;
            s += a + MUL15(b - a, fr);
        }
        x = s * 9 / 32;
        break;
    }
    case A_DIGI: {                              /* digital noise, clocked at the note x 8 (+12 semitones, x 4: past
                                                 * note 127, where inc_n16 stops), at most once a sample (TUNE ~98 up:
                                                 * white; faster would only fold back down) */
        inc = inc_n16(o->base16 + 12 * 16) << 2;    /* (TUNE 127: ~4.08e9, < 2^32) */
        o->ph += inc < 0x80000000u ? inc : 0x80000000u;
        if ((o->ph >> 31) != (uint32_t)o->holdc) {
            uint32_t r = o->cinc[0];
            o->holdc = (int32_t)(o->ph >> 31);
            if (o->mode == 0u) {                /* LONG: a 15-bit register; TIMBRE: 1 .. 8 of its bits */
                uint32_t bits = 1u + (uint32_t)p1 * 7u / 127u;
                r = (r >> 1) | (((r ^ (r >> 1)) & 1u) << 14);
                o->hold = (int32_t)((r & ((1u << bits) - 1u)) << (16u - bits)) - 32768 + (int32_t)(1u << (15u - bits));
            } else if (o->mode == 1u) {         /* SHORT: a register that repeats (31 .. 127 long): metallic */
                static const uint8_t TAP[4] = {1, 2, 4, 5};
                uint32_t tp = TAP[(uint32_t)p1 * 4u / 128u];
                r = ((r >> 1) | (((r ^ (r >> tp)) & 1u) << 6)) & 127u;
                if (!r) r = 0x55u;
                o->hold = (r & 1u) ? 26000 : -26000;
            } else {                            /* BYTES: a loop of 2 .. 64 random bytes, as PCM */
                uint32_t len = 2u + (uint32_t)p1 * 62u / 127u, i = (uint32_t)o->t2 % len;
                o->hold = (int32_t)(((i * 2654435761u + 0x9E37u) >> 24) & 255u) * 256 - 32768;
                o->t2++;
            }
            o->cinc[0] = r ? r : 0x5A5Au;
        }
        x = o->hold;
        break;
    }
    case A_CYM: {
        static const uint8_t R[3] = {23, 44, 60};   /* Q4: 1.44, 2.75, 3.75 */
        int32_t m, idx;
        inc = inc_n16(o->base16);
        o->ph2 += (uint32_t)(((uint64_t)inc * R[o->mode]) >> 4);
        m = sin15(o->ph2);
        idx = p2 * 40 + MUL15(p1 * 200, ne);    /* BRIGHT: a steady index; BELL: an index that dies */
        o->ph += inc;
        x = sin15(o->ph + (uint32_t)(int32_t)((int64_t)m * idx * 8));
        x = (x * 3 + noise15() * (o->mode == 2u ? 3 : 1)) / 4;
        break;
    }
    }
    return MUL15(clip15(x), (int32_t)(o->env >> 15));
}

/* render every voice into mix[] and the delay's send[] (mono, Q15 each, summed) */
/* the voices into the mix: mixr 0, mono (the tests); else each voice panned (PAN 0: as it was, full on both sides) */
static void voices_render2(int32_t *mix, int32_t *mixr, int32_t *send, uint32_t n)
{
    uint32_t v, i;
    for (i = 0; i < n && i < 32u; i++) kick_l[i] = kick_r[i] = 0;
    for (v = 0; v < NTRK; v++) {
        voice_t *o = &V[v];
        int32_t g, pan = mixr ? (int8_t)P.vp[v][VP_PAN] : 0, gl = 32767, gr = 32767;
        int32_t pk = 0;
        voice_params(v);
        if (pan > 63) pan = 63;
        if (pan < -63) pan = -63;
        if (pan > 0) gl = (63 - pan) * 520;    /* (a balance: the far side down, the near side stays) */
        else if (pan < 0) gr = (63 + pan) * 520;
        if (!o->on && !o->dc) { vpeak[v] -= vpeak[v] >> 4; continue; }
        g = MUL15(o->vel ? o->vel : 32767, o->lv);
        for (i = 0; i < n; i++) {
            int32_t x = o->on ? voice_src(o, v) : 0, y;
            /* the envelopes */
            if (o->att) {
                o->env += o->att;
                if (o->env >= ENV_ONE) { o->env = ENV_ONE; o->att = 0; }
            } else if (!o->drone) o->env = env_dec(o->env, o->ek);
            o->penv = env_dec(o->penv, o->pk);
            o->nenv = env_dec(o->nenv, o->nk);
            o->t++;
            /* the filter (LP fully open and HP fully closed are no filter), the drive */
            /* (the bass: its filter runs even fully open, as the mod envelope moves it in and out of there, and
             * its resonance saturates, as a ladder's would) */
            if (v == TRK_BASS) {
                int32_t f = soft15(svf_run(&o->f, x, o->vcf));
                if (!((o->vcf == VCF_LP && o->cut >= 127u) || (o->vcf == VCF_HP && o->cut == 0u))) x = f;
            } else if (!((o->vcf == VCF_LP && o->cut >= 127u) || (o->vcf == VCF_HP && o->cut == 0u)))
                x = svf_run(&o->f, x, o->vcf);
            if (o->dmix) {
                int32_t w = soft15((int32_t)(((int64_t)x * o->dg) >> 8) + o->dbias) - soft15(o->dbias);
                x += MUL15(w - x, o->dmix);
            }
            y = MUL15(x, g) + o->dc;
            {                                   /* MUTE as SOUND: out and in over ~3 ms */
                int32_t tg = (voice_mute >> v & 1u) ? 32767 : 0, dd = tg - o->mq;
                o->mq = dd > -128 && dd < 128 ? tg : o->mq + (dd >> 7);
                if (o->mq) y = o->mq == 32767 ? 0 : y - MUL15(y, o->mq);
            }
            o->dc -= o->dc >> 5;
            if (o->dc > -4 && o->dc < 4) o->dc = 0;
            o->last = y;
            if ((y < 0 ? -y : y) > (pk < 0 ? -pk : pk)) pk = y;
            if (!pan) { mix[i] += y; if (mixr) mixr[i] += y; }
            else { mix[i] += pan > 0 ? MUL15(y, gl) : y; mixr[i] += pan < 0 ? MUL15(y, gr) : y; }   /* (the near side exact) */
            if (v == 0u && i < 32u) { kick_l[i] = pan > 0 ? MUL15(y, gl) : y; kick_r[i] = pan < 0 ? MUL15(y, gr) : y; }
            send[i] += MUL15(y, o->snd);
        }
        {
            int32_t a = pk < 0 ? -pk : pk;
            vpeak[v] = a > vpeak[v] ? a : vpeak[v] - (vpeak[v] >> 4);
            if (a > (scope_acc[v] < 0 ? -scope_acc[v] : scope_acc[v])) scope_acc[v] = pk;
        }
        /* done when the envelope (and the string, and the clap's bursts) are spent */
        if (o->on && !o->drone && o->att == 0u && o->env < (ENV_ONE >> 12) &&
            !(o->eng == A_CLAP && o->bursts > 1u) && !(o->eng == A_SNARE && o->nenv >= (ENV_ONE >> 12))) {
            o->on = 0; o->last = 0;
        }
    }
    if (++scope_div >= 8u) {
        uint32_t w = (scope_w + 1u) % SCOPE_N;
        scope_div = 0;
        for (v = 0; v < NTRK; v++) { scope[v][w] = (int16_t)clampi(scope_acc[v], -32767, 32767); scope_acc[v] = 0; }
        scope_w = (uint8_t)w;
    }
}
static void voices_render(int32_t *mix, int32_t *send, uint32_t n) { voices_render2(mix, 0, send, n); }
