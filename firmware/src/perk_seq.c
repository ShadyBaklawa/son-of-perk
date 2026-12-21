/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the sequencer, in the audio interrupt (a tick every 32 frames: 0.73 ms).
 *
 *   tracks     five (the four drums and the bass), 16 steps each, each with its own loop (START, LENGTH 1..16), CLOCK (/8 /4 /3 /2 x3/4 x1 x3/2 x2
 *              x3 x4 x8 of the 16th: x3/4 and x3/2 are triplets),
 *              DIRECTION (forward, reverse, ping-pong, random) and SHUFFLE (0..15: every second step late)
 *   steps      on, accent (the bass: SLIDE, and its note is the step's TUNE lock); RATCHET 1..5 hits spread over the step; a CONDITION: odds (1/2 1/3 1/4 1/8: the first of so
 *              many passes; 2/3 3/4 4/5 7/8: all but the last) or a chance (10 25 50 90 %); up to 8 knob LOCKS
 *   GROOVE     per track: A B C (fixed level maps of the 16 steps) or RND (each hit a little softer at random)
 *   patterns   16 (A1..D4); a change waits for the bar (16 16ths), or for MASTER (1..64 16ths: then every track
 *              starts again there too); CHAIN plays the first 2..16 in turn, a bar (or MASTER) each
 *   the LFO    one for all voices: SINE RAMP TRI PULSE DDSAW SAW RANDOM, free (0.1 .. 20 Hz) or synced (1/8 bar ..
 *              8 bars, from the bar); each voice picks a knob for it and a depth */

#define Q24 (1u << 24)
static volatile uint32_t tempo_inc;            /* a 16th per frame, Q24 (the main loop writes it) */
static volatile uint32_t tempo_x10 = 1200u;     /* the tempo playing (BPM x 10: the knob's, or the MIDI clock's) */
static uint8_t opt_odds_inv;                    /* (GLO > OPTIONS) ODDS INVERSE: 1/4 plays on the 4th pass, not the 1st */
static uint8_t opt_mute_snd;                    /* (GLO > OPTIONS) MUTE SOUND: a muted track is silenced, not only its steps */
static volatile uint8_t playing, play_req, stop_req;
static volatile uint32_t ext_clk;              /* MIDI clocks since START (the main loop counts them) */
static volatile uint8_t ext_lock;              /* follow them: never ahead, catch up when behind */
static volatile uint8_t cur_pat, next_pat = 0xFF;
static volatile uint8_t ui_pos[NTRK];          /* what the screen shows */
static volatile uint32_t gstep;                /* 16ths since PLAY */

typedef struct {
    uint32_t frac, pend_at, rat_at, rat_step;   /* this track's place in its step (Q24); the ratchet's next hit */
    uint32_t n, pass;                           /* steps played; passes through the track */
    uint8_t pos, idx, pend, rat_left, rat_vel, rat_lk;   /* the step (START + idx); (rat_lk: the step the ratchet repeats) */
    uint8_t skip;                               /* live recording put a hit on the next step and played it: don't again */
    int8_t ping;                                /* ping-pong: +1 / -1 */
} trk_t;
static struct {
    uint32_t frac;                              /* the bar's 16ths (Q24) */
    uint8_t chain_pos;
    trk_t t[NTRK];
} S;

static const uint8_t CLK_NUM[NCLK] = {1, 1, 1, 1, 3, 1, 3, 2, 3, 4, 8};
static const uint8_t CLK_DEN[NCLK] = {8, 4, 3, 2, 4, 1, 2, 1, 1, 1, 1};
static const uint8_t GROOVE[3][16] = {          /* level %: our own three maps */
    {100, 72, 86, 72, 100, 72, 86, 78, 100, 72, 86, 72, 100, 72, 92, 80},
    {100, 80, 70, 90, 96, 80, 70, 90, 100, 80, 70, 90, 96, 84, 76, 94},
    {100, 64, 64, 82, 92, 64, 72, 64, 100, 64, 64, 82, 92, 70, 82, 76},
};

