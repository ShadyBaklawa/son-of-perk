/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: a four-voice drum synthesizer for the M-VAVE FM-1, and a bass. An original work in the spirit of the big
 * hybrid drum machines: four voices with the same eight knobs, three algorithms of three modes each, a drive and a send
 * per voice, a delay, a compressor, a sequencer with ratchets, odds, clocks and knob locks; and a fifth track, BS, an
 * additive mono bass (perk_bass.c) with a note per step. No code, samples or artwork of any other instrument; every
 * sound is synthesised.
 *
 *   KEYS   white: the 16 steps of the selected track (tap: on / off; hold: accent; held, the knobs edit the step)
 *          black: F#3 V1  G#3 V2  A#3 V3  C#4 V4  D#4 BS (select; stopped: play it)
 *                 F#4 G#4 A#4 C#5 the patterns 1-4 (queued to the bar, with SEL at once; hold one and press another:
 *                 copy)  D#5 the next bank
 *   a step held: on the voice's SOUND / OUT pages the knobs lock that step's values (the bass's TUNE: its note); on SEQ,
 *          K1 RATCHET, K2 CONDITION, K3 SLIDE (the bass);
 *          + REC: the step's locks, ratchet, condition and velocity cleared
 *   PLAY   start / stop      REC  record the knobs of SOUND / OUT into the steps as they pass (SEL + REC: clear the
 *          track's locks; twice: the whole track)    HOME  the voice's first page (SEL + HOME: the next kit)   EDIT  its next page
 *   (FX, the last page: RUMBLE and PUMP, perk_rumble.c)
 *   FX     the master section and the LFO (again: the next page; SEL + FX: every effect off, again: back)
 *   SEQ    the track's length, clock, direction, shuffle, groove, rotate; tempo, chain, glide, master length
 *   GLO    GLOBAL, KITS, OPTIONS, MIDI, SYSTEM (SEL + GLO: the kit before)
 *   ALGORITHM  the voice's algorithm and mode (9; V3, V4: 12)   SELECT the page   K1..K4 the four values   PRESETS the slot
 *   SAVE   save to the slot (stopped)   SEL + SAVE  load it   ENV mute the track   LFO solo the track
 *   OCT- / OCT+  the previous / next track
 *
 * Built on Dinghy (zvenson), which is built on Felucca (Leo Kuroshita) and SLOOP (isod89): platform.c and below. */
#define APP_NAME "SON OF PERK"
#define STORE_MAGIC 0x4B524550u                 /* "PERK" */
#define CV_MAX (240u * 80u)                     /* a strip of the screen */
static void app_idle(void);
#define LCD_IDLE app_idle
#include "platform.c"
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_voice.c"
#include "perk_seq.c"
#include "perk_bit.c"
#include "perk_big.c"
#include "perk_fat.c"
#include "perk_fx.c"

#define BLK 32u
static volatile uint32_t audio_us;             /* (the device: the render's time) */
__attribute__((noinline)) static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t off, i;
    int32_t mix[BLK], mixr[BLK], snd[BLK];
#ifndef DINGHY_HOST
    uint32_t t0 = fm1_ticks(), us;
#endif
    for (off = 0; off + BLK <= n; off += BLK) {
        for (i = 0; i < BLK; i++) mix[i] = mixr[i] = snd[i] = 0;
        seq_tick(BLK);
        voices_render2(mix, mixr, snd, BLK);
        for (i = 0; i < BLK; i++) { mix[i] = MUL15(mix[i], 21000); mixr[i] = MUL15(mixr[i], 21000); snd[i] = MUL15(snd[i], 21000); }   /* four voices' headroom */
        fx_render(mix, mixr, snd, out + 2u * off, BLK);
    }
#ifndef DINGHY_HOST
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;   /* the GLOBAL page shows the worst of each second */
    if (us > audio_us) audio_us = us;
#endif
}

/* ======================================================================== kits and the project */
/* a kit (a factory preset): per voice TUNE DECAY P1 P2  CUT DRIVE SEND LEVEL  ALGO MODE VCF; the delay's time, return
 * and range; then (the presets 9-16; 0: the defaults) the feedback, the delay's modulation depth, the compressor's
 * amount, the master drive, the LFO's shape + 1, rate, and one knob per voice it moves (knob + 1, depth) */
#define NKIT 16u
#define NUKIT 8u                                /* the user kits (blobs 0-7) */
typedef struct { const char *name; uint8_t v[NDRUM][11]; uint8_t dtime, dret, drange; uint8_t dfb, ddepth, camt, mdrive, lshape, lrate; uint8_t lk[NDRUM][2]; } kit_t;
static const kit_t KITS[NKIT] = {
    {"STORM",  {{40, 52, 70, 30, 127, 40, 0, 120, 0, 1, VCF_LP}, {70, 46, 60, 80, 110, 20, 30, 104, 2, 0, VCF_LP},
                {60, 46, 60, 70, 127, 30, 20, 104, 0, 0, VCF_LP}, {64, 50, 40, 60, 40, 10, 10, 96, 1, 0, VCF_HP}}, 70, 70, 1},
    {"DUST",   {{30, 60, 50, 10, 90, 20, 0, 118, 1, 0, VCF_LP}, {50, 30, 40, 40, 80, 10, 40, 96, 1, 2, VCF_BP},
                {70, 40, 90, 90, 110, 10, 50, 98, 1, 1, VCF_BP}, {90, 36, 10, 100, 60, 0, 30, 90, 0, 1, VCF_HP}}, 90, 60, 1},
    {"IRON",   {{36, 44, 90, 90, 127, 90, 0, 110, 2, 2, VCF_LP}, {60, 34, 100, 30, 127, 80, 20, 96, 0, 2, VCF_LP},
                {56, 40, 40, 50, 120, 70, 20, 100, 0, 2, VCF_LP}, {70, 46, 70, 80, 50, 50, 10, 92, 2, 2, VCF_HP}}, 40, 50, 0},
    {"RUBBER", {{34, 66, 110, 0, 127, 10, 0, 120, 1, 1, VCF_LP}, {44, 58, 90, 64, 100, 20, 20, 104, 1, 1, VCF_LP},
                {50, 54, 60, 30, 96, 20, 20, 100, 2, 1, VCF_LP}, {58, 40, 20, 40, 70, 0, 0, 88, 0, 2, VCF_BP}}, 60, 40, 1},
    {"GLASS",  {{48, 48, 60, 60, 127, 0, 10, 112, 0, 0, VCF_LP}, {90, 70, 30, 100, 127, 0, 70, 96, 2, 0, VCF_LP},
                {80, 70, 30, 110, 127, 0, 60, 100, 2, 2, VCF_LP}, {96, 72, 100, 60, 70, 0, 50, 86, 2, 0, VCF_HP}}, 84, 80, 1},
    {"DEEP",   {{24, 80, 50, 20, 100, 30, 0, 124, 2, 0, VCF_LP}, {36, 60, 40, 50, 70, 30, 30, 100, 2, 1, VCF_LP},
                {46, 60, 80, 40, 80, 20, 40, 96, 0, 1, VCF_LP}, {60, 64, 50, 40, 40, 10, 40, 84, 1, 1, VCF_HP}}, 100, 70, 1},
    {"BROKEN", {{44, 40, 80, 70, 127, 60, 20, 116, 0, 2, VCF_LP}, {66, 30, 70, 110, 110, 40, 60, 96, 1, 2, VCF_BP},
                {64, 30, 20, 100, 127, 50, 50, 100, 1, 0, VCF_LP}, {80, 30, 0, 120, 80, 30, 40, 92, 0, 1, VCF_HP}}, 30, 80, 0},
    {"DRONE",  {{30, 60, 20, 40, 90, 50, 0, 110, 1, 0, VCF_LP}, {40, 127, 30, 50, 60, 60, 60, 70, 2, 1, VCF_LP},
                {60, 70, 60, 60, 110, 20, 40, 96, 0, 1, VCF_LP}, {70, 60, 30, 70, 60, 10, 40, 88, 1, 2, VCF_HP}}, 110, 80, 1},
    {"TOXIC",  {{38, 50, 100, 60, 127, 70, 0, 118, 2, 1, VCF_LP}, {72, 40, 110, 90, 100, 60, 40, 96, 2, 2, VCF_BP},
                {58, 36, 70, 80, 120, 50, 30, 100, 0, 2, VCF_LP}, {84, 30, 30, 110, 70, 40, 30, 90, 1, 0, VCF_HP}}, 44, 60, 1,
                70, 30, 90, 40, LS_RANDOM + 1, 70, {{0, 0}, {4, 100}, {0, 0}, {8, 40}}},
    {"RUST",   {{32, 56, 60, 80, 110, 90, 0, 116, 0, 2, VCF_LP}, {54, 44, 80, 60, 90, 100, 20, 94, 0, 1, VCF_LP},
                {62, 38, 50, 60, 110, 90, 20, 98, 0, 1, VCF_LP}, {66, 44, 60, 50, 60, 80, 20, 88, 1, 1, VCF_HP}}, 36, 50, 0,
                40, 10, 100, 70, LS_TRI + 1, 50, {{0, 0}, {0, 0}, {0, 0}, {3, 90}}},
    {"SIGNAL", {{50, 52, 40, 100, 127, 30, 10, 120, 2, 0, VCF_LP}, {100, 36, 70, 120, 127, 10, 60, 92, 2, 0, VCF_HP},
                {96, 50, 40, 90, 127, 0, 50, 96, 2, 0, VCF_BP}, {110, 30, 90, 30, 90, 10, 40, 92, 1, 2, VCF_HP}}, 62, 70, 1,
                60, 40, 100, 20, LS_RAMP + 1, 90, {{0, 0}, {1, 90}, {4, 40}, {0, 0}}},
    {"MOTOR",  {{30, 46, 90, 40, 127, 50, 0, 120, 1, 2, VCF_LP}, {46, 40, 60, 70, 100, 50, 20, 100, 1, 2, VCF_LP},
                {54, 34, 30, 60, 127, 40, 10, 100, 0, 0, VCF_LP}, {74, 24, 20, 70, 80, 20, 10, 92, 1, 0, VCF_HP}}, 50, 40, 0,
                50, 20, 110, 50, LS_PULSE + 1, 64, {{0, 0}, {5, 100}, {0, 0}, {2, 30}}},
    {"HOLLOW", {{26, 70, 40, 30, 90, 10, 10, 122, 0, 0, VCF_LP}, {40, 66, 50, 40, 80, 0, 70, 96, 0, 0, VCF_BP},
                {72, 74, 50, 70, 90, 0, 70, 96, 2, 1, VCF_LP}, {86, 70, 80, 40, 50, 0, 60, 84, 2, 1, VCF_HP}}, 96, 90, 1,
                80, 50, 40, 0, LS_SINE + 1, 30, {{0, 0}, {4, 30}, {3, 90}, {0, 0}}},
    {"ACID",   {{40, 44, 110, 40, 127, 60, 0, 118, 0, 1, VCF_LP}, {58, 50, 80, 100, 70, 80, 40, 100, 1, 0, VCF_LP},
                {60, 40, 60, 60, 127, 30, 30, 98, 1, 0, VCF_BP}, {78, 30, 40, 90, 80, 20, 20, 90, 0, 0, VCF_HP}}, 54, 60, 1,
                66, 20, 80, 30, LS_TRI + 1, 80, {{0, 0}, {4, 110}, {0, 0}, {0, 0}}},
    {"VOID",   {{20, 90, 30, 20, 80, 40, 20, 124, 1, 0, VCF_LP}, {30, 127, 20, 30, 50, 20, 40, 40, 1, 0, VCF_LP},
                {40, 80, 90, 30, 60, 10, 80, 92, 2, 2, VCF_LP}, {50, 90, 40, 20, 40, 10, 80, 80, 2, 1, VCF_BP}}, 120, 64, 1,
                45, 60, 30, 0, LS_SINE + 1, 20, {{0, 0}, {4, 100}, {1, 80}, {4, 30}}},
    {"FURNACE", {{34, 48, 100, 110, 127, 90, 0, 112, 0, 1, VCF_LP}, {62, 40, 90, 100, 120, 80, 20, 92, 0, 2, VCF_LP},
                {60, 40, 70, 100, 127, 80, 20, 96, 0, 0, VCF_LP}, {70, 34, 80, 100, 90, 70, 20, 86, 0, 1, VCF_BP}}, 40, 50, 0,
                30, 0, 90, 45, LS_DDSAW + 1, 60, {{0, 0}, {0, 0}, {0, 0}, {5, 100}}},
};
/* the bass's sounds (SEL + HOME with BS selected): its voice (DECAY BRIGHT LASER, CUTOFF DRIVE SEND LEVEL, ALGO MODE
 * VCF; the note stays) and all its own settings (BV_ order) */
typedef struct { const char *name; uint8_t v[10]; uint8_t b[NBV]; } bpre_t;
#define NBPRE 8u
static const bpre_t BPRE[NBPRE] = {
    {"LASER",   {70, 50, 20, 110, 30, 0, 104, 0, 0, VCF_LP}, {100, 0, 64, 30,  110, 40, 80, 0,  0, 64, 64, PH_RESET,  0, 45, 104, 114,  40, 74, 64, 30}},
    {"ACID",    {60, 40, 0, 60, 60, 10, 100, 0, 0, VCF_LP},  {90, 0, 64, 20,  0, 30, 40, 0,  0, 64, 64, PH_RESET,  0, 35, 124, 64,  30, 104, 100, 100}},
    {"SUB",     {90, 30, 0, 127, 10, 0, 110, 2, 1, VCF_LP},  {60, 0, 64, 90,  0, 30, 40, 0,  0, 64, 64, PH_RESET,  0, 30, 84, 64,  40, 64, 40, 20}},
    {"FORMANT", {80, 70, 40, 120, 20, 20, 100, 2, 2, VCF_LP}, {110, 40, 64, 20,  90, 20, 60, 1,  0, 64, 64, PH_FREE,  10, 60, 84, 94,  40, 64, 64, 30}},
    {"METAL",   {60, 80, 60, 127, 30, 30, 96, 1, 0, VCF_LP},  {120, 10, 90, 0,  60, 50, 50, 0,  2, 84, 64, PH_RESET,  0, 40, 94, 84,  40, 64, 64, 20}},
    {"ZAP",     {40, 90, 0, 127, 20, 20, 100, 2, 0, VCF_LP},  {127, 0, 64, 40,  127, 100, 127, 0,  0, 64, 64, PH_RESET,  0, 25, 84, 127,  20, 64, 80, 10}},
    {"DRONE",   {127, 60, 64, 90, 20, 40, 92, 0, 1, VCF_LP}, {110, 60, 70, 30,  80, 20, 40, 1,  0, 64, 64, PH_RANDOM,  0, 60, 64, 64,  60, 64, 64, 40}},
    {"GROWL",   {70, 60, 50, 100, 80, 0, 100, 1, 1, VCF_LP}, {100, 30, 64, 30,  90, 50, 60, 0,  1, 72, 40, PH_RESET,  0, 40, 114, 34,  40, 84, 80, 60}},
};
static uint8_t bpre_cur = NBPRE - 1u;           /* (the first SEL + HOME: LASER) */
static void bass_preset(uint32_t i)
{
    const bpre_t *b = &BPRE[i % NBPRE];
    uint32_t k;
    for (k = 0; k < 10u; k++) P.vp[TRK_BASS][1u + k] = b->v[k];
    for (k = 0; k < NBV; k++) P.bv[k] = b->b[k];
    for (k = 0; k < NKNOB; k++) P.ldep[TRK_BASS][k] = LDEP_0;
}

static uint8_t kit_cur, kit_prev_vp[NDRUM][NVP], kit_prev_ok;   /* (the kits are the drums': the bass stays) */
static uint8_t rnd_prev_ok;                     /* 1: SEL + GLO swaps back a RANDOM ALL (the last thing done) */

static void kit_apply(project_t *p, uint32_t k)
{
    const kit_t *K = &KITS[k % NKIT];
    uint32_t t, i;
    for (t = 0; t < NDRUM; t++) {
        for (i = 0; i < 11u; i++) p->vp[t][i] = K->v[t][i];
        for (i = 0; i < NKNOB; i++) p->ldep[t][i] = LDEP_0;
    }
    p->fx[FX_DTIME] = K->dtime; p->fx[FX_DRET] = K->dret; p->fx[FX_DRANGE] = K->drange;
    if (K->lshape) {                            /* a full preset: the master section and the LFO too */
        p->fx[FX_DFB] = K->dfb; p->fx[FX_DDEPTH] = K->ddepth; p->fx[FX_CAMT] = K->camt; p->fx[FX_MDRIVE] = K->mdrive;
        p->fx[FX_LSHAPE] = (uint8_t)(K->lshape - 1u); p->fx[FX_LRATE] = K->lrate; p->fx[FX_LSYNC] = 1; p->fx[FX_LLEVEL] = 100;
        for (t = 0; t < NDRUM; t++) if (K->lk[t][0]) p->ldep[t][K->lk[t][0] - 1u] = K->lk[t][1];
    }
}

/* the bass's own settings, and its voice, as a new project has them */
static void bass_default(project_t *p)
{
    static const uint8_t BV0[NBV] = {90, 0, 64, 40,  90, 30, 40, 0,  0, 64, 64, PH_RESET,  0, 50, 104, 94,  40, 84, 64, 50};
    static const uint8_t VP0[11] = {33, 60, 60, 30, 90, 30, 0, 104, 0, 0, VCF_LP};
    uint32_t i;
    for (i = 0; i < NBV; i++) p->bv[i] = BV0[i];
    for (i = 0; i < NVP; i++) p->vp[TRK_BASS][i] = i < 11u ? VP0[i] : 0u;
    for (i = 0; i < NKNOB; i++) p->ldep[TRK_BASS][i] = LDEP_0;
    p->len[TRK_BASS] = 16; p->clk[TRK_BASS] = CLK_X1;
}
/* a project saved before the bass (four tracks): the same, and the bass silent (no steps) */
static void proj_from4(project_t *d, const project4_t *s, int has_bit)
{
    uint32_t a, t;
    for (a = 0; a < sizeof *d; a++) ((uint8_t *)d)[a] = 0;
    for (a = 0; a < NPAT; a++) {
        memset(d->pat[a].lock, NOLOCK, sizeof d->pat[a].lock);
        for (t = 0; t < NTRK4; t++) {
            memcpy(d->pat[a].step[t], s->pat[a].step[t], NSTEP);
            memcpy(d->pat[a].xstep[t], s->pat[a].xstep[t], NSTEP);
            memcpy(d->pat[a].lock[t], s->pat[a].lock[t], sizeof s->pat[a].lock[t]);
        }
    }
    memcpy(d->start, s->start, NTRK4); memcpy(d->len, s->len, NTRK4); memcpy(d->clk, s->clk, NTRK4);
    memcpy(d->dir, s->dir, NTRK4); memcpy(d->shuf, s->shuf, NTRK4); memcpy(d->groove, s->groove, NTRK4);
    d->bpm = s->bpm; d->chain = s->chain; d->glide = s->glide;
    d->mute = s->mute; d->solo = s->solo;
    memcpy(d->vp, s->vp, sizeof s->vp); memcpy(d->ldep, s->ldep, sizeof s->ldep);
    memcpy(d->fx, s->fx, NFX);
    if (has_bit) memcpy(d->bx, s->bx, NBX); else bx_default(d->bx);
    bass_default(d);
    RUM_SET(d);
    d->magic = PROJ_MAGIC;
}

static void proj_default(project_t *p, uint32_t slot)
{
    /* the demo (A1..A4): four to the floor, broken, rolling, sparse. x on, X accent; r a ratchet x3, h every other pass */
    static const char *const PAT[4][NDRUM] = {
        {"X...x...X...x...", "..x...x...x..x.x", "....X.......X...", "x.x.X.x.x.x.X.xx"},
        {"X.....x...X..x..", "...x.....x....x.", "....X..x....X...", "xxXxxxXxxxXxxxXx"},
        {"X...x...X...x.x.", "x..x..x..h..x..x", "....X...x...X..r", "..X...X...X...X."},
        {"X.........x.....", "........x.......", "........X.......", "x...x...x...x..."},
    };
    /* the bass's line in each: x on, X accent, s slide, S accent + slide; its notes (MIDI) */
    static const char *const BPAT[4] = {"..x...x...x...xs", "x..x..x...X..x..", "xxsxXxsxxXxsxxXs", "X.......x......."};
    static const uint8_t BNOTE[4][16] = {
        {0, 0, 33, 0, 0, 0, 33, 0, 0, 0, 33, 0, 0, 0, 45, 43},
        {33, 0, 0, 36, 0, 0, 31, 0, 0, 0, 33, 0, 0, 40, 0, 0},
        {33, 33, 45, 33, 36, 33, 43, 33, 33, 45, 33, 40, 33, 33, 48, 45},
        {28, 0, 0, 0, 0, 0, 0, 0, 31, 0, 0, 0, 0, 0, 0, 0},
    };
    static const uint8_t FX0[NFX] = {70, 50, 1, 0,  20, 10, 70, 0,  80, 50, 60, 30,  0, 110, 0, 0,  LS_SINE, 64, 1, 0};
    uint32_t a, t, s;
    for (a = 0; a < sizeof *p; a++) ((uint8_t *)p)[a] = 0;
    for (a = 0; a < NPAT; a++) memset(p->pat[a].lock, NOLOCK, sizeof p->pat[a].lock);
    for (a = 0; a < 4u; a++)
        for (s = 0; s < NSTEP; s++) {
            char c = BPAT[a][s];
            if (c == '.') continue;
            p->pat[a].step[TRK_BASS][s] = (uint8_t)(ST_ON | (c == 'X' || c == 'S' ? ST_ACC : 0u) | (c == 's' || c == 'S' ? ST_SLIDE : 0u));
            p->pat[a].lock[TRK_BASS][s][VP_TUNE] = BNOTE[a][s];
        }
    for (a = 0; a < 4u; a++)
        for (t = 0; t < NDRUM; t++)
            for (s = 0; s < NSTEP; s++) {
                char c = PAT[a][t][s];
                p->pat[a].step[t][s] = (uint8_t)(c == 'x' || c == 'r' || c == 'h' ? ST_ON : c == 'X' ? (ST_ON | ST_ACC) : 0u);
                p->pat[a].xstep[t][s] = (uint8_t)(c == 'r' ? 2u : c == 'h' ? (C_1_2 << 3) : 0u);
            }
    for (t = 0; t < NTRK; t++) { p->len[t] = 16; p->clk[t] = CLK_X1; }
    for (a = 0; a < NFX; a++) p->fx[a] = FX0[a];
    kit_apply(p, slot);
    bass_default(p);
    p->bpm = 128;
    p->chain = 1;
    bx_default(p->bx);
    RUM_SET(p);
    p->magic = PROJ_MAGIC;
}

/* the settings (not the project's): the slot, MIDI; then (0.8) the options of GLO > OPTIONS and MIDI. Saved before
 * 0.8: the first 8 bytes (the options load as 0) */
static struct {
    uint8_t slot, ch, out, sync;
    uint32_t magic;
    uint8_t odds_inv, mute_snd, vel_rec, clk_always;   /* OPTIONS: ODDS, MUTE, VELO, CLOCK */
    uint8_t multi, cc_off, thru, cc_out;        /* MIDI: MODE (SINGLE / MULTI), CC IN (0: on), THRU, CC OUT */
    uint8_t boost, pad1, pad2, pad3;            /* (0.9) SYSTEM: OUTPUT (NORMAL / +6 dB) */
} set;
#define SET_SIZE_V07 8u
#define SET_SIZE_V08 16u
#define SET_MAGIC 0x5053u

/* ======================================================================== the parameters on the screen */
enum { F_NUM, F_DECAY, F_HZ, F_LIST, F_PCT, F_PLAIN, F_OMNI, F_DTIME, F_RAT, F_LRATE, F_BIP, F_CHAIN, F_STEP, F_KIT,
       F_BITS, F_SHIFT, F_SEMI, F_NOTE, F_SPEED, F_HZ0, F_HZ127, F_PARTS, F_MASK, F_CYC, F_BIP64, F_BPM, F_MLEN, F_ROT, F_CHORD, F_PAN };
typedef struct { uint8_t *p; const char *name; int32_t min, max; uint8_t fmt; const char *const *list; } pval_t;

static const char *const TRK_NAME[NTRK] = {"V1", "V2", "V3", "V4", "BS"};

static const char *const L_VCF[] = {"LP", "BP", "HP"};
static const char *const L_ALGO_N[] = {"1", "2", "3", "4"};
static const char *const L_RANGE[] = {"SHORT", "LONG", "PING"};
static const char *const L_TONE[] = {"DARK", "BRIGHT", "VINTAGE"};
static const char *const L_DSYNC[NDSYNC] = {"OFF", "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4",
                                            "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D"};
static const char *const L_ODDS[] = {"NORMAL", "INVERSE"};
static const char *const L_MUTE[] = {"TRIGS", "SOUND"};
static const char *const L_VELO[] = {"OFF", "REC"};
static const char *const L_CLKOUT[] = {"PLAYING", "ALWAYS"};
static const char *const L_MMODE[] = {"SINGLE", "MULTI"};
static const char *const L_NOYES[] = {"NO", "YES"};
static const char *const L_ONOFF[] = {"ON", "OFF"};
static const char *const L_BOOST[] = {"NORMAL", "+6 dB"};
static const char *const L_OUT[] = {"OFF", "NOTES", "CLOCK", "BOTH"};
static const char *const L_SYNC[] = {"INT", "MIDI"};
static const char *const L_CLK[NCLK] = {"/8", "/4", "/3", "/2", "x3/4", "x1", "x3/2", "x2", "x3", "x4", "x8"};
static const char *const L_DIR[] = {"FWD", "REV", "PING", "RND"};
static const char *const L_GROOVE[] = {"OFF", "A", "B", "C", "RND"};
static const char *const L_COND[NCOND] = {"ALWAYS", "1/2", "1/3", "1/4", "1/8", "2/3", "3/4", "4/5", "7/8", "10%", "25%", "50%", "90%"};
static const char *const L_LSHAPE[NLS] = {"SINE", "RAMP", "TRI", "PULSE", "DDSAW", "SAW", "RANDOM"};
static const char *const L_KNOB[NKNOB] = {"TUNE", "DECAY", "P1", "P2", "CUTOFF", "DRIVE", "SEND", "LEVEL"};
static const char *const L_LSYNC[] = {"FREE", "SYNC"};
static const char *const L_OFFON[] = {"OFF", "ON"};
static const char *const L_LINLOG[] = {"LIN", "LOG"};
static const char *const L_PHASE[] = {"RESET", "FREE", "RANDOM"};
static const char *const L_BMOD[NBM] = {"OFF", "RATE", "SHIFT", "SPREAD", "THRESH", "PRE LP", "POST LP", "MIX", "ACTIVE"};
#define NFXPG 13u                               /* DLY MOD COMP MST LFO FAT RUMBLE, then BIT BITX CLIP FILT STUT BMOD: */
#define PG_FAT 5u                               /* (in the order the two tab rows show them, view_signal) */
#define PG_RUM 6u
#define PG_BIT 7u
static const char *const L_LLEN[7] = {"1/8 BAR", "1/4 BAR", "1/2 BAR", "1 BAR", "2 BARS", "4 BARS", "8 BARS"};

static uint8_t sel_trk, edit_pat, section, page[4], rec_on, rec_before, lfo_tgt, kit_sel, bank;
static int8_t held_step = -1;                   /* a white key held: the knobs edit that step */
enum { SEC_VOICE, SEC_FX, SEC_SEQ, SEC_GLO };
static const uint8_t NPAGES[4] = {4, NFXPG, 3, 5};
enum { GP_GLOBAL, GP_KITS, GP_OPT, GP_MIDI, GP_SYS };   /* the GLO pages */
static const char *const GLO_PG[5] = {"GLOBAL", "KITS", "OPTIONS", "MIDI", "SYSTEM"};
static uint8_t sys_reset, rot_show;              /* SYSTEM: RESET (NO / YES, then SAVE); FEEL: ROTATE (a counter to show) */
#define NBPG 9u                                 /* the bass: the four pages of every voice, and five of its own */
static const char *const VOICE_PG[NBPG] = {"SOUND", "OUT", "SWITCH", "LFO", "PART", "SPECT", "GROUP", "MOD", "GLIDE"};
static uint32_t cpu_pct;
static uint8_t step_tmp;                        /* (the held step's lock as the knob found it: NOLOCK, none) */

static pval_t pv(uint8_t *p, const char *name, int32_t min, int32_t max, uint8_t fmt, const char *const *list)
{
    pval_t v;
    v.p = p; v.name = name; v.min = min; v.max = max; v.fmt = fmt; v.list = list;
    return v;
}
static uint32_t npages(uint32_t sec) { return sec == SEC_VOICE && sel_trk == TRK_BASS ? NBPG : NPAGES[sec]; }
static uint32_t vpage(void) { return page[SEC_VOICE] % npages(SEC_VOICE); }   /* the voice's page (0..3; the bass 0..8) */
static int voice_knob_page(void) { return section == SEC_VOICE && vpage() <= 1u; }
static uint32_t knob_vp(uint32_t k) { return vpage() == 0u ? k : 4u + k; }   /* (voice_knob_page) */

static pval_t knob(uint32_t k)
{
    uint8_t *q = P.vp[sel_trk];
    uint32_t e = engine_of(sel_trk, q);
    switch (section) {
    case SEC_VOICE:
        if (sel_trk == TRK_BASS && vpage() >= 4u) {   /* the bass's own pages */
            static const uint8_t I[5][4] = {{BV_PARTS, BV_BEAT, BV_DISP, BV_SUB}, {BV_PFAMT, BV_PFCYC, BV_PFPEAK, BV_PFLOG},
                                            {BV_MASK, BV_SHIFT, BV_BAL, BV_PHASE}, {BV_MATK, BV_MDEC, BV_M2BRT, BV_M2PF},
                                            {BV_GLIDE, BV_M2CUT, BV_ACC, BV_RES}};
            static const char *const N[5][4] = {{"PARTS", "BEAT", "DISP", "SUB"}, {"AMOUNT", "CYCLES", "PEAK", "MODE"},
                                                {"MASK", "SHIFT", "BAL", "PHASE"}, {"ATTACK", "DECAY", ">BRITE", ">LASER"},
                                                {"GLIDE", ">CUT", "ACCENT", "RESO"}};
            uint32_t g = vpage() - 4u, i = I[g][k];
            uint8_t *x = &P.bv[i];
            if (i == BV_PARTS) return pv(x, N[g][k], 0, 127, F_PARTS, 0);
            if (i == BV_PFLOG) return pv(x, N[g][k], 0, 1, F_LIST, L_LINLOG);
            if (i == BV_PHASE) return pv(x, N[g][k], 0, 2, F_LIST, L_PHASE);
            if (i == BV_MASK) return pv(x, N[g][k], 0, 7, F_MASK, 0);
            if (i == BV_PFCYC) return pv(x, N[g][k], 0, 127, F_CYC, 0);
            if (i == BV_MDEC) return pv(x, N[g][k], 0, 127, F_DECAY, 0);
            if (i == BV_DISP || i == BV_SHIFT || i == BV_M2BRT || i == BV_M2PF || i == BV_M2CUT) {
                if (!*x) *x = 64;
                return pv(x, N[g][k], 1, 127, F_BIP64, 0);
            }
            return pv(x, N[g][k], 0, 127, F_NUM, 0);
        }
        switch (vpage() % 4u) {
        case 0: {
            const char *n = k == 0 ? "TUNE" : k == 1 ? "DECAY" : P_NAME[e][k - 2u];
            if (k == 0 && sel_trk == TRK_BASS) return pv(&q[0], "NOTE", 24, 72, F_NOTE, 0);   /* (a step's: its note) */
            return pv(&q[k], n, 0, 127, k == 1 ? F_DECAY : e == A_CHORD && k == 3 ? F_CHORD : F_NUM, 0);
        }
        case 1: {
            static const char *const N[4] = {"CUTOFF", "DRIVE", "SEND", "LEVEL"};
            return pv(&q[4u + k], N[k], 0, 127, k == 0 ? F_HZ : F_NUM, 0);
        }
        case 2:
            if (k == 0) return pv(&q[VP_ALGO], "ALGO", 0, (int32_t)NALGO(sel_trk < NDRUM ? sel_trk : 0u) - 1, F_LIST, L_ALGO_N);
            if (k == 1) return pv(&q[VP_MODE], "MODE", 0, 2, F_LIST, L_ALGO_N);
            if (k == 2) return pv(&q[VP_VCF], "VCF", 0, 2, F_LIST, L_VCF);
            if (sel_trk == TRK_BASS) return pv(&P.bv[BV_RES], "RESO", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        default:
            if (k == 0) return pv(&lfo_tgt, "LFO>", 0, NKNOB - 1, F_LIST, L_KNOB);
            if (k == 1) { if (!P.ldep[sel_trk][lfo_tgt]) P.ldep[sel_trk][lfo_tgt] = LDEP_0; return pv(&P.ldep[sel_trk][lfo_tgt], "DEPTH", 1, 127, F_BIP, 0); }
            if (k == 2) return pv(&q[VP_PAN], "PAN", -63, 63, F_PAN, 0);   /* (signed: 0 the middle) */
            return pv(0, "", 0, 0, F_NUM, 0);
        }
    case SEC_FX:
        switch (page[SEC_FX] % NFXPG) {
        case 0:
            if (k == 0) return pv(&P.fx[FX_DTIME], "TIME", 0, 127, F_DTIME, 0);
            if (k == 1) return pv(&P.fx[FX_DFB], "FDBK", 0, 127, F_PCT, 0);
            if (k == 2) return pv(&P.fx[FX_DRANGE], "RANGE", 0, 2, F_LIST, L_RANGE);
            return pv(&P.fx[FX_DTONE], "TONE", 0, 2, F_LIST, L_TONE);
        case 1:
            if (k == 0) return pv(&P.fx[FX_DRATE], "RATE", 0, 127, F_NUM, 0);
            if (k == 1) return pv(&P.fx[FX_DDEPTH], "DEPTH", 0, 127, F_NUM, 0);
            if (k == 2) return pv(&P.fx[FX_DRET], "LEVEL", 0, 127, F_NUM, 0);
            return pv(&P.fx[FX_DSYNC], "SYNC", 0, NDSYNC - 1, F_LIST, L_DSYNC);
        case 2: {
            static const uint8_t I[4] = {FX_CTHR, FX_CAMT, FX_CREL, FX_CGAIN};
            static const char *const N[4] = {"THRESH", "AMOUNT", "RELEAS", "GAIN"};
            return pv(&P.fx[I[k]], N[k], 0, 127, F_NUM, 0);
        }
        case 3:
            if (k == 0) return pv(&P.fx[FX_MDRIVE], "DRIVE", 0, 127, F_NUM, 0);
            if (k == 1) return pv(&P.fx[FX_VOL], "VOLUME", 0, 127, F_NUM, 0);
            if (k == 2) return pv(&P.fx[FX_BIG], "BIGGER", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        case 4:
            if (k == 0) return pv(&P.fx[FX_LSHAPE], "SHAPE", 0, NLS - 1, F_LIST, L_LSHAPE);
            if (k == 1) return pv(&P.fx[FX_LRATE], "RATE", 0, 127, F_LRATE, 0);
            if (k == 2) return pv(&P.fx[FX_LSYNC], "SYNC", 0, 1, F_LIST, L_LSYNC);
            return pv(&P.fx[FX_LLEVEL], "LEVEL", 0, 127, F_NUM, 0);
        case PG_BIT:                            /* BIT (the white keys: 1-8 ACTIVE, 9-16 INVERT) */
            if (k == 0) return pv(&P.bx[BX_ACT], "ACTIVE", 0, 255, F_BITS, 0);
            if (k == 1) return pv(&P.bx[BX_INV], "INVERT", 0, 255, F_BITS, 0);
            if (k == 2) return pv(&P.bx[BX_SHIFT], "SHIFT", 0, 14, F_SHIFT, 0);
            return pv(&P.bx[BX_MIX], "MIX", 0, 127, F_PCT, 0);
        case PG_BIT + 1u:
            if (k == 0) return pv(&P.bx[BX_SWAP], "SWAP", 0, 1, F_LIST, L_OFFON);
            if (k == 1) return pv(&P.bx[BX_ERR], "ERROR", 0, 1, F_LIST, L_OFFON);
            if (k == 2) return pv(&P.bx[BX_SPREAD], "SPREAD", 0, 15, F_PLAIN, 0);
            return pv(&P.bx[BX_SR], "RATE", 0, 96, F_SEMI, 0);
        case PG_BIT + 2u:
            if (k == 0) return pv(&P.bx[BX_THR], "THRESH", 1, 127, F_PCT, 0);
            if (k == 1) return pv(&P.bx[BX_CLIP], "CLIPPD", 0, 127, F_SPEED, 0);
            if (k == 2) return pv(&P.bx[BX_PLUS], "++", 0, 127, F_SPEED, 0);
            return pv(&P.bx[BX_RES], "RES", 0, 127, F_NUM, 0);
        case PG_BIT + 3u: {
            static const uint8_t I[4] = {BX_PHP, BX_PLP, BX_POLP, BX_POHP};
            static const char *const N[4] = {"PRE HP", "PRE LP", "POSTLP", "POSTHP"};
            return pv(&P.bx[I[k]], N[k], 0, 127, (k == 0u || k == 3u) ? F_HZ0 : F_HZ127, 0);
        }
        case PG_BIT + 4u:
            if (k == 0) return pv(&P.bx[BX_HOLD], "HOLD", 0, 1, F_LIST, L_OFFON);
            if (k == 1) return pv(&P.bx[BX_SIZE], "SIZE", 24, 96, F_NOTE, 0);
            if (k == 2) return pv(&P.bx[BX_SPEED], "SPEED", 0, 127, F_SPEED, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        case PG_FAT:
            if (k == 0) return pv(&P.fx[FX_FAT], "FAT", 0, 127, F_NUM, 0);
            if (k == 1) return pv(&P.fcol, "COLOR", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        case PG_RUM: {
            static const char *const N[NRM] = {"RUMBLE", "LENGTH", "TONE", "PUMP"};
            return pv(&P.rum[k], N[k], 0, 127, F_NUM, 0);
        }
        default:
            if (k == 0) return pv(&P.bx[BX_LDST], "LFO>", 0, NBM - 1, F_LIST, L_BMOD);
            if (k == 1) return pv(&P.bx[BX_LDEP], "DEPTH", 1, 127, F_BIP, 0);
            if (k == 2) return pv(&P.bx[BX_EDST], "ENV>", 0, NBM - 1, F_LIST, L_BMOD);
            return pv(&P.bx[BX_EDEP], "DEPTH", 1, 127, F_BIP, 0);
        }
    case SEC_SEQ:
        switch (page[SEC_SEQ] % 3u) {
        case 0:
            if (k == 0) return pv(&P.start[sel_trk], "START", 0, 15, F_STEP, 0);
            if (k == 1) return pv(&P.len[sel_trk], "LENGTH", 1, 16, F_PLAIN, 0);
            if (k == 2) return pv(&P.clk[sel_trk], "CLOCK", 0, NCLK - 1, F_LIST, L_CLK);
            return pv(&P.dir[sel_trk], "DIR", 0, 3, F_LIST, L_DIR);
        case 1:
            if (k == 0) return pv(&P.shuf[sel_trk], "SHUFFL", 0, 15, F_PLAIN, 0);
            if (k == 1) return pv(&P.groove[sel_trk], "GROOVE", 0, 4, F_LIST, L_GROOVE);
            if (k == 2) return pv(&rot_show, "ROTATE", 0, 15, F_ROT, 0);   /* (turning it moves the steps) */
            return pv(0, "", 0, 0, F_NUM, 0);
        default:
            if (k == 0) return pv((uint8_t *)&P.bpm, "BPM", 20, 420, F_BPM, 0);
            if (k == 1) return pv(&P.chain, "CHAIN", 1, NPAT, F_CHAIN, 0);
            if (k == 2) return pv(&P.glide, "GLIDE", 0, 127, F_NUM, 0);
            return pv(&P.mlen, "MASTER", 0, 64, F_MLEN, 0);
        }
    default:
        switch (page[SEC_GLO] % NPAGES[SEC_GLO]) {
        case GP_KITS:
            if (k == 0) return pv(&kit_sel, "KIT", 0, NKIT + NUKIT - 1, F_KIT, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        case GP_OPT:
            if (k == 0) return pv(&set.odds_inv, "ODDS", 0, 1, F_LIST, L_ODDS);
            if (k == 1) return pv(&set.mute_snd, "MUTE", 0, 1, F_LIST, L_MUTE);
            if (k == 2) return pv(&set.vel_rec, "VELO", 0, 1, F_LIST, L_VELO);
            return pv(&set.clk_always, "CLOCK", 0, 1, F_LIST, L_CLKOUT);
        case GP_MIDI:
            if (k == 0) return pv(&set.multi, "MODE", 0, 1, F_LIST, L_MMODE);
            if (k == 1) return pv(&set.cc_off, "CC IN", 0, 1, F_LIST, L_ONOFF);
            if (k == 2) return pv(&set.thru, "THRU", 0, 1, F_LIST, L_OFFON);
            return pv(&set.cc_out, "CC OUT", 0, 1, F_LIST, L_OFFON);
        case GP_SYS:
            if (k == 0) return pv(&sys_reset, "RESET", 0, 1, F_LIST, L_NOYES);
            if (k == 1) return pv(&set.boost, "OUTPUT", 0, 1, F_LIST, L_BOOST);
            return pv(0, "", 0, 0, F_NUM, 0);
        default:
            if (k == 0) return pv((uint8_t *)&P.bpm, "BPM", 20, 420, F_BPM, 0);
            if (k == 1) return pv(&set.ch, "CHAN", 0, 16, F_OMNI, 0);
            if (k == 2) return pv(&set.out, "OUT", 0, 3, F_LIST, L_OUT);
            return pv(&set.sync, "SYNC", 0, 1, F_LIST, L_SYNC);
        }
    }
}

/* a step held: what the knob edits instead (its lock, its ratchet or condition); .p 0: nothing */
static uint8_t *step_lock(uint32_t s, uint32_t vp) { return &P.pat[edit_pat].lock[sel_trk][s][vp]; }
static pval_t step_knob(uint32_t k, uint32_t s)
{
    if (voice_knob_page()) {
        pval_t v = knob(k);
        uint8_t *l = step_lock(s, knob_vp(k));
        step_tmp = *l;
        v.p = *l == NOLOCK ? v.p : l;
        return v;
    }
    if (section == SEC_SEQ) {
        static uint8_t rat, cond;
        uint8_t x = P.pat[edit_pat].xstep[sel_trk][s];
        if (k == 0) { rat = (uint8_t)X_RAT(x); return pv(&rat, "RATCHT", 0, 4, F_RAT, 0); }
        if (k == 1) { cond = (uint8_t)(X_COND(x) % NCOND); return pv(&cond, "COND", 0, NCOND - 1, F_LIST, L_COND); }
        if (k == 2 && sel_trk == TRK_BASS) {
            static uint8_t sl;
            sl = (uint8_t)((P.pat[edit_pat].step[sel_trk][s] & ST_SLIDE) != 0u);
            return pv(&sl, "SLIDE", 0, 1, F_LIST, L_OFFON);
        }
    }
    return pv(0, "", 0, 0, F_NUM, 0);
}

static char *put_s(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char *put_u(char *d, uint32_t u)
{
    char t[12];
    int n = 0;
    do { t[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *d++ = t[--n];
    *d = 0;
    return d;
}
static int32_t pv_get(const pval_t *v) { return v->fmt == F_BPM ? (int32_t)P.bpm : v->fmt == F_PAN ? (int32_t)(int8_t)*v->p : (int32_t)*v->p; }
static void fmt_val(const pval_t *v, char *d)
{
    uint32_t x = (uint32_t)pv_get(v);
    switch (v->fmt) {
    case F_LIST: put_s(d, v->list[x <= (uint32_t)v->max ? x : 0u]); break;
    case F_DECAY: if (x >= 127u) put_s(d, "DRONE"); else put_s(put_u(d, DECAY_MS[x]), "ms"); break;
    case F_HZ: { uint32_t hz = SVF_HZ[x & 127u]; if (hz >= 1000u) { d = put_u(d, hz / 1000u); *d++ = '.'; put_s(put_u(d, hz / 100u % 10u), "k"); } else put_u(d, hz); break; }
    case F_PCT: put_s(put_u(d, v->max == 100 ? x : x * 100u / 127u), "%"); break;
    case F_OMNI: if (!x) put_s(d, "OMNI"); else put_u(d, x); break;
    case F_DTIME: { uint32_t ms = (dl_target_q8() >> 8) * 10u / 441u; put_s(put_u(d, ms ? ms : 1u), "ms"); break; }
    case F_RAT: put_u(put_s(d, "x"), x + 1u); break;
    case F_BIP: if (x == LDEP_0 || !x) put_s(d, "0"); else { *d++ = x > LDEP_0 ? '+' : '-'; put_u(d, x > LDEP_0 ? x - LDEP_0 : LDEP_0 - x); } break;
    case F_STEP: put_u(d, x + 1u); break;
    case F_CHAIN: if (x < 2u) put_s(d, "OFF"); else { d = put_s(d, "A1-"); *d++ = (char)('A' + (x - 1u) / 4u); *d++ = (char)('1' + (x - 1u) % 4u); *d = 0; } break;
    case F_BITS: { uint32_t i; for (i = 0; i < 8u; i++) *d++ = (char)(x >> (7u - i) & 1u ? '1' : '0'); *d = 0; break; }
    case F_SHIFT: if (x == 7u) put_s(d, "0"); else { *d++ = x > 7u ? '>' : '<'; put_u(d, x > 7u ? x - 7u : 7u - x); } break;
    case F_SEMI: if (!x) put_s(d, "OFF"); else { *d++ = '-'; put_u(d, x); } break;
    case F_NOTE: { static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}; put_u(put_s(d, NN[x % 12u]), x / 12u - 1u); break; }
    case F_SPEED: { int32_t v = ((int32_t)x - 64) * 100 / 32; if (v < 0) { *d++ = '-'; v = -v; } *d++ = 'x'; d = put_u(d, (uint32_t)v / 100u); *d++ = '.'; put_u(d, (uint32_t)v / 10u % 10u); break; }
    case F_HZ0: case F_HZ127:
        if ((v->fmt == F_HZ0 && !x) || (v->fmt == F_HZ127 && x >= 127u)) { put_s(d, "OFF"); break; }
        { uint32_t hz = SVF_HZ[x & 127u]; if (hz >= 1000u) { d = put_u(d, hz / 1000u); *d++ = '.'; put_s(put_u(d, hz / 100u % 10u), "k"); } else put_u(d, hz); }
        break;
    case F_PARTS: put_u(d, 4u + x * 28u / 127u); break;
    case F_MASK: if (!x) put_s(d, "OFF"); else put_u(put_s(d, "1/"), x + 1u); break;
    case F_CYC: { uint32_t c = 256u + x * 15u * 256u / 127u; d = put_u(d, c >> 8); *d++ = '.'; put_u(d, (c & 255u) * 10u / 256u); break; }
    case F_BIP64: if (x == 64u) put_s(d, "0"); else { *d++ = x > 64u ? '+' : '-'; put_u(d, x > 64u ? x - 64u : 64u - x); } break;
    case F_KIT: if (x < NKIT) put_s(d, KITS[x].name); else put_u(put_s(d, "USER "), x - NKIT + 1u); break;
    case F_LRATE:
        if (P.fx[FX_LSYNC]) put_s(d, L_LLEN[x * 7u / 128u]);
        else { uint32_t c = (9739u + x * x * 120u) * 100u / 97391u; d = put_u(d, c / 100u); *d++ = '.'; put_s(put_u(d, c / 10u % 10u), "Hz"); }
        break;
    case F_MLEN: if (!x) put_s(d, "OFF"); else put_u(d, x); break;
    case F_CHORD: put_s(d, CHORD_NAME[x * 8u / 128u]); break;
    case F_PAN: { int32_t r = (int32_t)x; if (!r) put_s(d, "MID"); else { *d++ = r < 0 ? 'L' : 'R'; put_u(d, (uint32_t)(r < 0 ? -r : r)); } break; }
    case F_ROT: { int32_t r = (int8_t)(x << 4) >> 4; if (!r) put_s(d, "0"); else { *d++ = r > 0 ? '>' : '<'; put_u(d, (uint32_t)(r > 0 ? r : -r)); } break; }
    default: put_u(d, x); break;
    }
}

static char msg[24];
static uint32_t msg_until;
static void say(const char *s) { put_s(msg, s); msg_until = fm1_ms + 1400u; }
static char *pat_name(char *d, uint32_t p) { *d++ = (char)('A' + p / 4u % 4u); *d++ = (char)('1' + p % 4u); *d = 0; return d; }

/* ======================================================================== the screen
 * Three views in one style (black panel, white legends, orange LEDs, amber for what is being edited):
 *   PANEL      the voice pages and GLO: four drawn knobs, the other page's values, the grid, the voices' meters
 *   TELEMETRY  SEQ: four channels (a scope, a meter, the main knobs), the grid, the page's values
 *   SIGNAL     FX: the path from the voices through the delay, drive and compressor to the output, live
 * The screen is drawn in three strips of 80 rows; everything is drawn in each, clipped. */
#include "perk_font5.h"
#define I_WHITE RGB(225, 225, 220)
#define I_GREY RGB(160, 160, 155)
#define I_DARK RGB(60, 60, 60)
#define I_PANEL RGB(22, 22, 22)
#define I_OFF RGB(14, 14, 14)
#define I_ORANGE RGB(255, 110, 20)
#define I_RED RGB(230, 40, 30)
#define I_AMBER RGB(255, 190, 40)
#define I_HEAD RGB(205, 205, 200)

static int32_t t5(int32_t x, int32_t y, const char *s, uint16_t c)   /* the 5x7 font; returns the end x */
{
    for (; *s; s++, x += 6) {
        uint32_t ch = (uint8_t)*s, r, i;
        if (ch >= 'a' && ch <= 'z') ch -= 32u;
        if (ch < 32u || ch > 95u) ch = '?';
        for (r = 0; r < 7u; r++) {
            uint32_t bits = FONT5[ch - 32u][r];
            for (i = 0; i < 5u; i++) if (bits >> (4u - i) & 1u) cv_pset(x + (int32_t)i, y + (int32_t)r, c);
        }
    }
    return x;
}
static int32_t t5w(const char *s) { int32_t n = 0; while (*s++) n++; return n ? n * 6 - 1 : 0; }
static void t5c(int32_t cx, int32_t y, const char *s, uint16_t c) { t5(cx - t5w(s) / 2, y, s, c); }
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c); cv_rect(x, y + h - 1, w, 1, c); cv_rect(x, y, 1, h, c); cv_rect(x + w - 1, y, 1, h, c);
}
static uint16_t col_scale(uint16_t c, uint32_t pct)
{
    uint32_t r = (c >> 11) * pct / 100u, g = ((c >> 5) & 63u) * pct / 100u, b = (c & 31u) * pct / 100u;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static int32_t isqrt(int32_t v) { int32_t r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }
static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t fill, uint16_t edge)
{
    int32_t dy;
    for (dy = -r; dy <= r; dy++) {
        int32_t w = isqrt(r * r - dy * dy), wi = isqrt((r - 1) * (r - 1) - dy * dy);
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, edge);
        if (dy > -r + 0 && dy < r && (r - 1) * (r - 1) >= dy * dy) cv_rect(cx - wi, cy + dy, 2 * wi + 1, 1, fill);
    }
}
static void screws(void)
{
    static const int16_t XY[4][2] = {{4, 4}, {235, 4}, {4, 235}, {235, 235}};
    uint32_t i;
    for (i = 0; i < 4u; i++) { disc(XY[i][0], XY[i][1], 3, I_PANEL, I_GREY); cv_line(XY[i][0] - 1, XY[i][1] + 1, XY[i][0] + 1, XY[i][1] - 1, I_GREY); }
}

/* a knob: its body, the scale, the arc to the value and the pointer (frac 0..32) */
static const int16_t ANG[33][2] = {
    {-181, 181}, {-206, 152}, {-226, 121}, {-241, 86}, {-251, 50}, {-256, 13}, {-255, -25}, {-248, -62}, {-237, -98},
    {-220, -132}, {-198, -162}, {-172, -190}, {-142, -213}, {-109, -231}, {-74, -245}, {-38, -253}, {0, -256},
    {38, -253}, {74, -245}, {109, -231}, {142, -213}, {172, -190}, {198, -162}, {220, -132}, {237, -98}, {248, -62},
    {255, -25}, {256, 13}, {251, 50}, {241, 86}, {226, 121}, {206, 152}, {181, 181}};
static void knob_draw(int32_t cx, int32_t cy, int32_t r, int32_t frac, uint16_t col)
{
    int32_t i;
    disc(cx, cy, r, I_PANEL, I_GREY);
    for (i = 0; i <= 32; i += 4)
        cv_line(cx + ANG[i][0] * (r + 3) / 256, cy + ANG[i][1] * (r + 3) / 256, cx + ANG[i][0] * (r + 5) / 256, cy + ANG[i][1] * (r + 5) / 256, I_GREY);
    for (i = 0; i <= frac; i++) {
        int32_t x = cx + ANG[i][0] * (r + 1) / 256, y = cy + ANG[i][1] * (r + 1) / 256;
        cv_rect(x - 1, y - 1, 2, 2, col);
    }
    cv_line(cx, cy, cx + ANG[frac][0] * (r - 3) / 256, cy + ANG[frac][1] * (r - 3) / 256, col);
    cv_line(cx + 1, cy, cx + 1 + ANG[frac][0] * (r - 3) / 256, cy + ANG[frac][1] * (r - 3) / 256, col);
}
static void hbar(int32_t x, int32_t y, int32_t w, uint32_t v127, uint16_t c)
{
    box(x, y, w, 5, I_DARK);
    if (v127) cv_rect(x + 1, y + 1, (int32_t)v127 * (w - 2) / 127, 3, c);
}
/* a level meter of n segments (white, amber near the top, red at it); horizontal or vertical */
static void meter(int32_t x, int32_t y, uint32_t n, int32_t peak, int vert)
{
    uint32_t k, lit = (uint32_t)(peak > 32767 ? 32767 : peak) * n / 16000u;
    for (k = 0; k < n; k++) {
        uint16_t c = k >= lit ? I_DARK : k + 1u >= n ? I_RED : k + 3u >= n ? I_AMBER : I_WHITE;
        if (vert) cv_rect(x, y - (int32_t)k * 5, 8, 3, c);
        else cv_rect(x + (int32_t)k * 5, y, 3, 9, c);
    }
}
#define GRID_Y 128                              /* the grid sits in the same place in every view */
#define GRID_H 7                                /* five rows: 128 .. 171 */
#define GRID_P 9
static int step_locked(uint32_t p, uint32_t t, uint32_t s)   /* (the bass's note isn't a lock to show: every step has one) */
{
    uint32_t i;
    for (i = t == TRK_BASS ? 1u : 0u; i < NKNOB; i++) if (P.pat[p].lock[t][s][i] != NOLOCK) return 1;
    return 0;
}
/* the grid: five rows of 16 LEDs (orange; red: accent; white: playing now; amber: the held step); notches: ratchet,
 * a dot: a condition, a corner: locks; outside the loop: off. The bass: a line from a step into the next: a slide */
static void grid(int32_t y0, int32_t h, int32_t pitch)
{
    uint32_t t, s, r;
    for (t = 0; t < NTRK; t++) {
        int32_t y = y0 + (int32_t)t * pitch;
        uint32_t len = P.len[t] ? P.len[t] : 16u, sel = t == sel_trk, live = trk_live(t);
        if (sel) cv_rect(4, y, 3, h, I_ORANGE);
        if (P.mute >> t & 1u) t5(226, y + (h - 7) / 2, "M", I_RED);
        else if (P.solo >> t & 1u) t5(226, y + (h - 7) / 2, "S", I_AMBER);
        for (s = 0; s < NSTEP; s++) {
            uint32_t st = P.pat[edit_pat].step[t][s], x = P.pat[edit_pat].xstep[t][s];
            int32_t xx = 12 + (int32_t)s * 13 + (int32_t)(s / 4u);
            uint16_t c;
            if (((s - P.start[t]) & 15u) >= len) { cv_rect(xx, y, 11, h, I_OFF); continue; }
            c = (st & ST_ON) ? ((st & ST_ACC) ? I_RED : I_ORANGE) : sel ? RGB(58, 58, 58) : (s & 3u) ? RGB(34, 34, 34) : RGB(44, 44, 44);
            if ((st & ST_ON) && !live) c = I_GREY;
            if (playing && edit_pat == cur_pat && s == ui_pos[t]) c = (st & ST_ON) ? I_WHITE : I_GREY;
            if (sel && (int32_t)s == held_step) c = I_AMBER;
            cv_rect(xx, y, 11, h, c);
            for (r = 0; r < X_RAT(x); r++) cv_rect(xx + 1 + (int32_t)r * 2, y + h - 2, 1, 2, C_BLACK);
            if (X_COND(x)) cv_rect(xx + 4, y + h / 2 - 1, 3, 2, C_BLACK);
            if (step_locked(edit_pat, t, s)) cv_rect(xx + 8, y, 3, 3, I_AMBER);
            if (st & ST_SLIDE) cv_rect(xx - 3, y + h / 2, 4, 1, I_WHITE);   /* (slides in from the step before) */
        }
    }
}
/* the big font (8 x 16) for what is read while playing; the 5x7 one for small print */
static int32_t ts(int32_t x, int32_t y, const char *s, uint16_t c) { return cv_text(x, y, &FONT_S, s, c); }
static void tsc(int32_t cx, int32_t y, const char *s, uint16_t c) { ts(cx - text_w(&FONT_S, s) / 2, y, s, c); }

/* the four values of the page (a step held: the step's), as name over value in four cells */
static void cells(int32_t y)
{
    uint32_t k;
    char b[24];
    for (k = 0; k < 4u; k++) {
        pval_t v = held_step >= 0 ? step_knob(k, (uint32_t)held_step) : knob(k);
        uint16_t vc = held_step >= 0 ? I_AMBER : I_WHITE;
        if (!v.p) continue;
        if (held_step >= 0 && voice_knob_page() && step_tmp == NOLOCK) vc = I_GREY;
        fmt_val(&v, b);
        tsc(30 + (int32_t)k * 60, y, v.name, I_GREY);
        if (text_w(&FONT_S, b) > 58) t5c(30 + (int32_t)k * 60, y + 20, b, vc);   /* (the bits: small) */
        else tsc(30 + (int32_t)k * 60, y + 16, b, vc);
    }
}
/* the page tabs, the current one lit */
static void tabs(int32_t y, const char *const *names, uint32_t n, uint32_t cur)
{
    int32_t w = 0, x, gap = n > 6u ? 6 : 10;
    uint32_t i;
    for (i = 0; i < n; i++) w += text_w(&FONT_S, names[i]) + gap;
    x = 120 - (w - gap) / 2;
    for (i = 0; i < n; i++) {
        int32_t tw = text_w(&FONT_S, names[i]);
        if (i == cur) cv_rect(x - 3, y, tw + 6, 16, I_AMBER);
        ts(x, y, names[i], i == cur ? C_BLACK : I_GREY);
        x += tw + gap;
    }
}
static void header(void)
{
    char a[32], *d;
    cv_rect(10, 1, 220, 17, I_HEAD);
    d = put_s(a, "S");
    d = put_u(d, set.slot + 1u);
    *d++ = ' '; d = pat_name(d, playing ? cur_pat : edit_pat);
    if (next_pat < NPAT) { *d++ = '>'; d = pat_name(d, next_pat); }
    else if (playing && edit_pat != cur_pat) { *d++ = '/'; d = pat_name(d, edit_pat); }
    *d = 0;
    ts(13, 1, a, C_BLACK);
    put_u(a, P.bpm);
    if (rec_on) { cv_rect(170, 1, 30, 17, I_RED); ts(173, 1, "REC", I_WHITE); }
    ts(227 - text_w(&FONT_S, a), 1, a, C_BLACK);
    if (fm1_ms < msg_until) {
        int32_t w = text_w(&FONT_S, msg);
        cv_rect(120 - w / 2 - 4, 1, w + 8, 17, I_AMBER);
        tsc(120, 1, msg, C_BLACK);
    } else {
        static const char *const SEC[4] = {"VOICE", "MASTER", "SEQ", "GLOBAL"};
        tsc(120, 1, SEC[section], C_BLACK);
    }
}
/* a page's name at the right, in amber, and where it is ("2/4") in grey; only the name if the left reaches it */
static void page_tag(int32_t y, int32_t left_end, const char *name, uint32_t cur, uint32_t n)
{
    char c[8], *d = c;
    int32_t wn = text_w(&FONT_S, name), wc;
    *d++ = ' '; d = put_u(d, cur + 1u); *d++ = '/'; put_u(d, n);
    wc = text_w(&FONT_S, c);
    if (left_end + 8 > 228 - wn - wc) wc = 0;
    ts(228 - wn - wc, y, name, I_AMBER);
    if (wc) ts(228 - wc, y, c, I_GREY);
}
/* the voice's line: name, algorithm / mode, or the held step; at the right the page and where it is */
static void voice_line(int32_t y, uint32_t pg)
{
    const uint8_t *q = P.vp[sel_trk];
    uint32_t e = engine_of(sel_trk, q);
    char a[40], *d;
    int32_t x = ts(12, y, TRK_NAME[sel_trk], I_ORANGE) + 8;
    if (held_step >= 0) {
        uint32_t xs = P.pat[edit_pat].xstep[sel_trk][held_step];
        d = put_s(a, "STEP "); d = put_u(d, (uint32_t)held_step + 1u);
        if (X_RAT(xs)) { d = put_s(d, " x"); d = put_u(d, X_RAT(xs) + 1u); }
        if (X_COND(xs)) { d = put_s(d, " "); d = put_s(d, L_COND[X_COND(xs) % NCOND]); }
        if (sel_trk == TRK_BASS) {              /* the bass: the step's note (and a slide) */
            static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            uint8_t n = P.pat[edit_pat].lock[TRK_BASS][held_step][VP_TUNE];
            if (n == NOLOCK) n = P.vp[TRK_BASS][VP_TUNE];
            d = put_s(d, " "); d = put_s(d, NN[n % 12u]); d = put_u(d, n / 12u - 1u);
            if (P.pat[edit_pat].step[TRK_BASS][held_step] & ST_SLIDE) put_s(d, " SL");
        } else if (step_locked(edit_pat, sel_trk, (uint32_t)held_step)) put_s(d, " L");
        x = ts(x, y, a, I_AMBER);
    } else { d = put_s(a, ALGO_NAME[e]); d = put_s(d, "/"); put_s(d, MODE_NAME[e][q[VP_MODE] % 3u]); x = ts(x, y, a, I_WHITE); }
    page_tag(y, x, VOICE_PG[pg], pg, npages(SEC_VOICE));
    cv_rect(10, y + 17, 220, 1, I_DARK);
}
static void loop_line(int32_t y)
{
    char a[48], *d;
    uint32_t t = sel_trk;
    d = put_s(a, "LEN "); d = put_u(d, P.len[t] ? P.len[t] : 16u);
    d = put_s(d, " "); d = put_s(d, L_CLK[P.clk[t] % NCLK]);
    d = put_s(d, " "); d = put_s(d, L_DIR[P.dir[t] & 3u]);
    d = put_s(d, " SH "); put_u(d, P.shuf[t]);
    ts(12, y, a, I_GREY);
}
static void meters_row(int32_t y)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++) {
        int32_t x = 12 + (int32_t)t * 36;
        t5(x, y + 1, TRK_NAME[t], t == sel_trk ? I_ORANGE : I_GREY);
        meter(x + 14, y, 4, vpeak[t] * 2, 0);
    }
    t5(193, y + 1, "OUT", I_GREY);
    meter(213, y, 3, out_peak, 0);
}

static void view_panel(void)
{
    uint32_t k, pg = vpage();
    char b[24];
    if (section == SEC_GLO) {
        char *d = put_s(b, "CPU "); d = put_u(d, cpu_pct); put_s(d, "%");
        { uint32_t gp = page[SEC_GLO] % NPAGES[SEC_GLO];
          int32_t x = ts(12, 21, GLO_PG[gp], I_WHITE);
          char c[8], *e = c; *e++ = ' '; e = put_u(e, gp + 1u); *e++ = '/'; put_u(e, NPAGES[SEC_GLO]);
          ts(x, 21, c, I_GREY); }
        ts(228 - text_w(&FONT_S, b), 21, b, cpu_pct > 70u ? I_RED : I_AMBER);
        cv_rect(10, 38, 220, 1, I_DARK);
    } else voice_line(21, pg);
    for (k = 0; k < 4u; k++) {
        pval_t v = held_step >= 0 ? step_knob(k, (uint32_t)held_step) : knob(k);
        int32_t cx = 30 + (int32_t)k * 60, frac;
        uint16_t c = held_step >= 0 ? I_AMBER : I_WHITE;
        if (!v.p) continue;
        if (held_step >= 0 && voice_knob_page() && step_tmp == NOLOCK) c = I_GREY;
        frac = v.max > v.min ? (pv_get(&v) - v.min) * 32 / (v.max - v.min) : 0;
        knob_draw(cx, 58, 13, frac < 0 ? 0 : frac > 32 ? 32 : frac, c);
        fmt_val(&v, b);
        tsc(cx, 77, v.name, I_GREY);
        tsc(cx, 93, b, c);
    }
    if (section == SEC_VOICE) {                 /* the other page's knobs, as bars under the knobs */
        uint32_t o = pg == 0u ? 4u : 0u;
        for (k = 0; k < 4u; k++) hbar(8 + (int32_t)k * 60, 112, 44, V[sel_trk].q[o + k], I_GREY);
    } else hbar(10, 112, 220, cpu_pct > 100u ? 127u : cpu_pct * 127u / 100u, cpu_pct > 70u ? I_RED : I_GREY);
    cv_rect(10, 121, 220, 1, I_DARK);
    grid(GRID_Y, GRID_H, GRID_P);
    loop_line(175);
    meters_row(196);
    if (section == SEC_VOICE) t5(12, 212, pg == 0u ? "BARS: CUT DRV SND LVL" : "BARS: TUN DEC P1 P2", I_DARK);
}

static void view_telemetry(void)
{
    static const char *const BN[4] = {"DEC", "CUT", "DRV", "SND"};
    static const uint8_t BI[4] = {VP_DECAY, VP_CUT, VP_DRIVE, VP_SEND};
    static const char *const SEQ_TAB[3] = {"LOOP", "FEEL", "TEMPO"};
    uint32_t t, i, w = scope_w;
    for (t = 0; t < NTRK; t++) {
        int32_t x = 12 + (int32_t)t * 44, s = t == sel_trk;
        uint32_t e = engine_of(t, P.vp[t]);
        box(x, 20, 42, 102, s ? I_ORANGE : I_DARK);
        cv_rect(x, 20, 42, 17, s ? I_ORANGE : I_DARK);
        ts(x + 3, 21, TRK_NAME[t], s ? C_BLACK : I_WHITE);
        { char a[8]; uint32_t n; const char *src = ALGO_NAME[e]; for (n = 0; n < 3u && src[n]; n++) a[n] = src[n]; a[n] = 0; t5(x + 22, 26, a, s ? C_BLACK : I_GREY); }
        cv_rect(x + 3, 40, 36, 25, I_PANEL);
        cv_rect(x + 3, 52, 36, 1, I_DARK);
        for (i = 0; i < 36u; i++) {             /* the oldest on the left */
            int32_t v = scope[t][(w + 1u + (SCOPE_N - 36u) + i) % SCOPE_N], hgt = v * 12 / 32767;
            if (hgt > 12) hgt = 12;
            if (hgt < -12) hgt = -12;
            if (hgt > 0) cv_rect(x + 3 + (int32_t)i, 52 - hgt, 1, hgt, I_WHITE);
            else if (hgt < 0) cv_rect(x + 3 + (int32_t)i, 53, 1, -hgt, I_WHITE);
        }
        meter(x + 4, 114, 9, vpeak[t] * 2, 1);
        for (i = 0; i < 4u; i++) {
            t5(x + 17, 68 + (int32_t)i * 13, BN[i], I_GREY);
            hbar(x + 17, 76 + (int32_t)i * 13, 22, P.vp[t][BI[i]], s ? I_ORANGE : I_WHITE);
        }
    }
    grid(GRID_Y, GRID_H, GRID_P);
    cv_rect(10, 173, 220, 1, I_DARK);
    cells(176);
    tabs(213, SEQ_TAB, 3, page[SEC_SEQ] % 3u);
}

static void sbox(int32_t x, int32_t y, int32_t w, const char *name, const char *val, int lit)
{
    cv_rect(x, y, w, 28, lit ? RGB(60, 40, 6) : I_PANEL);
    box(x, y, w, 28, lit ? I_AMBER : I_WHITE);
    t5(x + 3, y + 3, name, lit ? I_AMBER : I_WHITE);
    if (val) ts(x + 3, y + 11, val, lit ? I_AMBER : I_WHITE);
}
/* the BIT page: the 16 white keys as the bits, under the keys */
static void bit_panel(void)
{
    uint32_t s;
    t5(12, 129, "ACTIVE", I_GREY);
    t5(12 + 8 * 13 + 2, 129, "INVERT", I_GREY);
    for (s = 0; s < 16u; s++) {
        int32_t xx = 12 + (int32_t)s * 13 + (int32_t)(s / 4u);
        uint32_t bit = s < 8u ? 7u - s : 15u - s, on = s < 8u ? (P.bx[BX_ACT] >> bit & 1u) : (P.bx[BX_INV] >> bit & 1u);
        char n[2];
        cv_rect(xx, 139, 11, 22, on ? (s < 8u ? I_ORANGE : I_RED) : I_DARK);
        n[0] = (char)('0' + bit); n[1] = 0;
        t5(xx + 3, 146, n, on ? C_BLACK : I_GREY);
    }
    t5(12, 165, "WHITE KEYS: THE BITS", I_GREY);
}
/* a labelled bar, 0 .. 100 % of 50 px */
static void bar5(int32_t x, int32_t y, const char *n, int32_t pct, uint16_t c)
{
    t5(x, y, n, I_GREY);
    cv_rect(x + 30, y, 50, 7, I_DARK);
    if (pct > 0) cv_rect(x + 30, y, clampi(pct, 0, 100) / 2, 7, c);
}
/* the MST page: BIGGER's four parts as bars (PUNCH, AIR, HEAT: how far up; GLUE: the gain reduction now, of 12 dB) */
static void bigger_panel(void)
{
    char a[24], *d;
    int32_t p = P.fx[FX_BIG] * 100 / 127;
    t5(12, 129, "BIGGER", P.fx[FX_BIG] ? I_WHITE : I_GREY);
    if (!P.fx[FX_BIG]) put_s(a, "OFF"); else { d = put_u(a, (uint32_t)p); put_s(d, "%"); }
    t5(54, 129, a, P.fx[FX_BIG] ? I_ORANGE : I_GREY);
    bar5(12, 142, "PUNCH", p, I_WHITE);
    bar5(12, 154, "AIR", p, I_WHITE);
    bar5(122, 142, "GLUE", -big_gr * 100 / 512, I_ORANGE);
    bar5(122, 154, "HEAT", p, I_RED);
}
/* the FAT page: its curve as it is now (in: across, out: up), the drive in dB */
static void fat_panel(void)
{
    char a[24], *d;
    int32_t i, px = -1, py = 0;
    t5(12, 129, "FAT", P.fx[FX_FAT] ? I_WHITE : I_GREY);
    if (!P.fx[FX_FAT]) put_s(a, "OFF"); else { d = put_s(a, "+"); d = put_u(d, (uint32_t)fat_drive_db); put_s(d, " DB"); }
    t5(36, 129, a, P.fx[FX_FAT] ? I_ORANGE : I_GREY);
    t5(12, 145, "COLOR", I_GREY);
    { d = put_u(a, P.fcol * 100u / 127u); put_s(d, "%"); }
    t5(12, 155, a, P.fcol ? I_ORANGE : I_GREY);
    box(120, 128, 44, 44, I_DARK);
    cv_rect(120, 150, 44, 1, I_DARK);
    for (i = 0; i < 44; i++) {                  /* -1 .. +1 in, the curve out */
        int32_t xin = (i - 22) * 32767 / 22, y;
        if (P.fx[FX_FAT] && FT.on) {
            y = ft_sat((int32_t)(((int64_t)xin * FT.g) >> 15) + FT.bias) - FT.bias_out;
            y = clampi(MUL15(y, FT.norm), -32767, 32767);
        } else y = xin;
        y = 150 - y * 21 / 32767;
        if (px >= 0) cv_rect(120 + i, y < py ? y : py, 1, (y < py ? py - y : y - py) + 1, P.fx[FX_FAT] ? I_ORANGE : I_GREY);
        px = i; py = y;
    }
}
/* the RUMBLE page: a beat, left to right: the kick, the roll's three 16ths, PUMP's curve over them; their levels now */
static void rumble_panel(void)
{
    int32_t i, a = P.rum[RM_AMT], pd = P.rum[RM_PUMP];
    t5(12, 129, "KICK", I_GREY);
    for (i = 0; i < 4; i++) {
        int32_t h = i == 0 ? 30 : a * (i == 2 ? 20 : 24) / 127;
        cv_rect(12 + i * 25, 170 - 30, 23, 30, I_PANEL);
        if (h) cv_rect(12 + i * 25, 170 - h, 23, h, i == 0 ? I_WHITE : I_ORANGE);
    }
    for (i = 0; i < 98 && pd; i++) {            /* everything else: down at the kick, back after 3 1/2 16ths */
        int32_t e = i < 86 ? 127 - i * 127 / 86 : 0, y = 140 + e * pd / 127 * 29 / 127;
        cv_rect(12 + i, y, 1, 2, I_AMBER);
    }
    bar5(130, 142, "ROLL", ru_peak * 100 / 20000, I_ORANGE);
    bar5(130, 154, "DUCK", pd ? (32767 - RU.pg) * 100 / 32767 : 0, I_AMBER);
}
static void view_signal(void)
{
    static const char *const FX_TAB[7] = {"DLY", "MOD", "CMP", "MST", "LFO", "FAT", "RUM"};
    static const char *const BIT_TAB[6] = {"BIT", "X", "CLIP", "FILT", "STUT", "MOD"};
    uint32_t t, pg = page[SEC_FX] % NFXPG;
    char a[24], *d;
    for (t = 0; t < NTRK; t++) {
        int32_t y = 21 + (int32_t)t * 20, live = trk_live(t), pk = vpeak[t];
        uint32_t e = engine_of(t, P.vp[t]);
        uint16_t c = live ? I_WHITE : I_GREY;
        cv_rect(12, y, 52, 18, pk > 3000 ? col_scale(I_ORANGE, pk > 20000 ? 60u : pk > 8000 ? 40u : 22u) : I_PANEL);
        box(12, y, 52, 18, t == sel_trk ? I_ORANGE : c);
        ts(15, y + 1, TRK_NAME[t], t == sel_trk ? I_ORANGE : c);
        { char n[8]; uint32_t i; const char *src = ALGO_NAME[e]; for (i = 0; i < 4u && src[i]; i++) n[i] = src[i]; n[i] = 0; t5(37, y + 6, n, I_GREY); }
        cv_rect(64, y + 9, 4, 1, c);
        box(68, y + 3, 17, 13, I_GREY);
        t5(70, y + 6, L_VCF[P.vp[t][VP_VCF] % 3u], I_GREY);
        cv_rect(85, y + 9, 15, 1, c);
        if (P.vp[t][VP_SEND]) cv_rect(92, y + 9, 1, 1, I_AMBER);
    }
    cv_rect(100, 30, 1, 81, I_WHITE);                   /* the bus (and the delay's return) */
    cv_rect(92, 31, 1, 90, I_DARK);                     /* the send */
    cv_rect(92, 120, 18, 1, I_DARK);
    cv_rect(100, 35, 10, 1, I_WHITE);
    if (P.bx[BX_HOLD]) put_s(a, "HOLD");
    else if (!P.bx[BX_MIX]) put_s(a, "OFF");
    else { d = put_u(a, P.bx[BX_MIX] * 100u / 127u); put_s(d, "%"); }
    sbox(110, 21, 52, "BIT", a, pg >= PG_BIT);
    cv_rect(162, 35, 8, 1, I_WHITE);
    put_u(a, P.fx[FX_MDRIVE]);
    sbox(170, 21, 48, "DRIVE", a, pg == 3u);
    cv_rect(194, 49, 1, 8, I_WHITE);
    d = put_s(a, "-"); d = put_u(d, (uint32_t)(32767 - D.cgain) * 100u / 32767u); put_s(d, "%");
    sbox(170, 57, 48, "COMP", a, pg == 2u);
    cv_rect(162, 70, 8, 1, I_WHITE);
    put_u(a, P.fx[FX_VOL]);
    sbox(110, 57, 52, "OUT", a, pg == 3u);
    meter(150, 80, 4, out_peak, 1);
    { pval_t v = pv(&P.fx[FX_DTIME], "", 0, 127, F_DTIME, 0); fmt_val(&v, a); }
    sbox(110, 93, 60, "DELAY", a, pg <= 1u);
    cv_rect(100, 106, 10, 1, I_GREY);                   /* the return */
    sbox(174, 93, 44, "LFO", L_LSHAPE[P.fx[FX_LSHAPE] % NLS], pg == 4u);
    if (pg == PG_BIT) bit_panel(); else if (pg == 3u) bigger_panel(); else if (pg == PG_FAT) fat_panel(); else if (pg == PG_RUM) rumble_panel(); else grid(GRID_Y, GRID_H, GRID_P);
    cv_rect(10, 173, 220, 1, I_DARK);
    cells(176);
    if (pg >= PG_BIT) tabs(213, BIT_TAB, 6, pg - PG_BIT); else tabs(213, FX_TAB, 7, pg);
}

static void draw_screen(void)
{
    uint32_t strip;
    for (strip = 0; strip < 3u; strip++) {
        uint32_t y0 = strip * 80u;
        cv_begin(240, 80, C_BLACK);
        cv_oy = -(int32_t)y0;
        screws();
        header();
        if (section == SEC_SEQ) view_telemetry();
        else if (section == SEC_FX) view_signal();
        else view_panel();
        cv_oy = 0;
        cv_blit(0, y0);
    }
}

static uint32_t screen_sig(void)
{
    uint32_t h = section * 31u + page[section] * 7u + sel_trk * 131u + edit_pat * 17u + cur_pat * 19u + next_pat * 23u +
                 playing * 29u + set.slot * 37u + P.bpm * 41u + P.mute * 43u + P.solo * 47u + rec_on * 53u +
                 (uint32_t)(held_step + 1) * 59u + (fm1_ms < msg_until ? msg_until : 0u) * 977u +
                 cpu_pct * 7919u;
    {   /* the meters and scopes: about 12 frames a second while anything sounds (a frame is ~115 KB to the LCD) */
        uint32_t t, loud = out_peak > 200;
        for (t = 0; t < NTRK; t++) loud |= vpeak[t] > 200;
        if (loud || playing) h += (fm1_ms / 80u) * 104729u;
    }
    uint32_t i, k;
    for (i = 0; i < NTRK * NSTEP; i++) {
        uint32_t t = i / NSTEP, s = i % NSTEP;
        h = h * 31u + P.pat[edit_pat].step[t][s] + P.pat[edit_pat].xstep[t][s] * 7u + (uint32_t)step_locked(edit_pat, t, s) * 3u;
    }
    for (i = 0; i < NTRK; i++) h = h * 31u + P.len[i] + (playing ? ui_pos[i] * 1000u : 0u);
    for (i = 0; i < NVP; i++) h = h * 33u + P.vp[sel_trk][i];
    for (k = 0; k < 4u; k++) { pval_t v = held_step >= 0 ? step_knob(k, (uint32_t)held_step) : knob(k); h = h * 33u + (v.p ? (uint32_t)pv_get(&v) : 0u); }
    for (i = 0; i < NFX; i++) h = h * 33u + P.fx[i];
    for (i = 0; i < NBX; i++) h = h * 33u + P.bx[i];
    for (i = 0; i < NBV; i++) h = h * 33u + P.bv[i];
    return h;
}

/* ======================================================================== the keys */
#define NKEY 27u
static const int8_t KEY_STEP[NKEY] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
enum { BK_V1 = 1, BK_V2 = 3, BK_V3 = 5, BK_V4 = 8, BK_BS = 10, BK_A = 13, BK_B = 15, BK_C = 17, BK_D = 20, BK_BANK = 22 };
static int8_t black_trk(uint32_t k) { return k == BK_V1 ? 0 : k == BK_V2 ? 1 : k == BK_V3 ? 2 : k == BK_V4 ? 3 : k == BK_BS ? (int8_t)TRK_BASS : -1; }
static int8_t black_pat(uint32_t k)            /* the pattern keys: 1..4 of the bank */
{
    int i = k == BK_A ? 0 : k == BK_B ? 1 : k == BK_C ? 2 : k == BK_D ? 3 : -1;
    return (int8_t)(i < 0 ? -1 : (int)bank * 4 + i);
}

static uint32_t key_t0[NKEY];
static uint8_t key_long[NKEY], key_off[NKEY], key_turned[NKEY];
static uint8_t key_trk[NKEY];                   /* (the track a step key was pressed on: let go on another, nothing) */

static int8_t step_key(uint32_t s);
/* the BIT page: the white keys are the bits (1-8 ACTIVE, 9-16 INVERT, the highest bit on the left) */
static int bit_keys(void) { return section == SEC_FX && page[SEC_FX] % NFXPG == PG_BIT; }
static void bit_key(uint32_t s)
{
    if (s < 8u) P.bx[BX_ACT] ^= (uint8_t)(1u << (7u - s));
    else P.bx[BX_INV] ^= (uint8_t)(1u << (15u - s));
}
static void step_down(uint32_t k, uint32_t s)
{
    uint8_t *st = &P.pat[edit_pat].step[sel_trk][s];
    if (held_step >= 0 && (uint32_t)held_step != s) {   /* a step held, another pressed: copied onto it (all of it) */
        pattern_t *pp = &P.pat[edit_pat];
        uint32_t h = (uint32_t)held_step;
        int8_t hk = step_key(h);
        pp->step[sel_trk][s] = pp->step[sel_trk][h];
        pp->xstep[sel_trk][s] = pp->xstep[sel_trk][h];
        memcpy(pp->lock[sel_trk][s], pp->lock[sel_trk][h], NKNOB);
        pp->vel[sel_trk][s] = pp->vel[sel_trk][h];
        if (hk >= 0) key_turned[hk] = 1;
        key_turned[k] = 1; key_long[k] = 1; key_off[k] = 0; key_trk[k] = sel_trk;
        say("STEP COPIED");
        return;
    }
    key_long[k] = 0; key_turned[k] = 0; key_trk[k] = sel_trk;
    held_step = (int8_t)s;
    if (*st & ST_ON) key_off[k] = 1;            /* on: off when let go (unless held for the accent or turned) */
    else { *st = ST_ON; key_off[k] = 0; }
}
static void step_hold(uint32_t k, uint32_t s)
{
    uint8_t *st = &P.pat[edit_pat].step[sel_trk][s];
    if (!key_long[k] && !key_turned[k] && fm1_ms - key_t0[k] > 350u) {
        key_long[k] = 1; *st = (uint8_t)(ST_ON | ((*st & ST_ACC) ^ ST_ACC)); key_off[k] = 0;
    }
}
static void step_up(uint32_t k, uint32_t s)
{
    if (key_off[k] && !key_turned[k] && key_trk[k] == sel_trk) { P.pat[edit_pat].step[sel_trk][s] = 0; P.pat[edit_pat].vel[sel_trk][s] = 0; }
    key_off[k] = 0;
    if (held_step == (int8_t)s) held_step = -1;
}
static int8_t step_key(uint32_t s) { uint32_t k; for (k = 0; k < NKEY; k++) if (KEY_STEP[k] == (int8_t)s) return (int8_t)k; return -1; }

static uint8_t pat_held = 0xFF;
static void select_pattern(uint32_t p)
{
    if (pat_held < NPAT && pat_held != p) {     /* hold one, press another: copy (steps, extras, locks) */
        P.pat[p] = P.pat[pat_held];
        say("COPIED");
        edit_pat = (uint8_t)p;
        return;
    }
    pat_held = (uint8_t)p;
    edit_pat = (uint8_t)p;
    if (P.chain >= 2u) return;                  /* (the chain plays its own order) */
    if (playing && (fm1_in.buttons >> BTN_SEL & 1u)) { cur_pat = (uint8_t)p; next_pat = 0xFF; say("NOW"); }   /* SEL + a pattern: at once */
    else if (playing) next_pat = (uint8_t)p;
    else cur_pat = (uint8_t)p;
}

/* SEQ > FEEL > ROTATE: the track's steps (and all a step holds) move by n within its loop, later (+) or earlier (-) */
static void rotate_track(uint32_t t, int32_t n)
{
    pattern_t *pt = &P.pat[edit_pat];
    static uint8_t st[NSTEP], xs[NSTEP], vl[NSTEP], lk[NSTEP][NKNOB];
    uint32_t len = P.len[t] ? P.len[t] : 16u, i, m = (uint32_t)((n % (int32_t)len) + (int32_t)len) % len;
    memcpy(st, pt->step[t], NSTEP); memcpy(xs, pt->xstep[t], NSTEP); memcpy(vl, pt->vel[t], NSTEP); memcpy(lk, pt->lock[t], sizeof lk);
    for (i = 0; i < len; i++) {
        uint32_t a = (P.start[t] + i) & 15u, b = (P.start[t] + (i + m) % len) & 15u;
        pt->step[t][b] = st[a]; pt->xstep[t][b] = xs[a]; pt->vel[t][b] = vl[a]; memcpy(pt->lock[t][b], lk[a], NKNOB);
    }
}

/* live recording (REC, playing): a voice key or a MIDI note puts a hit on the nearest step of its track, in the
 * pattern playing. Late in a step it goes on the next one (forward tracks), which then doesn't play it twice. */
static void live_rec(uint32_t t, uint32_t vel, uint32_t lockv, int midi)   /* lockv: a TUNE lock (the bass: its note), or NOLOCK */
{
    trk_t *k = &S.t[t];
    uint32_t len = P.len[t] ? P.len[t] : 16u, s = k->pos;
    if (k->frac >= Q24 / 2u && P.dir[t] == DIR_FWD) {
        s = (P.start[t] + (k->idx + 1u >= len ? 0u : k->idx + 1u)) & 15u;
        k->skip = 1;
    }
    P.pat[cur_pat % NPAT].step[t][s] = (uint8_t)(ST_ON | (vel >= 110u && !(midi && set.vel_rec) ? ST_ACC : 0u));
    P.pat[cur_pat % NPAT].vel[t][s] = (uint8_t)(midi && set.vel_rec ? (vel ? vel : 1u) : 0u);   /* (OPTIONS > VELO REC) */
    if (lockv != NOLOCK) P.pat[cur_pat % NPAT].lock[t][s][VP_TUNE] = (uint8_t)lockv;   /* (the note played) */
}

/* ARP: tap tempo (the average of the last taps, a new count after 3 s; 20..420 BPM) */
static uint32_t tap_t, tap_n, tap_sum;
static void tap_tempo(void)
{
    uint32_t dt = fm1_ms - tap_t;
    char m[24];
    tap_t = fm1_ms;
    if (dt > 3000u || dt < 120u) { tap_n = 0; tap_sum = 0; say("TAP"); return; }
    tap_sum += dt; tap_n++;
    if (tap_n > 4u) { tap_sum = tap_sum * 3u / 4u; tap_n = 3u; }   /* (the last few count) */
    P.bpm = (uint16_t)clampi((int32_t)(60000u * tap_n / tap_sum), 20, 420);
    put_u(put_s(m, "TAP "), P.bpm); say(m);
}

/* the KIT page: SAVE keeps the five voices (the master section, the bass's settings) as a user kit; SEL + SAVE loads the
 * kit chosen (one saved before the bass: the four drums and the master section, the bass as it is) */
static void kit_save(void)
{
    static ukit_t u;
    char m[24];
    if (kit_sel < NKIT) { say("PICK A USER KIT"); return; }
    memcpy(u.vp, P.vp, sizeof u.vp); memcpy(u.ldep, P.ldep, sizeof u.ldep); memcpy(u.fx, P.fx, sizeof u.fx);
    memcpy(u.bv, P.bv, sizeof u.bv);
    memcpy(u.bx, P.bx, sizeof u.bx); memcpy(u.rum, P.rum, sizeof u.rum); u.fcol = P.fcol;
    u.magic = KIT_MAGIC5; u.magic2 = KIT_MAGIC6;
    if (blob_save(kit_sel - NKIT, &u, sizeof u)) say("SAVE FAILED");
    else { put_u(put_s(m, "SAVED USER "), kit_sel - NKIT + 1u); say(m); }
}
static void kit_load(void)
{
    static union { ukit_t u; ukit4_t u4; } b;
    char m[24];
    memcpy(kit_prev_vp, P.vp, sizeof kit_prev_vp); kit_prev_ok = 1; rnd_prev_ok = 0;
    if (kit_sel < NKIT) { kit_apply(&P, kit_sel); kit_cur = kit_sel; put_s(put_s(m, "KIT "), KITS[kit_sel].name); say(m); return; }
    int v11 = blob_load(kit_sel - NKIT, &b.u, sizeof b.u) == 0 && b.u.magic == KIT_MAGIC5 && b.u.magic2 == KIT_MAGIC6;
    if (v11 || (blob_load(kit_sel - NKIT, &b.u, KIT_SIZE_V10) == 0 && b.u.magic == KIT_MAGIC5)) {
        if (v11) { memcpy(P.bx, b.u.bx, sizeof b.u.bx); memcpy(P.rum, b.u.rum, sizeof b.u.rum); P.fcol = b.u.fcol; }   /* (before 1.1: as they are) */
        memcpy(P.vp, b.u.vp, sizeof b.u.vp); memcpy(P.ldep, b.u.ldep, sizeof b.u.ldep); memcpy(P.fx, b.u.fx, sizeof b.u.fx);
        memcpy(P.bv, b.u.bv, sizeof b.u.bv);
    } else if (blob_load(kit_sel - NKIT, &b.u4, sizeof b.u4) == 0 && b.u4.magic == KIT_MAGIC) {
        memcpy(P.vp, b.u4.vp, sizeof b.u4.vp); memcpy(P.ldep, b.u4.ldep, sizeof b.u4.ldep); memcpy(P.fx, b.u4.fx, sizeof b.u4.fx);
    } else { say("EMPTY KIT"); return; }
    put_u(put_s(m, "LOADED USER "), kit_sel - NKIT + 1u); say(m);
}

/* SEL + ARP: RANDOM ALL. Every voice (algorithm, mode, filter, the eight knobs, an LFO target), the whole master
 * section and the LFO, each track's feel and loop, and a new pattern in the one being edited, in ranges that stay
 * drum-like (V1 low, V3 snappy, V4 high, few drones). SEL + GLO right after swaps back to what was there. */
typedef struct { uint8_t vp[NTRK][NVP], ldep[NTRK][NKNOB], fx[NFX], bx[NBX], bv[NBV]; uint8_t start[NTRK], len[NTRK], clk[NTRK], dir[NTRK], shuf[NTRK], groove[NTRK]; pattern_t pat; uint8_t which; } snap_t;
static snap_t rnd_prev;
static uint32_t r_state = 0x9E3779B9u;
static uint32_t r_next(void) { r_state ^= r_state << 13; r_state ^= r_state >> 17; r_state ^= r_state << 5; return r_state; }
static uint8_t rr(uint32_t lo, uint32_t hi) { return (uint8_t)(lo + r_next() % (hi - lo + 1u)); }
static int chance(uint32_t pct) { return r_next() % 100u < pct; }
static void snap_take(snap_t *z)
{
    memcpy(z->vp, P.vp, sizeof z->vp); memcpy(z->ldep, P.ldep, sizeof z->ldep); memcpy(z->fx, P.fx, sizeof z->fx); memcpy(z->bx, P.bx, sizeof z->bx);
    memcpy(z->bv, P.bv, sizeof z->bv);
    memcpy(z->start, P.start, NTRK); memcpy(z->len, P.len, NTRK); memcpy(z->clk, P.clk, NTRK);
    memcpy(z->dir, P.dir, NTRK); memcpy(z->shuf, P.shuf, NTRK); memcpy(z->groove, P.groove, NTRK);
    z->pat = P.pat[edit_pat]; z->which = edit_pat;
}
static void snap_put(const snap_t *z)
{
    memcpy(P.vp, z->vp, sizeof z->vp); memcpy(P.ldep, z->ldep, sizeof z->ldep); memcpy(P.fx, z->fx, sizeof z->fx); memcpy(P.bx, z->bx, sizeof z->bx);
    memcpy(P.bv, z->bv, sizeof z->bv);
    memcpy(P.start, z->start, NTRK); memcpy(P.len, z->len, NTRK); memcpy(P.clk, z->clk, NTRK);
    memcpy(P.dir, z->dir, NTRK); memcpy(P.shuf, z->shuf, NTRK); memcpy(P.groove, z->groove, NTRK);
    P.pat[z->which % NPAT] = z->pat;
}
static void random_all(void)
{
    static const uint8_t TUNE[NDRUM][2] = {{20, 50}, {36, 90}, {44, 90}, {56, 120}};
    pattern_t *pt = &P.pat[edit_pat];
    uint32_t t, s, k;
    r_state ^= fm1_ms * 2654435761u + 1u;
    snap_take(&rnd_prev); rnd_prev_ok = 1;
    for (t = 0; t < NDRUM; t++) {
        uint8_t *q = P.vp[t];
        q[VP_ALGO] = rr(0, (int32_t)NALGO(t) - 1); q[VP_MODE] = rr(0, 2);
        q[VP_VCF] = t == 0u ? VCF_LP : t == 3u ? (chance(70) ? VCF_HP : VCF_BP) : (uint8_t)(chance(60) ? VCF_LP : chance(50) ? VCF_BP : VCF_HP);
        q[VP_TUNE] = rr(TUNE[t][0], TUNE[t][1]);
        q[VP_DECAY] = t == 1u && chance(8) ? 127 : rr(t == 3u ? 20 : 30, t == 0u ? 80 : 70);
        q[VP_P1] = rr(0, 127); q[VP_P2] = rr(0, 127);
        q[VP_CUT] = q[VP_VCF] == VCF_LP ? rr(70, 127) : q[VP_VCF] == VCF_BP ? rr(40, 110) : rr(20, 90);
        q[VP_DRIVE] = chance(60) ? rr(0, 50) : rr(50, 110);
        q[VP_SEND] = t == 0u ? rr(0, 20) : rr(0, 80);
        q[VP_LEVEL] = t == 0u ? rr(108, 124) : rr(84, 108);
        for (k = 0; k < NKNOB; k++) P.ldep[t][k] = LDEP_0;
        if (chance(50)) P.ldep[t][rr(0, NKNOB - 1)] = (uint8_t)(chance(50) ? rr(74, 110) : rr(20, 54));
        P.start[t] = 0;
        P.len[t] = (t == 1u || t == 3u) && chance(25) ? rr(10, 15) : 16;
        P.clk[t] = chance(85) ? CLK_X1 : (uint8_t)(chance(50) ? CLK_X1 + 2 : CLK_X1 - 2);
        P.dir[t] = chance(88) ? DIR_FWD : rr(1, 3);
        P.shuf[t] = chance(60) ? 0 : rr(1, 8);
        P.groove[t] = chance(60) ? 0 : rr(1, 4);
    }
    P.clk[0] = CLK_X1; P.dir[0] = DIR_FWD;      /* (the kick keeps the time) */
    /* the bass: a spectrum, its bends and envelope, in ranges that stay a bass (a low root, mostly low pass) */
    {
        uint8_t *q = P.vp[TRK_BASS], *b = P.bv;
        q[VP_ALGO] = rr(0, 2); q[VP_MODE] = rr(0, 2); q[VP_VCF] = chance(85) ? VCF_LP : VCF_BP;
        q[VP_TUNE] = rr(28, 40);
        q[VP_DECAY] = chance(12) ? 127 : rr(35, 90);
        q[VP_P1] = rr(20, 100); q[VP_P2] = rr(0, 127);
        q[VP_CUT] = rr(60, 127); q[VP_DRIVE] = chance(50) ? rr(0, 40) : rr(40, 90);
        q[VP_SEND] = rr(0, 30); q[VP_LEVEL] = rr(96, 112);
        b[BV_PARTS] = rr(50, 127); b[BV_BEAT] = chance(60) ? 0 : rr(10, 70); b[BV_DISP] = chance(60) ? 64 : rr(40, 100);
        b[BV_SUB] = chance(50) ? 0 : rr(20, 80);
        b[BV_PFAMT] = chance(25) ? 0 : rr(50, 127); b[BV_PFCYC] = rr(0, 100); b[BV_PFPEAK] = rr(0, 127); b[BV_PFLOG] = (uint8_t)chance(40);
        b[BV_MASK] = chance(60) ? 0 : rr(1, 7); b[BV_SHIFT] = chance(50) ? 64 : rr(20, 108); b[BV_BAL] = chance(60) ? 64 : rr(10, 118);
        b[BV_PHASE] = chance(70) ? PH_RESET : rr(1, 2);
        b[BV_MATK] = chance(80) ? 0 : rr(10, 60); b[BV_MDEC] = rr(20, 80);
        b[BV_M2BRT] = rr(64, 120); b[BV_M2PF] = chance(50) ? 64 : rr(10, 120);
        b[BV_GLIDE] = rr(20, 70); b[BV_M2CUT] = rr(54, 110); b[BV_ACC] = rr(30, 100); b[BV_RES] = rr(10, 90);
        for (k = 0; k < NKNOB; k++) P.ldep[TRK_BASS][k] = LDEP_0;
        if (chance(50)) P.ldep[TRK_BASS][chance(50) ? VP_P2 : VP_P1] = (uint8_t)(chance(50) ? rr(74, 110) : rr(20, 54));
        P.start[TRK_BASS] = 0; P.len[TRK_BASS] = chance(20) ? 8 : 16; P.clk[TRK_BASS] = CLK_X1; P.dir[TRK_BASS] = DIR_FWD;
        P.shuf[TRK_BASS] = P.shuf[0]; P.groove[TRK_BASS] = 0;
    }
    /* the master section and the LFO (VOLUME stays) */
    P.fx[FX_DTIME] = rr(10, 120); P.fx[FX_DFB] = rr(10, 80); P.fx[FX_DRANGE] = (uint8_t)chance(75); P.fx[FX_DTONE] = rr(0, 2);
    { static const uint8_t SY[6] = {3, 6, 7, 8, 9, 11}; P.fx[FX_DSYNC] = chance(50) ? SY[rr(0, 5)] : 0; }   /* (1/16 .. 1/4D) */
    P.fx[FX_DRATE] = rr(0, 127); P.fx[FX_DDEPTH] = chance(50) ? rr(0, 20) : rr(20, 90); P.fx[FX_DRET] = rr(30, 100);
    P.fx[FX_CTHR] = rr(30, 110); P.fx[FX_CAMT] = rr(20, 120); P.fx[FX_CREL] = rr(20, 110); P.fx[FX_CGAIN] = rr(20, 80);
    P.fx[FX_MDRIVE] = chance(50) ? rr(0, 30) : rr(30, 90);
    P.fx[FX_LSHAPE] = rr(0, NLS - 1); P.fx[FX_LRATE] = rr(0, 127); P.fx[FX_LSYNC] = (uint8_t)chance(60); P.fx[FX_LLEVEL] = rr(40, 127);
    /* BIT: off a third of the time; never a HOLD (it would freeze the beat) */
    {
        uint8_t *x = P.bx;
        x[BX_MIX] = chance(33) ? 0 : rr(40, 127);
        x[BX_ACT] = chance(50) ? (uint8_t)(0xFFu << rr(0, 5)) : (uint8_t)(rr(0, 255) | 0x80u);
        x[BX_INV] = chance(65) ? 0 : (uint8_t)(1u << rr(0, 7) | (chance(40) ? 1u << rr(0, 7) : 0u));
        x[BX_SHIFT] = chance(75) ? 7 : rr(0, 14);
        x[BX_SWAP] = (uint8_t)chance(15); x[BX_ERR] = (uint8_t)chance(12);
        x[BX_SPREAD] = chance(70) ? 0 : rr(1, 8);
        x[BX_SR] = chance(45) ? 0 : rr(6, 54);
        x[BX_THR] = chance(50) ? 127 : rr(30, 120);
        x[BX_CLIP] = rr(80, 127); x[BX_PLUS] = rr(0, 127); x[BX_RES] = rr(0, 90);
        x[BX_PHP] = chance(70) ? 0 : rr(10, 60); x[BX_PLP] = chance(50) ? 127 : rr(70, 126);
        x[BX_POLP] = chance(40) ? 127 : rr(80, 126); x[BX_POHP] = chance(85) ? 0 : rr(10, 50);
        x[BX_HOLD] = 0; x[BX_SIZE] = rr(36, 84); x[BX_SPEED] = rr(70, 127);
        x[BX_LDST] = chance(50) ? BM_OFF : rr(1, NBM - 1); x[BX_LDEP] = chance(50) ? rr(20, 54) : rr(74, 108);
        x[BX_EDST] = chance(60) ? BM_OFF : rr(1, NBM - 1); x[BX_EDEP] = chance(50) ? rr(20, 54) : rr(74, 108);
    }
    /* the pattern: a kick on the downbeats and more, a backbeat with ghosts, scattered mids, busy metal */
    memset(pt->lock, NOLOCK, sizeof pt->lock);
    memset(pt->xstep, 0, sizeof pt->xstep);
    for (s = 0; s < NSTEP; s++) {
        pt->step[0][s] = (uint8_t)((s % 8u == 0u || (s % 4u == 0u && chance(60)) || chance(12)) ? ST_ON | (s == 0u ? ST_ACC : 0u) : 0u);
        pt->step[1][s] = (uint8_t)(chance(s & 1u ? 30 : 15) ? ST_ON | (chance(20) ? ST_ACC : 0u) : 0u);
        pt->step[2][s] = (uint8_t)((s == 4u || s == 12u) ? ST_ON | ST_ACC : chance(10) ? ST_ON : 0u);
        pt->step[3][s] = (uint8_t)(chance(s & 1u ? 55 : 80) ? ST_ON | (s % 4u == 2u && chance(60) ? ST_ACC : 0u) : 0u);
    }
    {   /* the bass's line: a minor pentatonic over the root, the root most of all; accents, slides */
        static const uint8_t SC[6] = {0, 3, 5, 7, 10, 12};
        uint32_t dens = rr(35, 70), prev = 0;
        for (s = 0; s < NSTEP; s++) {
            uint32_t on = chance(s % 4u == 2u ? dens + 25u : s % 4u == 0u ? dens - 10u : dens);
            pt->step[TRK_BASS][s] = 0;
            if (!on) { prev = 0; continue; }
            pt->step[TRK_BASS][s] = (uint8_t)(ST_ON | (chance(20) ? ST_ACC : 0u) | (prev && chance(18) ? ST_SLIDE : 0u));
            pt->lock[TRK_BASS][s][VP_TUNE] = (uint8_t)(P.vp[TRK_BASS][VP_TUNE] + (chance(50) ? 0u : SC[rr(0, 5)]));
            prev = 1;
        }
    }
    for (k = 0; k < 3u; k++) { t = chance(50) ? 3u : rr(1, 2); s = rr(0, 15); if (pt->step[t][s]) pt->xstep[t][s] = (uint8_t)(pt->xstep[t][s] | rr(1, 3)); }
    for (k = 0; k < 2u; k++) { t = rr(1, 3); s = rr(0, 15); if (pt->step[t][s]) pt->xstep[t][s] = (uint8_t)((pt->xstep[t][s] & 7u) | rr(1, NCOND - 1) << 3); }
    say("RANDOM ALL");
}

/* SEL + FX: every effect off at once (the delay's return and feedback, the compressor, the drive, BIT, BIGGER, FAT, RUMBLE, PUMP), again while they are
 * all still off: back as they were */
#define NFXAMT 10u
static uint8_t fx_kept[NFXAMT], fx_kept_ok;
static uint8_t *const FX_AMT[NFXAMT] = {&P.fx[FX_DRET], &P.fx[FX_DFB], &P.fx[FX_CAMT], &P.fx[FX_MDRIVE], &P.bx[BX_MIX], &P.bx[BX_HOLD], &P.fx[FX_BIG], &P.fx[FX_FAT], &P.rum[RM_AMT], &P.rum[RM_PUMP]};
static void fx_all_off(void)
{
    uint32_t i, on = 0;
    for (i = 0; i < NFXAMT; i++) on |= *FX_AMT[i];
    if (!on && fx_kept_ok) { for (i = 0; i < NFXAMT; i++) *FX_AMT[i] = fx_kept[i]; fx_kept_ok = 0; say("FX BACK"); }
    else { for (i = 0; i < NFXAMT; i++) { fx_kept[i] = *FX_AMT[i]; *FX_AMT[i] = 0; } fx_kept_ok = on != 0; say("FX OFF"); }
}

/* ======================================================================== MIDI, tempo, storage */
static uint32_t clk_n, clk_t0, ext_x10, ext_last, ext_run;
static int8_t nudge;                            /* SEL + OCT- / OCT+ held: 4 % slower / faster */
static void set_tempo(void)
{
    uint32_t x10 = (set.sync && ext_x10 && fm1_ms - ext_last < 500u) ? ext_x10 : (uint32_t)P.bpm * 10u;
    if (x10 < 200u) x10 = 200u;
    if (x10 > 4200u) x10 = 4200u;
    if (nudge && !(set.sync && ext_run)) x10 = x10 * (uint32_t)(100 + nudge * 4) / 100u;
    tempo_x10 = x10;
    tempo_inc = x10 * 253624u / 100000u;        /* 4 * 2^24 / (60 * 44100) = 25.3624 per BPM; x10 */
    if (ext_run && fm1_ms - ext_last > 500u) ext_run = 0;
    ext_lock = (uint8_t)(set.sync && ext_run);
}
static uint32_t idle_ok;
/* the MIDI channel of a track: MULTI, one each from CHAN (OMNI: 1) up; SINGLE, the drums on CHAN (OMNI: 10) and the
 * bass on the next */
static uint32_t midi_base(void) { return set.ch ? set.ch - 1u : 0u; }
static uint32_t trk_ch(uint32_t t)
{
    if (set.multi) return (midi_base() + t) % 16u;
    return t == TRK_BASS ? (set.ch ? set.ch % 16u : 0u) : (set.ch ? set.ch - 1u : 9u);
}
/* a drum voice's TUNE for a MIDI note: TUNE spans 4 octaves from the voice's lowest note, a semitone every 127 / 48 */
static uint32_t tune_of_note(uint32_t t, uint32_t n)
{
    int32_t st = clampi((int32_t)n - TUNE_LO[t], 0, 48);
    return (uint32_t)(st * 127 + 47) / 48u;
}
/* a note for a track (the bass: its note; a drum: its TUNE for the note, or NOLOCK): played, recorded, or put on the
 * step held */
static void note_to(uint32_t t, uint32_t vel, uint32_t lockv)
{
    if (held_step >= 0 && t == sel_trk && lockv != NOLOCK) {   /* a step held: the note is its */
        uint32_t s = (uint32_t)held_step;
        int8_t kk = step_key(s);
        P.pat[edit_pat].lock[t][s][VP_TUNE] = (uint8_t)lockv;
        P.pat[edit_pat].step[t][s] |= ST_ON;
        if (kk >= 0) key_turned[kk] = 1;
    }
    if (t == TRK_BASS) trig_note(t, vel, lockv);
    else trig_note(t, vel, lockv == NOLOCK ? 0u : lockv + 1u);
    if (rec_on && playing) live_rec(t, vel, lockv, 1);
}
/* a CC: the eight knobs (16 + 8 a track up; MULTI: 16..23 on each track's channel), ALGO MODE VCF (56 + 3 a track up;
 * MULTI: 56..58) */
static uint8_t cc_seen[NTRK][11];               /* (CC OUT: the values last sent or received) */
static void cc_in(uint32_t t, uint32_t i, uint32_t v)
{
    uint8_t *q = P.vp[t];
    if (i < NKNOB) q[i] = (uint8_t)v;
    else if (i == VP_ALGO) q[i] = (uint8_t)(v * NALGO(t < NDRUM ? t : 0u) / 128u);
    else q[i] = (uint8_t)(v * 3u / 128u);
    cc_seen[t][i] = q[i];
}
static void midi_in(void)
{
    uint8_t st, d1, d2;
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ty = st & 0xF0u, ch = st & 15u;
        /* THRU: on to MIDI out (the clock not, when we send our own) */
        if (set.thru && st >= 0x80u && (st < 0xF0u || ((st == 0xF8u || st >= 0xFAu) && !(set.out & 2u)))) midi_send(st, d1, d2);
        if (st == 0xF8u) {
            if (clk_n % 24u == 0u) {
                if (clk_n) { uint32_t ms = fm1_ms - clk_t0; if (ms) ext_x10 = 600000u / ms; }
                clk_t0 = fm1_ms;
            }
            clk_n++;
            ext_last = fm1_ms;
            if (ext_run) ext_clk++;
            continue;
        }
        if (set.sync && (st == 0xFAu || st == 0xFBu)) { clk_n = 0; ext_clk = 0; ext_run = 1; ext_last = fm1_ms; play_req = 1; continue; }
        if (set.sync && st == 0xFCu) { ext_run = 0; stop_req = 1; continue; }
        if (st >= 0xF0u) continue;
        if (set.multi) {                        /* MULTI: a channel a track, from CHAN up */
            uint32_t t = (ch + 16u - midi_base()) % 16u;
            if (t >= NTRK) continue;
            if (ty == 0x90u && d2) note_to(t, d2, t == TRK_BASS ? (d1 < 12u ? 12u : d1 > 96u ? 96u : d1) : tune_of_note(t, d1));
            else if (ty == 0xB0u && !set.cc_off) {
                if (d1 >= 16u && d1 < 16u + NKNOB) cc_in(t, d1 - 16u, d2);
                else if (d1 >= 56u && d1 < 59u) cc_in(t, VP_ALGO + d1 - 56u, d2);
            }
            continue;
        }
        if (set.ch && ch != set.ch - 1u) continue;
        if (ty == 0x90u && d2) {                /* notes: the voices; the velocity is the level. 48 and up: the bass */
            int t = d1 >= 36u && d1 <= 39u ? (int)d1 - 36 : d1 == 35u ? 0 : d1 == 40u ? 2 : (d1 == 42u || d1 == 44u || d1 == 46u) ? 3 : -1;
            if (d1 >= 48u) note_to(TRK_BASS, d2, d1 - 24u);   /* (two octaves down: C3 plays C1) */
            else if (t >= 0) note_to((uint32_t)t, d2, NOLOCK);
        } else if (ty == 0xB0u && !set.cc_off) {
            if (d1 >= 16u && d1 < 16u + NTRK * NKNOB) cc_in((d1 - 16u) / NKNOB, (d1 - 16u) % NKNOB, d2);   /* CC 16..55 */
            else if (d1 >= 56u && d1 < 56u + NTRK * 3u) cc_in((d1 - 56u) / 3u, VP_ALGO + (d1 - 56u) % 3u, d2);   /* 56..70 */
        }
    }
}
/* CC OUT: a knob (or switch) that changed, by hand or by a kit, sent as its CC. At most 8 a pass: a kit changes up
 * to 55 at once, and the USB queue (64) also carries the notes and the clock; the rest go on the next passes */
static void cc_out(void)
{
    uint32_t t, i, sent = 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < 11u; i++) {
            uint8_t v = P.vp[t][i];
            if (v == cc_seen[t][i]) continue;
            if (set.cc_out && sent >= 8u) return;
            cc_seen[t][i] = v;
            if (!set.cc_out) continue;
            sent++;
            if (i < NKNOB) midi_send(0xB0u | trk_ch(t), set.multi ? 16u + i : 16u + t * NKNOB + i, v);
            else midi_send(0xB0u | trk_ch(t), set.multi ? 56u + i - VP_ALGO : 56u + t * 3u + i - VP_ALGO,
                           i == VP_ALGO ? v * 127u / (NALGO(t < NDRUM ? t : 0u) - 1u) : v * 63u);
        }
}
static void app_idle(void) { if (idle_ok) midi_in(); }

/* a project: as saved (five tracks), or one saved before the bass (0.6 / 0.7 with BIT, 0.5 before it): those load as
 * they were, the bass silent */
static int proj_load(uint32_t slot)
{
    static union { project_t p; project4_t p4; } t;
    if (slot_load(slot, &t.p, sizeof t.p) == 0 && t.p.magic == PROJ_MAGIC) { if (!t.p.rum_ok) RUM_SET(&t.p); P = t.p; return 0; }
    if (slot_load(slot, &t.p4, sizeof t.p4) == 0 && t.p4.magic == PROJ4_MAGIC && t.p4.magic2 == BX_MAGIC) { proj_from4(&P, &t.p4, 1); return 0; }
    if (slot_load(slot, &t.p4, PROJ4_SIZE_V05) == 0 && t.p4.magic == PROJ4_MAGIC) { proj_from4(&P, &t.p4, 0); return 0; }
    return -1;
}

/* ======================================================================== the main loop */
static void section_button(uint32_t sec, uint32_t back)
{
    if (section == sec) {
        uint32_t n = npages(sec);
        page[sec] = (uint8_t)((page[sec] % n + (back ? n - 1u : 1u)) % n);
    }
    section = (uint8_t)sec;
}

static void encoders(void)
{
    int32_t e;
    uint32_t k;
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
        uint32_t n = npages(section);
        page[section] = (uint8_t)((page[section] + (uint32_t)(e > 0 ? 1 : (int32_t)n - 1)) % n);
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) {   /* the voice's algorithm and mode: 9 in a row (V3, V4: 12) */
        uint8_t *q = P.vp[sel_trk];
        uint32_t na = NALGO(sel_trk < NDRUM ? sel_trk : 0u);
        int32_t i = clampi((int32_t)(q[VP_ALGO] % na) * 3 + (int32_t)(q[VP_MODE] % 3u) + e, 0, (int32_t)na * 3 - 1);
        uint32_t eng;
        char s[24], *d;
        q[VP_ALGO] = (uint8_t)(i / 3); q[VP_MODE] = (uint8_t)(i % 3);
        eng = engine_of(sel_trk, q);
        d = put_s(s, ALGO_NAME[eng]); d = put_s(d, " "); put_s(d, MODE_NAME[eng][q[VP_MODE]]);
        say(s);
        if (!playing) trig_push(sel_trk, 100);
    }
    if ((e = fm1_enc_take(ENC_PRESETS)) != 0) {
        char s[24];
        set.slot = (uint8_t)((set.slot + (uint32_t)(e > 0 ? 1 : 7)) & 7u);
        put_u(put_s(s, "SLOT "), set.slot + 1u);
        say(s);
    }
    for (k = 0; k < 4u; k++) {
        pval_t v;
        if ((e = fm1_enc_take(ENC_KNOB1 + k)) == 0) continue;
        if ((fm1_in.buttons >> BTN_REC & 1u) && voice_knob_page()) {   /* REC held + a knob: that knob's locks cleared */
            uint32_t s2, vp = knob_vp(k);
            for (s2 = 0; s2 < NSTEP; s2++) P.pat[edit_pat].lock[sel_trk][s2][vp] = NOLOCK;
            rec_on = rec_before;                /* (the press wasn't a REC on / off) */
            say("KNOB CLEARED");
            continue;
        }
        if (held_step >= 0) {                   /* a step held: its lock, ratchet or condition */
            uint32_t s = (uint32_t)held_step;
            int8_t kk = step_key(s);
            if (kk >= 0) key_turned[kk] = 1;
            if (voice_knob_page()) {
                pval_t kv = knob(k);            /* (its range: the bass's note) */
                uint8_t *l = step_lock(s, knob_vp(k)), base = P.vp[sel_trk][knob_vp(k)];
                int32_t x = (*l == NOLOCK ? base : *l) + e * ((e > 1 || e < -1) && kv.max - kv.min > 60 ? 3 : 1);
                *l = (uint8_t)clampi(x, kv.min, kv.max);
                P.pat[edit_pat].step[sel_trk][s] |= ST_ON;
                if (sel_trk == TRK_BASS && knob_vp(k) == VP_TUNE && !playing) {   /* stopped: hear the note */
                    BA.slide_next = 0;
                    trig_note(TRK_BASS, 100, *l);
                }
            } else if (section == SEC_SEQ && k < 2u) {
                uint8_t *x = &P.pat[edit_pat].xstep[sel_trk][s];
                if (k == 0) *x = (uint8_t)((*x & ~7u) | (uint32_t)clampi((int32_t)X_RAT(*x) + e, 0, 4));
                else *x = (uint8_t)((*x & 7u) | (uint32_t)clampi((int32_t)(X_COND(*x) % NCOND) + e, 0, NCOND - 1) << 3);
                P.pat[edit_pat].step[sel_trk][s] |= ST_ON;
            } else if (section == SEC_SEQ && k == 2u && sel_trk == TRK_BASS) {   /* the bass: SLIDE into this step */
                uint8_t *st = &P.pat[edit_pat].step[sel_trk][s];
                *st = (uint8_t)(e > 0 ? (*st | ST_SLIDE | ST_ON) : (*st & ~ST_SLIDE));
            }
            continue;
        }
        v = knob(k);
        if (!v.p) continue;
        if ((e > 1 || e < -1) && v.max - v.min > 40) e *= 3;   /* fast: bigger steps */
        if (rec_on && playing && voice_knob_page()) {   /* REC: into the step playing now, as a lock */
            uint8_t *l = &P.pat[cur_pat].lock[sel_trk][ui_pos[sel_trk]][knob_vp(k)];
            *l = (uint8_t)clampi((int32_t)(*l == NOLOCK ? *v.p : *l) + e, v.min, v.max);
            V[sel_trk].lk[knob_vp(k)] = *l;     /* (heard now) */
            continue;
        }
        if ((fm1_in.buttons >> BTN_SEL & 1u) && section == SEC_VOICE && sel_trk < NDRUM && vpage() <= 2u) {
            uint32_t t, idx = (uint32_t)(v.p - P.vp[sel_trk]);   /* SEL + a knob: the same knob of every drum voice, by as much */
            for (t = 0; t < NDRUM; t++)            /* (ALGO: each voice's own count, V1 V2 three, V3 V4 four) */
                P.vp[t][idx] = (uint8_t)clampi((int32_t)P.vp[t][idx] + e, v.min, idx == VP_ALGO ? (int32_t)NALGO(t) - 1 : v.max);
            say("ALL VOICES");
            continue;
        }
        if (v.fmt == F_BPM) { P.bpm = (uint16_t)clampi((int32_t)P.bpm + e, v.min, v.max); continue; }
        if (v.fmt == F_PAN) { *v.p = (uint8_t)(int8_t)clampi((int32_t)(int8_t)*v.p + e, v.min, v.max); continue; }
        if (v.fmt == F_ROT) { rotate_track(sel_trk, e); rot_show = (uint8_t)((rot_show + (uint32_t)e) & 15u); continue; }
        *v.p = (uint8_t)clampi((int32_t)*v.p + e, v.min, v.max);
    }
}

