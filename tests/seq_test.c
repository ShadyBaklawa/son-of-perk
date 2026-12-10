/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the sequencer: ratchets, conditions, chances, clocks, directions, the chain, locks, the LFO.
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/seq_test tests/seq_test.c && build/host/seq_test */
#include <stdio.h>
#include <string.h>
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_voice.c"
#include "perk_seq.c"

static int fails;
static void check(const char *what, int ok, long got)
{
    printf("%s %s (%ld)\n", ok ? "ok  " : "FAIL", what, got);
    if (!ok) fails++;
}
static void reset(void)
{
    uint32_t t;
    memset(&P, 0, sizeof P);
    for (t = 0; t < NPAT; t++) memset(P.pat[t].lock, NOLOCK, sizeof P.pat[t].lock);
    for (t = 0; t < NTRK; t++) { P.len[t] = 16; P.clk[t] = CLK_X1; P.vp[t][VP_DECAY] = 20; P.vp[t][VP_LEVEL] = 100; P.vp[t][VP_CUT] = 127; }
    P.vp[TRK_BASS][VP_TUNE] = 33; P.vp[TRK_BASS][VP_DECAY] = 90; P.vp[TRK_BASS][VP_P1] = 60;
    P.bv[BV_PARTS] = 90; P.bv[BV_GLIDE] = 60; P.bv[BV_DISP] = P.bv[BV_SHIFT] = P.bv[BV_BAL] = 64;
    P.bv[BV_M2BRT] = P.bv[BV_M2PF] = P.bv[BV_M2CUT] = 64;
    P.bpm = 120; P.chain = 1;
    tempo_inc = 1200u * 253624u / 100000u;
    hitq_r = hitq_w;
    cur_pat = 0; next_pat = 0xFF;
    play_req = 1;
}
/* run n 16ths; count track t's hits */
static uint32_t hits[NTRK], bass_notes[16], nbass;
static uint32_t pos_log[64], npos;
static void run16(uint32_t n)
{
    int32_t mix[32], snd[32];
    uint32_t frames = n * 5513u, f, last = 0xFF;
    memset(hits, 0, sizeof hits);
    npos = 0; nbass = 0;
    for (f = 0; f < frames; f += 32u) {
        memset(mix, 0, sizeof mix); memset(snd, 0, sizeof snd);
        seq_tick(32);
        voices_render(mix, snd, 32);
        while (hitq_r != hitq_w) {
            uint32_t x = hitq[hitq_r % 32u];
            hitq_r++;
            if (x & HIT_BASS) { hits[TRK_BASS]++; if (nbass < 16u) bass_notes[nbass++] = x & 127u; }
            else hits[x - 36u]++;
        }
        if (ui_pos[1] != last && npos < 64u) { pos_log[npos++] = ui_pos[1]; last = ui_pos[1]; }
    }
}