/* ---- MIDI out of the hits: the main loop sends them (HIT_BASS | the note: the bass's) */
#define HIT_BASS 0x100u
static volatile uint16_t hitq[32];
static volatile uint32_t hitq_w, hitq_r;
static const uint8_t TRK_NOTE[NTRK] = {36, 37, 38, 39, 0};
static void hit_out(uint32_t note) { if (hitq_w - hitq_r < 32u) { hitq[hitq_w % 32u] = (uint16_t)note; hitq_w++; } }

static int trk_live(uint32_t t)
{
    if (P.mute >> t & 1u) return 0;
    return !P.solo || (P.solo >> t & 1u);
}

/* ---- the triggers from the main loop (keys, MIDI in): track | velocity << 3 | a note << 10 (the bass: its note; a
 * drum: its TUNE + 1; 0: the knob's) */
static volatile uint32_t trigq[16];
static volatile uint32_t trigq_w, trigq_r;
static void trig_note(uint32_t t, uint32_t vel, uint32_t note)
{
    if (trigq_w - trigq_r < 16u) { trigq[trigq_w % 16u] = t | (vel & 127u) << 3 | (note & 255u) << 10; trigq_w++; }
}
static void trig_push(uint32_t t, uint32_t vel) { trig_note(t, vel, 0); }

/* ---- a step's condition: does it play on this pass? */
static int cond_ok(uint32_t c, uint32_t pass)
{
    if (opt_odds_inv && c >= C_1_2 && c <= C_7_8) {   /* ODDS INVERSE: the last of so many passes; all but the first */
        static const uint8_t N[9] = {1, 2, 3, 4, 8, 3, 4, 5, 8};
        return c <= C_1_8 ? pass % N[c] == N[c] - 1u : pass % N[c] != 0u;
    }
    switch (c) {
    case C_1_2: return pass % 2u == 0u;
    case C_1_3: return pass % 3u == 0u;
    case C_1_4: return pass % 4u == 0u;
    case C_1_8: return pass % 8u == 0u;
    case C_2_3: return pass % 3u != 2u;
    case C_3_4: return pass % 4u != 3u;
    case C_4_5: return pass % 5u != 4u;
    case C_7_8: return pass % 8u != 7u;
    case C_P10: return (rnd() >> 25) < 13u;     /* of 128 */
    case C_P25: return (rnd() >> 25) < 32u;
    case C_P50: return (rnd() >> 25) < 64u;
    case C_P90: return (rnd() >> 25) < 115u;
    }
    return 1;
}

static uint32_t step_vel(uint32_t t, uint32_t s, uint32_t st)
{
    uint32_t rv = P.pat[cur_pat % NPAT].vel[t][s];   /* (a velocity recorded from MIDI: that, an accent at least 127) */
    uint32_t vel = (st & ST_ACC) ? 127u : rv ? rv : 100u, g = P.groove[t];
    if (g >= GR_A && g <= GR_C) vel = vel * GROOVE[g - GR_A][s & 15u] / 100u;
    else if (g == GR_RND) vel = vel * (74u + (rnd() >> 27)) / 100u;   /* 74 .. 105 % */
    return vel > 127u ? 127u : vel;
}

static void fire_step(uint32_t t)
{
    trk_t *k = &S.t[t];
    uint32_t pat = cur_pat % NPAT, s = k->pos, st = P.pat[pat].step[t][s], x = P.pat[pat].xstep[t][s];
    k->rat_left = 0;
    if (!(st & ST_ON) || !trk_live(t) || !cond_ok(X_COND(x), k->pass)) return;
    k->rat_vel = (uint8_t)step_vel(t, s, st);
    k->rat_lk = (uint8_t)s;
    if (t == TRK_BASS) {                        /* the bass: a slide, and the note out */
        uint8_t n = P.pat[pat].lock[t][s][VP_TUNE];
        BA.slide_next = (uint8_t)((st & ST_SLIDE) != 0u);
        voice_trigger(t, k->rat_vel, P.pat[pat].lock[t][s]);
        hit_out(HIT_BASS | (n != NOLOCK ? n : P.vp[t][VP_TUNE]));
    } else {
        voice_trigger(t, k->rat_vel, P.pat[pat].lock[t][s]);
        hit_out(TRK_NOTE[t]);
    }
    if (X_RAT(x)) {                             /* the ratchet: the other hits spread over the step */
        k->rat_left = (uint8_t)X_RAT(x);
        k->rat_step = (Q24 - (k->pend_at < Q24 ? k->pend_at : 0u)) / (X_RAT(x) + 1u);   /* (a swung step: what is left of it) */
        k->rat_at = k->frac + k->rat_step;
    }
}

