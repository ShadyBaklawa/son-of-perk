/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the sequencer, in the audio interrupt (a tick every 32 frames: 0.73 ms). Four tracks of 16 steps, each
 * with its own length (polymeter), patterns A-D (a change waits for the bar: track 1's loop), swing, MIDI clock. */

#define Q24 (1u << 24)
static volatile uint32_t tempo_inc;            /* a 16th per frame, Q24 (the main loop writes it) */
static volatile uint8_t playing, play_req, stop_req;
static volatile uint32_t ext_clk;              /* MIDI clocks since START (the main loop counts them) */
static volatile uint8_t ext_lock;              /* follow them: never ahead, catch up when behind */
static volatile uint8_t cur_pat, next_pat = 0xFF;
static volatile uint8_t ui_pos[NTRK];          /* what the screen shows */
static volatile uint32_t gstep;

static struct {
    uint32_t frac, pend_at;
    uint8_t pos[NTRK], pend;
} S;

/* ---- MIDI out of the hits: the main loop sends them */
static volatile uint8_t hitq[32];
static volatile uint32_t hitq_w, hitq_r;
static const uint8_t TRK_NOTE[NTRK] = {36, 37, 38, 39};
static void hit_out(uint32_t note) { if (hitq_w - hitq_r < 32u) { hitq[hitq_w % 32u] = (uint8_t)note; hitq_w++; } }

static int trk_live(uint32_t t)
{
    if (P.mute >> t & 1u) return 0;
    return !P.solo || (P.solo >> t & 1u);
}

/* ---- the triggers from the main loop (keys, MIDI in): track | accent << 4 */
static volatile uint8_t trigq[16];
static volatile uint32_t trigq_w, trigq_r;
static void trig_push(uint32_t t, uint32_t acc)
{
    if (trigq_w - trigq_r < 16u) { trigq[trigq_w % 16u] = (uint8_t)(t | acc << 4); trigq_w++; }
}

static void fire_steps(void)
{
    uint32_t t, pat = cur_pat & 3u;
    for (t = 0; t < NTRK; t++) {
        uint32_t st = P.step[pat][t][S.pos[t]];
        if ((st & ST_ON) && trk_live(t)) { voice_trigger(t, (st & ST_ACC) != 0u); hit_out(TRK_NOTE[t]); }
    }
}

static void seq_start(void)
{
    uint32_t t;
    S.frac = 0; S.pend = 1; S.pend_at = 0;
    for (t = 0; t < NTRK; t++) S.pos[t] = 0;
    if (next_pat < NPAT) { cur_pat = next_pat; next_pat = 0xFF; }
    gstep = 0;
    playing = 1;
}

/* every 32 frames */
static void seq_tick(uint32_t frames)
{
    uint32_t t, inc;
    while (trigq_r != trigq_w) {                /* the keys and MIDI first: they play now */
        uint32_t x = trigq[trigq_r % 16u];
        trigq_r++;
        voice_trigger(x & 3u, x >> 4 & 1u);
    }
    if (play_req) { play_req = 0; seq_start(); }
    if (stop_req) { stop_req = 0; playing = 0; }
    if (!playing) return;
    inc = tempo_inc * frames;
    if (ext_lock) {                             /* 6 clocks a 16th */
        uint32_t at = gstep * 6u + (uint32_t)(((uint64_t)S.frac * 6u) >> 24), clk = ext_clk;
        if (at >= clk + 1u) inc = 0;            /* ahead: wait for the clock */
        else if (at < clk) inc += inc * (clk - at > 4u ? 4u : clk - at) / 2u;   /* behind: catch up */
    }
    if (S.pend && S.frac >= S.pend_at) { S.pend = 0; fire_steps(); }
    S.frac += inc;
    if (S.frac >= Q24) {
        S.frac -= Q24;
        gstep++;
        for (t = 0; t < NTRK; t++) {
            uint32_t len = P.len[t] ? P.len[t] : 16u;
            S.pos[t] = (uint8_t)((S.pos[t] + 1u) % len);
        }
        if (S.pos[0] == 0u && next_pat < NPAT) {   /* a new pattern starts with track 1's loop, every track from 1 */
            cur_pat = next_pat; next_pat = 0xFF;
            for (t = 0; t < NTRK; t++) S.pos[t] = 0;
        }
        S.pend = 1;
        S.pend_at = (gstep & 1u) ? (uint32_t)P.swing * (Q24 / 200u) : 0u;   /* 100 %: half a step late */
    }
    for (t = 0; t < NTRK; t++) ui_pos[t] = S.pos[t];
}