static uint32_t set_sig(void)
{
    uint32_t h = 0, i;
    for (i = 0; i < sizeof set; i++) h = h * 33u + ((const uint8_t *)&set)[i];
    return h;
}
/* SYSTEM > RESET (YES, then SAVE): every project slot, user kit and setting erased; slot 1's new project */
static void factory_reset(void)
{
    static const uint32_t none = 0;              /* (a record of 4 bytes: no project, kit or setting loads from it) */
    uint32_t i, bad = 0;
    for (i = 0; i < NSLOT; i++) bad |= (uint32_t)slot_save(i, &none, sizeof none);
    for (i = 0; i < NBLOB; i++) bad |= (uint32_t)blob_save(i, &none, sizeof none);
    memset(&set, 0, sizeof set); set.sync = 1; set.magic = SET_MAGIC;
    bad |= (uint32_t)settings_save(&set, sizeof set);
    proj_default(&P, 0); kit_cur = 0; edit_pat = cur_pat = 0; next_pat = 0xFF; fx_kept_ok = 0;
    sys_reset = 0;
    say(bad ? "RESET FAILED" : "FACTORY RESET");
}

static void app_main(void)
{
    uint32_t prev = 0, k, gs = ~0u, set_dirty = 0, t_set = 0, last_set;
    if (settings_load(&set, sizeof set)) {     /* (saved before 0.9: what they had, the rest off) */
        if (settings_load(&set, SET_SIZE_V08) == 0) memset((uint8_t *)&set + SET_SIZE_V08, 0, sizeof set - SET_SIZE_V08);
        else if (settings_load(&set, SET_SIZE_V07) == 0) memset((uint8_t *)&set + SET_SIZE_V07, 0, sizeof set - SET_SIZE_V07);
    }
    if (set.magic != SET_MAGIC || set.slot > 7u || set.ch > 16u) {
        memset(&set, 0, sizeof set); set.sync = 1; set.magic = SET_MAGIC;
    }
    if (proj_load(set.slot)) proj_default(&P, set.slot);
    kit_cur = set.slot;
    set_tempo();
    last_set = set_sig();
    { uint32_t t; for (t = 0; t < NTRK; t++) memcpy(cc_seen[t], P.vp[t], 11); }   /* (CC OUT: nothing to send at the start) */
    lcd_fill(0, 0, 240, 240, C_BLACK);

    for (;;) {
        uint32_t keys, down, up, b, rel, back, s;
        platform_poll();

        /* ---- keys */
        keys = fm1_in.notes;
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < NKEY; k++) {
            int8_t st = KEY_STEP[k];
            if (down >> k & 1u) {
                key_t0[k] = fm1_ms;
                if (st >= 0) { if (bit_keys()) bit_key((uint32_t)st); else step_down(k, (uint32_t)st); }
                else if (black_trk(k) >= 0) {
                    sel_trk = (uint8_t)black_trk(k);
                    held_step = -1;
                    if (!playing) trig_push(sel_trk, 100);   /* stopped: hear it */
                    else if (rec_on) { trig_push(sel_trk, 100); live_rec(sel_trk, 100, NOLOCK, 0); }   /* REC: play it into the track */
                } else if (black_pat(k) >= 0) select_pattern((uint32_t)black_pat(k));
                else if (k == BK_BANK) { char m[12]; bank = (uint8_t)((bank + 1u) % NBANK); m[0] = 'B'; m[1] = 'A'; m[2] = 'N'; m[3] = 'K'; m[4] = ' '; m[5] = (char)('A' + bank); m[6] = 0; say(m); }
            }
            if ((keys >> k & 1u) && st >= 0 && held_step == st) step_hold(k, (uint32_t)st);
            if (up >> k & 1u) {
                if (st >= 0 && (!bit_keys() || held_step == st)) step_up(k, (uint32_t)st);
                else if (black_pat(k) >= 0 && (uint8_t)black_pat(k) == pat_held) pat_held = 0xFF;
            }
        }

        /* ---- buttons */
        b = fm1_input_edges(&rel);
        back = (fm1_in.buttons >> BTN_SEL) & 1u;
        if (b & (1u << BTN_PLAY)) {
            ext_run = 0;
            if (back && playing) { play_req = 1; say("RESET"); }   /* SEL + PLAY: back to the start, playing on */
            else if (playing) { stop_req = 1; rec_on = 0; } else play_req = 1;
        }
        if (b & (1u << BTN_ARP)) { if (back) random_all(); else tap_tempo(); }
        if (b & (1u << BTN_HOME)) {
            if (back && sel_trk == TRK_BASS) {  /* SEL + HOME, the bass selected: its next sound */
                char m[24];
                bpre_cur = (uint8_t)((bpre_cur + 1u) % NBPRE);
                bass_preset(bpre_cur);
                put_s(put_s(m, "BASS "), BPRE[bpre_cur].name); say(m);
                if (!playing) trig_push(TRK_BASS, 100);
            } else if (back) {                  /* SEL + HOME: the next kit (the voices before kept for SEL + GLO) */
                char m[24];
                memcpy(kit_prev_vp, P.vp, sizeof kit_prev_vp); kit_prev_ok = 1; rnd_prev_ok = 0;
                kit_cur = (uint8_t)((kit_cur + 1u) % NKIT);
                kit_apply(&P, kit_cur);
                put_s(put_s(m, "KIT "), KITS[kit_cur].name); say(m);
            } else { section = SEC_VOICE; page[SEC_VOICE] = 0; }
        }
        if (b & (1u << BTN_EDIT)) section_button(SEC_VOICE, back);
        if (b & (1u << BTN_FX)) { if (back) fx_all_off(); else section_button(SEC_FX, 0); }
        if (b & (1u << BTN_SEQ)) section_button(SEC_SEQ, back);
        if (b & (1u << BTN_GLO)) {
            if (back && rnd_prev_ok) {          /* SEL + GLO after a RANDOM ALL: what was there (again: the random) */
                static snap_t cur;
                snap_take(&cur); snap_put(&rnd_prev); rnd_prev = cur;
                say("RANDOM SWAPPED");
            } else if (back && kit_prev_ok) {   /* SEL + GLO: the voices before the last kit (again: back) */
                uint8_t t[NDRUM][NVP];
                memcpy(t, P.vp, sizeof t); memcpy(P.vp, kit_prev_vp, sizeof t); memcpy(kit_prev_vp, t, sizeof t);
                say("KIT SWAPPED");
            } else section_button(SEC_GLO, back);
        }
        if ((b & (1u << BTN_OCT_DOWN)) && !back) { sel_trk = (uint8_t)((sel_trk + NTRK - 1u) % NTRK); held_step = -1; }
        if ((b & (1u << BTN_OCT_UP)) && !back) { sel_trk = (uint8_t)((sel_trk + 1u) % NTRK); held_step = -1; }
        nudge = !back ? 0 : (fm1_in.buttons >> BTN_OCT_DOWN & 1u) ? -1 : (fm1_in.buttons >> BTN_OCT_UP & 1u) ? 1 : 0;   /* SEL + OCT: nudge */
        if (b & (1u << BTN_ENV)) { P.mute ^= (uint8_t)(1u << sel_trk); say(P.mute >> sel_trk & 1u ? "MUTE" : "UNMUTE"); }
        if (b & (1u << BTN_LFO)) { P.solo ^= (uint8_t)(1u << sel_trk); say(P.solo >> sel_trk & 1u ? "SOLO" : "SOLO OFF"); }
        if (b & (1u << BTN_REC)) {
            if (held_step >= 0) {               /* a step held + REC: its locks, ratchet and condition cleared */
                int8_t kk = step_key((uint32_t)held_step);
                memset(P.pat[edit_pat].lock[sel_trk][held_step], NOLOCK, NKNOB);
                P.pat[edit_pat].xstep[sel_trk][held_step] = 0;
                P.pat[edit_pat].vel[sel_trk][held_step] = 0;
                if (kk >= 0) key_turned[kk] = 1;
                say("STEP CLEARED");
            } else if (back) {                  /* SEL + REC: the track's locks in this pattern cleared; again: all of it */
                static uint32_t clr_t;
                static uint8_t clr_trk = 0xFF, clr_pat;
                pattern_t *pt = &P.pat[edit_pat];
                memset(pt->lock[sel_trk], NOLOCK, sizeof pt->lock[sel_trk]);
                rec_on = 0;
                if (clr_trk == sel_trk && clr_pat == edit_pat && fm1_ms - clr_t < 2000u) {
                    memset(pt->step[sel_trk], 0, NSTEP); memset(pt->xstep[sel_trk], 0, NSTEP); memset(pt->vel[sel_trk], 0, NSTEP);
                    clr_trk = 0xFF;
                    say("TRACK CLEARED");
                } else { clr_trk = sel_trk; clr_pat = edit_pat; clr_t = fm1_ms; say("LOCKS CLEARED"); }
            } else {
                rec_before = rec_on;
                rec_on = (uint8_t)!rec_on;
                if (rec_on && !playing) play_req = 1;
                say(rec_on ? "REC KNOBS" : "REC OFF");
            }
        }
        if ((b & (1u << BTN_SAVE)) && section == SEC_GLO && page[SEC_GLO] % NPAGES[SEC_GLO] == GP_KITS) {   /* the KIT page */
            if (back) kit_load(); else kit_save();
        } else if ((b & (1u << BTN_SAVE)) && section == SEC_GLO && page[SEC_GLO] % NPAGES[SEC_GLO] == GP_SYS) {
            if (!sys_reset) say("RESET: TURN K1 TO YES");   /* SYSTEM: RESET at YES, then SAVE (stopped) */
            else if (playing) say("STOP TO RESET");
            else { factory_reset(); last_set = ~0u; }
        } else if (b & (1u << BTN_SAVE)) {
            char m[24];
            if (back) {
                if (playing) say("STOP TO LOAD");
                else if (proj_load(set.slot)) {
                    proj_default(&P, set.slot); kit_cur = set.slot;
                    put_s(put_s(m, "NEW: KIT "), KITS[kit_cur % NKIT].name); say(m);
                    edit_pat = cur_pat = 0; next_pat = 0xFF; fx_kept_ok = 0;
                } else { put_u(put_s(m, "LOADED S"), set.slot + 1u); say(m); edit_pat = cur_pat = 0; next_pat = 0xFF; fx_kept_ok = 0; }
            } else if (playing) say("STOP TO SAVE");
            else {
                P.magic = PROJ_MAGIC;
                if (slot_save(set.slot, &P, sizeof P)) say("SAVE FAILED");
                else { put_u(put_s(m, "SAVED S"), set.slot + 1u); say(m); set_dirty = 1; t_set = fm1_ms; }
            }
        }
        if (playing && P.chain >= 2u && pat_held == 0xFFu) edit_pat = cur_pat;   /* the chain: show what plays */
        encoders();
        midi_in();
        set_tempo();
        {
            static uint32_t t_cpu;
            if (fm1_ms - t_cpu >= 1000u) { t_cpu = fm1_ms; cpu_pct = audio_us * 100u / 5805u; audio_us = 0; }
        }

        /* ---- MIDI out: the hits */
        {   /* (the drums on their channel; the bass on its own, held until its next note or the stop; see trk_ch) */
            static uint8_t bass_on, bass_ch;
            while (hitq_r != hitq_w) {
                uint32_t n = hitq[hitq_r % 32u];
                hitq_r++;
                if (!(set.out & 1u)) continue;
                if (n & HIT_BASS) {
                    if (bass_on) midi_send(0x80u | bass_ch, bass_on, 0);
                    bass_on = (uint8_t)(n & 127u); bass_ch = (uint8_t)trk_ch(TRK_BASS);
                    midi_send(0x90u | bass_ch, bass_on, 100);
                } else { uint32_t ch = trk_ch(n - 36u < NDRUM ? n - 36u : 0u); midi_send(0x90u | ch, n, 100); midi_send(0x80u | ch, n, 0); }
            }
            if (bass_on && (!playing || !(set.out & 1u))) { midi_send(0x80u | bass_ch, bass_on, 0); bass_on = 0; }
        }
        cc_out();
        {                                       /* MIDI clock out (OUT CLOCK / BOTH): 24 a quarter, start, stop */
            static uint32_t sent, was_playing, t_idle, acc;
            if ((set.out & 2u) && !ext_lock) {
                if (playing && !was_playing) { midi_send(0xFAu, 0, 0); sent = 0; }
                if (!playing && was_playing) midi_send(0xFCu, 0, 0);
                if (playing) {
                    uint32_t due = gstep * 6u + (uint32_t)(((uint64_t)S.frac * 6u) >> 24) + 1u;
                    while (sent < due && due - sent < 48u) { midi_send(0xF8u, 0, 0); sent++; }
                    if (due - sent >= 48u) sent = due;
                } else if (set.clk_always) {    /* OPTIONS > CLOCK ALWAYS: the clock goes on while stopped */
                    acc += (fm1_ms - t_idle) * tempo_x10 * 24u;   /* (a clock: 600000 of these) */
                    if (acc > 600000u * 8u) acc = 600000u * 8u;
                    while (acc >= 600000u) { midi_send(0xF8u, 0, 0); acc -= 600000u; }
                }
            }
            t_idle = fm1_ms;
            was_playing = playing;
        }

        /* ---- the LEDs */
        for (k = 0; k < NKEY; k++) {
            int8_t st = KEY_STEP[k];
            int on = 0, glow = 0;
            if (st >= 0) {
                s = (uint32_t)st;
                on = (P.pat[edit_pat].step[sel_trk][s] & ST_ON) != 0u && ((s - P.start[sel_trk]) & 15u) < (P.len[sel_trk] ? P.len[sel_trk] : 16u);
                if (playing && edit_pat == cur_pat && s == ui_pos[sel_trk]) on = !on;
            } else if (black_trk(k) >= 0) { on = black_trk(k) == (int8_t)sel_trk; glow = 1; }
            else if (black_pat(k) >= 0) { on = black_pat(k) == (int8_t)edit_pat; glow = black_pat(k) == (int8_t)cur_pat; }
            fm1_led_key(KEY_LED(k), on);
            fm1_led_key_glow(KEY_LED(k), glow);
        }
        fm1_led_key(BTN_PLAY, playing && (gstep & 3u) != 3u);
        fm1_led_key(BTN_REC, rec_on);
        fm1_led_key(BTN_HOME, section == SEC_VOICE);
        fm1_led_key(BTN_FX, section == SEC_FX);
        fm1_led_key(BTN_SEQ, section == SEC_SEQ);
        fm1_led_key(BTN_GLO, section == SEC_GLO);
        fm1_led_key(BTN_ENV, P.mute >> sel_trk & 1u);
        fm1_led_key(BTN_LFO, P.solo >> sel_trk & 1u);

        /* ---- the screen: when something changed */
        idle_ok = 1;
        if ((k = screen_sig()) != gs) { gs = k; draw_screen(); }
        idle_ok = 0;

        /* ---- the settings (slot, MIDI) 2 s after a change, when stopped */
        {
            uint32_t sig = set_sig();
            opt_odds_inv = set.odds_inv; opt_mute_snd = set.mute_snd; out_boost = set.boost;
            if (sig != last_set) { last_set = sig; set_dirty = 1; t_set = fm1_ms; }
            if (set_dirty && !playing && fm1_ms - t_set > 2000u) { settings_save(&set, sizeof set); set_dirty = 0; }
        }
    }
}