int main(void)
{
    uint32_t s, i;
    /* every step on, one bar: 16 hits */
    reset(); for (s = 0; s < 16u; s++) P.pat[0].step[0][s] = ST_ON;
    run16(16); check("16 steps on, one bar: 16 hits", hits[0] == 16u, hits[0]);
    /* a ratchet x3 on step 1: +2 (MIDI out sends the step once, the voice hears 3: count the voice) */
    reset(); P.pat[0].step[0][0] = ST_ON; P.pat[0].xstep[0][0] = 2u;
    {
        int32_t mix[32], snd[32];
        uint32_t f, trig = 0, was = 0;
        for (f = 0; f < 5513u; f += 32u) {
            memset(mix, 0, sizeof mix); memset(snd, 0, sizeof snd);
            seq_tick(32); voices_render(mix, snd, 32);
            if (V[0].t < was) trig++;
            was = V[0].t;
        }
        check("ratchet x3: the voice struck 3 times in the step", trig == 2u, (long)trig + 1);
    }
    /* condition 1/2 on step 1: over 4 bars 2 hits; 3/4: 3 of 4 */
    reset(); P.pat[0].step[0][0] = ST_ON; P.pat[0].xstep[0][0] = C_1_2 << 3;
    P.pat[0].step[2][0] = ST_ON; P.pat[0].xstep[2][0] = C_3_4 << 3;
    run16(64); check("odds 1/2: 2 of 4 passes", hits[0] == 2u, hits[0]);
    check("odds 3/4: 3 of 4 passes", hits[2] == 3u, hits[2]);
    /* a 50 % chance: about half of 64 */
    reset(); for (s = 0; s < 16u; s++) { P.pat[0].step[0][s] = ST_ON; P.pat[0].xstep[0][s] = C_P50 << 3; }
    run16(128); check("50 %: about half of 128", hits[0] > 40u && hits[0] < 88u, hits[0]);
    /* clocks: x2 -> 32 a bar, /2 -> 8, /3 -> 5 or 6, x3 -> 48 */
    reset(); for (s = 0; s < 16u; s++) { P.pat[0].step[0][s] = P.pat[0].step[1][s] = P.pat[0].step[2][s] = P.pat[0].step[3][s] = ST_ON; }
    P.clk[0] = 7; P.clk[1] = 3; P.clk[2] = 2; P.clk[3] = 8;
    run16(16);
    check("clock x2: 32 hits a bar", hits[0] == 32u, hits[0]);
    check("clock /2: 8 hits a bar", hits[1] == 8u, hits[1]);
    check("clock /3: 5 or 6 hits a bar", hits[2] == 5u || hits[2] == 6u, hits[2]);
    check("clock x3: 48 hits a bar", hits[3] == 48u, hits[3]);
    /* directions on track 2, length 4 */
    reset(); P.len[1] = 4; P.dir[1] = DIR_REV; run16(8);
    check("REV, length 4: 3 2 1 0 3 2 1 0", npos >= 8 && pos_log[0] == 3 && pos_log[1] == 2 && pos_log[3] == 0 && pos_log[4] == 3, (long)pos_log[1]);
    reset(); P.len[1] = 4; P.dir[1] = DIR_PING; run16(8);
    check("PING, length 4: 0 1 2 3 2 1 0 1", npos >= 8 && pos_log[3] == 3 && pos_log[4] == 2 && pos_log[6] == 0 && pos_log[7] == 1, (long)pos_log[4]);
    reset(); P.len[1] = 16; P.dir[1] = DIR_RND; run16(32);
    {
        uint32_t seen = 0;
        for (i = 0; i < npos; i++) seen |= 1u << pos_log[i];
        check("RND: jumps around (at least 8 places in 2 bars)", __builtin_popcount(seen) >= 8, __builtin_popcount(seen));
    }
    /* chain A-C: A B C A, a bar each */
    reset(); P.chain = 3; P.pat[1].step[0][0] = ST_ON;   /* only B has a hit */
    run16(16); check("chain: bar 1 is A (silent)", hits[0] == 0u, hits[0]);
    run16(16); check("chain: bar 2 is B (one hit)", hits[0] == 1u, hits[0]);
    run16(32); check("chain: bars 3, 4 are C, A (silent)", hits[0] == 0u, hits[0]);
    run16(16); check("chain: bar 5 is B again", hits[0] == 1u, hits[0]);
    /* triplets: x3/2 -> 24 a bar, x3/4 -> 12 */
    reset(); for (s = 0; s < 16u; s++) { P.pat[0].step[0][s] = P.pat[0].step[1][s] = ST_ON; }
    P.clk[0] = 6; P.clk[1] = 4;
    run16(16);
    check("clock x3/2 (16th triplets): 24 hits a bar", hits[0] == 24u, hits[0]);
    check("clock x3/4 (8th triplets): 12 hits a bar", hits[1] == 12u, hits[1]);
    /* a loop from step 5, 4 long, on track 2: 4 5 6 7 4 5 6 7 */
    reset(); P.start[1] = 4; P.len[1] = 4; run16(8);
    check("START 5, LENGTH 4: steps 5..8 loop", npos >= 8 && pos_log[0] == 4 && pos_log[3] == 7 && pos_log[4] == 4, (long)pos_log[4]);
    /* 16 patterns: the chain runs on past D */
    reset(); P.chain = 16; P.pat[15].step[0][0] = ST_ON; run16(16 * 15);
    check("chain of 16: D4 not yet in 15 bars", hits[0] == 0u, hits[0]);
    run16(16); check("chain of 16: D4 plays in bar 16", hits[0] == 1u, hits[0]);
    /* glide: a lock of TUNE 100 after 20 is reached gradually */
    reset(); P.glide = 110; P.pat[0].step[0][0] = ST_ON; P.pat[0].step[0][4] = ST_ON; P.vp[0][VP_TUNE] = 20; P.pat[0].lock[0][4][VP_TUNE] = 100;
    run16(4); run16(1);
    check("GLIDE: TUNE on its way to the lock, not there at once", V[0].q[VP_TUNE] > 20u && V[0].q[VP_TUNE] < 100u, V[0].q[VP_TUNE]);
    run16(6); check("GLIDE: there after a while", V[0].q[VP_TUNE] >= 95u, V[0].q[VP_TUNE]);
    /* a lock: step 1 locks TUNE to 100, step 2 has none */
    reset(); P.pat[0].step[0][0] = P.pat[0].step[0][1] = ST_ON; P.vp[0][VP_TUNE] = 20; P.pat[0].lock[0][0][VP_TUNE] = 100;
    run16(1); check("lock: step 1 plays TUNE 100", V[0].q[VP_TUNE] == 100u, V[0].q[VP_TUNE]);
    run16(1); check("no lock: step 2 plays the voice's TUNE 20", V[0].q[VP_TUNE] == 20u, V[0].q[VP_TUNE]);
    /* the LFO on V1's CUTOFF: it moves it */
    reset(); P.vp[0][VP_CUT] = 64; P.ldep[0][VP_CUT] = 127; P.fx[FX_LLEVEL] = 127;
    P.fx[FX_LSYNC] = 1; P.fx[FX_LRATE] = 40;    /* 1/2 bar */
    {
        uint32_t lo = 255, hi = 0, k;
        int32_t mix[32], snd[32];
        play_req = 1;
        for (k = 0; k < 16u * 5513u / 32u; k++) {
            seq_tick(32); voices_render(mix, snd, 32);
            if (V[0].q[VP_CUT] < lo) lo = V[0].q[VP_CUT];
            if (V[0].q[VP_CUT] > hi) hi = V[0].q[VP_CUT];
        }
        check("LFO on CUTOFF: swings about +-64", lo <= 4u && hi >= 124u, (long)(hi - lo));
    }
    for (i = 0; i < NLS; i++) {                 /* every shape stays in range and moves */
        uint32_t k; int32_t lo = 99999, hi = -99999;
        reset(); P.fx[FX_LLEVEL] = 127; P.fx[FX_LSHAPE] = (uint8_t)i; P.fx[FX_LRATE] = 100; P.fx[FX_LSYNC] = 0;
        for (k = 0; k < 44100u / 32u; k++) { lfo_tick(32); if (lfo_now < lo) lo = lfo_now; if (lfo_now > hi) hi = lfo_now; }
        check("an LFO shape spans most of +-1", lo < -20000 && hi > 20000, (long)i);
    }
    /* the bass: a step's TUNE lock is its note; no lock: the voice's TUNE; the notes go out */
    reset(); P.pat[0].step[TRK_BASS][0] = P.pat[0].step[TRK_BASS][4] = ST_ON; P.pat[0].lock[TRK_BASS][0][VP_TUNE] = 45;
    run16(1); check("bass: step 1 plays its note (A2, 45)", BA.target == (45 << 12) && V[TRK_BASS].on, BA.target >> 12);
    check("bass: the note goes out (MIDI out)", nbass == 1u && bass_notes[0] == 45u, (long)bass_notes[0]);
    run16(4); check("bass: step 5, no lock: the voice's TUNE (A1, 33)", BA.target == (33 << 12) && nbass == 1u && bass_notes[0] == 33u, BA.target >> 12);
    /* a slide: no new envelope (the level never drops to silence), the pitch glides there */
    reset(); P.pat[0].step[TRK_BASS][0] = ST_ON; P.pat[0].step[TRK_BASS][1] = ST_ON | ST_SLIDE;
    P.pat[0].lock[TRK_BASS][0][VP_TUNE] = 33; P.pat[0].lock[TRK_BASS][1][VP_TUNE] = 45;
    {
        int32_t mix[32], snd[32];
        uint32_t f, low = ENV_ONE, mid = 0, at_slide = 0;
        for (f = 0; f < 5513u + 44100u; f += 32u) {    /* (the step, then a second of the slide) */
            seq_tick(32); voices_render(mix, snd, 32);
            if (BA.target == (45 << 12)) {
                if (!at_slide) at_slide = f;
                if (f - at_slide < 2000u && V[TRK_BASS].env < low) low = V[TRK_BASS].env;   /* (the slide's moment) */
                if (f - at_slide > 2000u && f - at_slide < 2100u) mid = (uint32_t)BA.pitch;
            }
        }
        check("slide: the level never drops (no new envelope)", at_slide && low > ENV_ONE / 8u, (long)(low >> 20));
        check("slide: 45 ms in, the pitch is on its way (between the notes)", mid > (33u << 12) && mid < (45u << 12), (long)(mid >> 8));
        check("slide: a second later, within a quarter semitone of it (GLIDE 60: ~0.2 s)", BA.pitch >= (45 << 12) - (4 << 8) && BA.pitch <= (45 << 12), BA.pitch >> 8);
    }
    /* not a slide: a new note starts from silence (its own envelope) */
    reset(); P.pat[0].step[TRK_BASS][0] = P.pat[0].step[TRK_BASS][1] = ST_ON; P.pat[0].lock[TRK_BASS][1][VP_TUNE] = 45;
    {
        int32_t mix[32], snd[32];
        uint32_t f, low = ENV_ONE;
        for (f = 0; f < 5513u + 2000u; f += 32u) {
            seq_tick(32);
            if (f > 4000u && V[TRK_BASS].env < low) low = V[TRK_BASS].env;   /* (right after the trigger, before the block) */
            voices_render(mix, snd, 32);
        }
        check("no slide: the next note starts its envelope again (from silence)", low == 0u, (long)(low >> 20));
        check("no slide: and its pitch jumps (no glide)", BA.pitch == (45 << 12), BA.pitch >> 8);
    }
    printf(fails ? "SEQ TEST FAILED (%d)\n" : "SEQ TEST PASSED\n", fails);
    return fails != 0;
}