/* the next position of a track: idx walks its loop (0..LENGTH-1), the step is START + idx */
static void advance(uint32_t t)
{
    trk_t *k = &S.t[t];
    uint32_t len = P.len[t] ? P.len[t] : 16u, p = k->idx, wrap = 0;
    if (p >= len) p = 0;
    switch (P.dir[t]) {
    case DIR_REV: p = p ? p - 1u : len - 1u; wrap = p == len - 1u; break;
    case DIR_PING:                              /* 0 1 .. len-1 .. 1 0 1 ..: a pass ends back at 0 */
        if (len < 2u) p = 0;
        else if (k->ping >= 0) { if (p + 1u < len) p++; else { k->ping = -1; p--; } }
        else { if (p > 0u) p--; else { k->ping = 1; p = 1; } }
        wrap = p == 0u;
        break;
    case DIR_RND: p = (rnd() >> 16) % len; wrap = (k->n + 1u) % len == 0u; break;
    default: p = p + 1u >= len ? 0u : p + 1u; wrap = p == 0u; break;
    }
    k->n++;
    if (wrap) k->pass++;
    k->idx = (uint8_t)p;
    k->pos = (uint8_t)((P.start[t] + p) & 15u);
}

static void trk_reset(void)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++) {
        trk_t *k = &S.t[t];
        uint32_t len = P.len[t] ? P.len[t] : 16u;
        k->frac = 0; k->pend = 1; k->pend_at = 0; k->n = 0; k->ping = 1; k->rat_left = 0;
        k->idx = (uint8_t)(P.dir[t] == DIR_REV ? len - 1u : 0u);
        k->pos = (uint8_t)((P.start[t] + k->idx) & 15u);
        k->skip = 0;
    }
}

static void seq_start(void)
{
    uint32_t t;
    S.frac = 0; S.chain_pos = 0;
    if (P.chain >= 2u) cur_pat = 0;
    else if (next_pat < NPAT) { cur_pat = next_pat; next_pat = 0xFF; }
    trk_reset();
    for (t = 0; t < NTRK; t++) S.t[t].pass = 0;
    gstep = 0;
    playing = 1;
}

/* ---- the LFO, every block */
static uint32_t lfo_ph, lfo_last;
static int32_t lfo_hold;
static void lfo_tick(uint32_t frames)
{
    uint32_t ph, lvl = P.fx[FX_LLEVEL];
    int32_t x;
    if (!lvl) { lfo_now = 0; return; }
    if (P.fx[FX_LSYNC] && playing) {            /* synced: its cycle in 16ths, from PLAY */
        static const uint8_t LEN16[7] = {2, 4, 8, 16, 32, 64, 128};
        uint32_t n = LEN16[P.fx[FX_LRATE] * 7u / 128u], per = 0xFFFFFFFFu / n;
        ph = (gstep % n) * per + (uint32_t)(((uint64_t)S.frac * per) >> 24);
    } else {                                    /* free: 0.1 .. 20 Hz */
        uint32_t r = P.fx[FX_LRATE];
        lfo_ph += (9739u + r * r * 120u) * frames;   /* (2^32 / 44100 = 97391 per Hz) */
        ph = lfo_ph;
    }
    switch (P.fx[FX_LSHAPE]) {
    case LS_RAMP: x = (int32_t)(ph >> 16) - 32768; break;
    case LS_TRI: x = tri15(ph); break;
    case LS_PULSE: x = ph < 0x80000000u ? 32767 : -32767; break;
    case LS_DDSAW: {                            /* two decays a cycle, the second softer */
        uint32_t h = ph << 1;
        int32_t d = 32767 - (int32_t)(h >> 17);
        x = (int32_t)(((int64_t)d * d) >> 15) * 2 - 32767;
        if (ph >= 0x80000000u) x = (x + 32767) / 2 - 16384;
        break;
    }
    case LS_SAW: x = 32767 - (int32_t)(ph >> 16); break;
    case LS_RANDOM:
        if (ph < lfo_last) lfo_hold = (int32_t)(rnd() >> 16) - 32768;   /* a new value each cycle */
        x = lfo_hold;
        break;
    default: x = sin15(ph); break;
    }
    lfo_last = ph;
    lfo_now = clip15((x * (int32_t)lvl) / 127);
}

/* every 32 frames */
static void seq_tick(uint32_t frames)
{
    uint32_t t, inc;
    while (trigq_r != trigq_w) {                /* the keys and MIDI first: they play now */
        uint32_t x = trigq[trigq_r % 16u], n = x >> 10 & 255u;
        trigq_r++;
        if ((x & 7u) == TRK_BASS) { BA.note_in = (uint8_t)n; voice_trigger(TRK_BASS, x >> 3 & 127u, 0); }
        else if (n) {                           /* a drum at a note (MIDI MULTI): its TUNE for it */
            uint8_t lk[NKNOB];
            uint32_t i;
            for (i = 0; i < NKNOB; i++) lk[i] = NOLOCK;
            lk[VP_TUNE] = (uint8_t)(n - 1u);
            voice_trigger(x & 7u, x >> 3 & 127u, lk);
        } else voice_trigger(x & 7u, x >> 3 & 127u, 0);
    }
    if (play_req) { play_req = 0; seq_start(); }
    if (stop_req) { stop_req = 0; playing = 0; }
    {                                           /* MUTE as SOUND: the voices not heard */
        uint32_t m = 0;
        if (opt_mute_snd) for (t = 0; t < NTRK; t++) if (!trk_live(t)) m |= 1u << t;
        voice_mute = (uint8_t)m;
    }
    lfo_tick(frames);
    if (!playing) return;
    inc = tempo_inc * frames;
    if (ext_lock) {                             /* 6 clocks a 16th */
        uint32_t at = gstep * 6u + (uint32_t)(((uint64_t)S.frac * 6u) >> 24), clk = ext_clk;
        if (at >= clk + 1u) inc = 0;            /* ahead: wait for the clock */
        else if (at < clk) inc += inc * (clk - at > 4u ? 4u : clk - at) / 2u;   /* behind: catch up */
    }
    /* the tracks */
    for (t = 0; t < NTRK; t++) {
        trk_t *k = &S.t[t];
        uint32_t c = P.clk[t] < NCLK ? P.clk[t] : CLK_X1;
        if (k->pend && k->frac >= k->pend_at) { k->pend = 0; if (k->skip) k->skip = 0; else fire_step(t); }
        if (k->rat_left && k->frac >= k->rat_at) {
            uint32_t pat = cur_pat % NPAT;
            k->rat_left--;
            k->rat_at += k->rat_step;
            if (trk_live(t)) voice_trigger(t, k->rat_vel, P.pat[pat].lock[t][k->rat_lk]);
        }
        k->frac += inc * CLK_NUM[c] / CLK_DEN[c];
        if (k->frac >= Q24) {
            k->frac -= Q24;
            k->rat_left = 0;
            advance(t);
            k->pend = 1;
            k->pend_at = (k->n & 1u) ? (uint32_t)P.shuf[t] * (Q24 / 32u) : 0u;   /* 15: almost half a step late */
        }
    }
    /* the bar: patterns change here, the chain moves on */
    S.frac += inc;
    if (S.frac >= Q24) {
        S.frac -= Q24;
        gstep++;
        if (gstep % (P.mlen && P.mlen <= 64u ? P.mlen : 16u) == 0u) {   /* the bar, or MASTER */
            uint32_t np = 0xFF;
            if (P.chain >= 2u) { S.chain_pos = (uint8_t)((S.chain_pos + 1u) % (P.chain > NPAT ? NPAT : P.chain)); np = S.chain_pos; }
            else if (next_pat < NPAT) { np = next_pat; next_pat = 0xFF; }
            if (np < NPAT || (P.mlen && P.mlen <= 64u)) {   /* (MASTER: every track from its start, a new pattern or not) */
                if (np < NPAT) cur_pat = (uint8_t)np;
                trk_reset();
                for (t = 0; t < NTRK; t++) S.t[t].frac = S.frac;   /* (in step with the bar) */
            }
        }
    }
    for (t = 0; t < NTRK; t++) ui_pos[t] = S.t[t].pos;
}
