/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: a four-voice drum synthesizer for the M-VAVE FM-1. An original work in the spirit of the big hybrid drum
 * machines: four voices with the same eight knobs, three algorithms of three modes each, a drive and a send per voice,
 * a delay, a compressor, a sequencer with ratchets, odds, clocks and knob locks. No code, samples or artwork of any
 * other instrument; every sound is synthesised.
 *
 *   KEYS   white: the 16 steps of the selected track (tap: on / off; hold: accent; held, the knobs edit the step)
 *          black: F#3 V1  G#3 V2  A#3 V3  C#4 V4  (select; stopped: play it)
 *                 F#4 A  G#4 B  A#4 C  C#5 D  (the pattern: queued to the bar; hold one and press another: copy)
 *   a step held: on the voice's SOUND / OUT pages the knobs lock that step's values; on SEQ, K1 RATCHET, K2 CONDITION;
 *          + REC: the step's locks, ratchet and condition cleared
 *   PLAY   start / stop      REC  record the knobs of SOUND / OUT into the steps as they pass (SEL + REC: clear the
 *          track's locks)    HOME  the voice's first page (SEL + HOME: the next kit)   EDIT  its next page
 *   FX     the master section and the LFO (again: the next page; SEL + FX: every effect off, again: back)
 *   SEQ    the track's length, clock, direction, shuffle; tempo, groove, chain     GLO  global (SEL + GLO: the kit before)
 *   ALGORITHM  the voice's algorithm and mode (9)   SELECT the page   K1..K4 the four values   PRESETS the slot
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
#include "perk_fx.c"

#define BLK 32u
static volatile uint32_t audio_us;             /* (the device: the render's time) */
__attribute__((noinline)) static void app_audio(int32_t *out, uint32_t n)
{
    uint32_t off, i;
    int32_t mix[BLK], snd[BLK];
#ifndef DINGHY_HOST
    uint32_t t0 = fm1_ticks(), us;
#endif
    for (off = 0; off + BLK <= n; off += BLK) {
        for (i = 0; i < BLK; i++) mix[i] = snd[i] = 0;
        seq_tick(BLK);
        voices_render(mix, snd, BLK);
        for (i = 0; i < BLK; i++) { mix[i] = MUL15(mix[i], 21000); snd[i] = MUL15(snd[i], 21000); }   /* four voices' headroom */
        fx_render(mix, snd, out + 2u * off, BLK);
    }
#ifndef DINGHY_HOST
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;   /* the GLOBAL page shows the worst of each second */
    if (us > audio_us) audio_us = us;
#endif
}

/* ======================================================================== kits and the project */
/* a kit: per voice TUNE DECAY P1 P2  CUT DRIVE SEND LEVEL  ALGO MODE VCF; then the delay's time and return */
#define NKIT 8u
typedef struct { const char *name; uint8_t v[NTRK][11]; uint8_t dtime, dret, drange; } kit_t;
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
};
static uint8_t kit_cur, kit_prev_vp[NTRK][NVP], kit_prev_ok;

static void kit_apply(project_t *p, uint32_t k)
{
    const kit_t *K = &KITS[k % NKIT];
    uint32_t t, i;
    for (t = 0; t < NTRK; t++) {
        for (i = 0; i < 11u; i++) p->vp[t][i] = K->v[t][i];
        for (i = 0; i < NKNOB; i++) p->ldep[t][i] = LDEP_0;
    }
    p->fx[FX_DTIME] = K->dtime; p->fx[FX_DRET] = K->dret; p->fx[FX_DRANGE] = K->drange;
}

static void proj_default(project_t *p, uint32_t slot)
{
    /* the demo (A1..A4): four to the floor, broken, rolling, sparse. x on, X accent; r a ratchet x3, h every other pass */
    static const char *const PAT[4][NTRK] = {
        {"X...x...X...x...", "..x...x...x..x.x", "....X.......X...", "x.x.X.x.x.x.X.xx"},
        {"X.....x...X..x..", "...x.....x....x.", "....X..x....X...", "xxXxxxXxxxXxxxXx"},
        {"X...x...X...x.x.", "x..x..x..h..x..x", "....X...x...X..r", "..X...X...X...X."},
        {"X.........x.....", "........x.......", "........X.......", "x...x...x...x..."},
    };
    static const uint8_t FX0[NFX] = {70, 50, 1, 0,  20, 10, 70, 0,  80, 50, 60, 30,  0, 110, 0, 0,  LS_SINE, 64, 1, 0};
    uint32_t a, t, s;
    for (a = 0; a < sizeof *p; a++) ((uint8_t *)p)[a] = 0;
    for (a = 0; a < NPAT; a++) memset(p->pat[a].lock, NOLOCK, sizeof p->pat[a].lock);
    for (a = 0; a < 4u; a++)
        for (t = 0; t < NTRK; t++)
            for (s = 0; s < NSTEP; s++) {
                char c = PAT[a][t][s];
                p->pat[a].step[t][s] = (uint8_t)(c == 'x' || c == 'r' || c == 'h' ? ST_ON : c == 'X' ? (ST_ON | ST_ACC) : 0u);
                p->pat[a].xstep[t][s] = (uint8_t)(c == 'r' ? 2u : c == 'h' ? (C_1_2 << 3) : 0u);
            }
    for (t = 0; t < NTRK; t++) { p->len[t] = 16; p->clk[t] = CLK_X1; }
    for (a = 0; a < NFX; a++) p->fx[a] = FX0[a];
    kit_apply(p, slot);
    p->bpm = 128;
    p->chain = 1;
    p->magic = PROJ_MAGIC;
}

static struct { uint8_t slot, ch, out, sync; uint32_t magic; } set;
#define SET_MAGIC 0x5053u

/* ======================================================================== the parameters on the screen */
enum { F_NUM, F_DECAY, F_HZ, F_LIST, F_PCT, F_PLAIN, F_OMNI, F_DTIME, F_RAT, F_LRATE, F_BIP, F_CHAIN, F_STEP, F_KIT };
typedef struct { uint8_t *p; const char *name; int32_t min, max; uint8_t fmt; const char *const *list; } pval_t;

static const char *const TRK_NAME[NTRK] = {"V1", "V2", "V3", "V4"};
static const uint16_t TRK_COL[NTRK] = {RGB(255, 90, 50), RGB(255, 196, 40), RGB(70, 210, 255), RGB(190, 120, 255)};
#define C_BOLT RGB(255, 226, 60)
#define C_GREY RGB(120, 120, 130)
#define C_DARK RGB(34, 34, 40)
#define C_REC RGB(255, 60, 60)

static const char *const L_VCF[] = {"LP", "BP", "HP"};
static const char *const L_ALGO_N[] = {"1", "2", "3"};
static const char *const L_RANGE[] = {"SHORT", "LONG"};
static const char *const L_TONE[] = {"DARK", "BRIGHT"};
static const char *const L_OUT[] = {"OFF", "NOTES", "CLOCK", "BOTH"};
static const char *const L_SYNC[] = {"INT", "MIDI"};
static const char *const L_CLK[NCLK] = {"/8", "/4", "/3", "/2", "x3/4", "x1", "x3/2", "x2", "x3", "x4", "x8"};
static const char *const L_DIR[] = {"FWD", "REV", "PING", "RND"};
static const char *const L_GROOVE[] = {"OFF", "A", "B", "C", "RND"};
static const char *const L_COND[NCOND] = {"ALWAYS", "1/2", "1/3", "1/4", "1/8", "2/3", "3/4", "4/5", "7/8", "10%", "25%", "50%", "90%"};
static const char *const L_LSHAPE[NLS] = {"SINE", "RAMP", "TRI", "PULSE", "DDSAW", "SAW", "RANDOM"};
static const char *const L_KNOB[NKNOB] = {"TUNE", "DECAY", "P1", "P2", "CUTOFF", "DRIVE", "SEND", "LEVEL"};
static const char *const L_LSYNC[] = {"FREE", "SYNC"};
static const char *const L_LLEN[7] = {"1/8 BAR", "1/4 BAR", "1/2 BAR", "1 BAR", "2 BARS", "4 BARS", "8 BARS"};

static uint8_t sel_trk, edit_pat, section, page[4], rec_on, rec_before, lfo_tgt, kit_sel, bank;
static int8_t held_step = -1;                   /* a white key held: the knobs edit that step */
enum { SEC_VOICE, SEC_FX, SEC_SEQ, SEC_GLO };
static const uint8_t NPAGES[4] = {4, 5, 3, 2};
static const char *const VOICE_PG[4] = {"SOUND", "OUT", "SWITCH", "LFO"};
static const char *const FX_PG[5] = {"DELAY", "DELAY MOD", "COMP", "MASTER", "LFO"};
static const char *const SEQ_PG[3] = {"LOOP", "FEEL", "TEMPO"};
static uint32_t cpu_pct;
static uint8_t step_tmp;                        /* (the held step's lock as the knob found it: NOLOCK, none) */

static pval_t pv(uint8_t *p, const char *name, int32_t min, int32_t max, uint8_t fmt, const char *const *list)
{
    pval_t v;
    v.p = p; v.name = name; v.min = min; v.max = max; v.fmt = fmt; v.list = list;
    return v;
}
static int voice_knob_page(void) { return section == SEC_VOICE && page[SEC_VOICE] % 4u <= 1u; }
static uint32_t knob_vp(uint32_t k) { return page[SEC_VOICE] % 4u == 0u ? k : 4u + k; }   /* (voice_knob_page) */

static pval_t knob(uint32_t k)
{
    uint8_t *q = P.vp[sel_trk];
    uint32_t e = engine_of(sel_trk, q);
    switch (section) {
    case SEC_VOICE:
        switch (page[SEC_VOICE] % 4u) {
        case 0: {
            const char *n = k == 0 ? "TUNE" : k == 1 ? "DECAY" : P_NAME[e][k - 2u];
            return pv(&q[k], n, 0, 127, k == 1 ? F_DECAY : F_NUM, 0);
        }
        case 1: {
            static const char *const N[4] = {"CUTOFF", "DRIVE", "SEND", "LEVEL"};
            return pv(&q[4u + k], N[k], 0, 127, k == 0 ? F_HZ : F_NUM, 0);
        }
        case 2:
            if (k == 0) return pv(&q[VP_ALGO], "ALGO", 0, 2, F_LIST, L_ALGO_N);
            if (k == 1) return pv(&q[VP_MODE], "MODE", 0, 2, F_LIST, L_ALGO_N);
            if (k == 2) return pv(&q[VP_VCF], "VCF", 0, 2, F_LIST, L_VCF);
            return pv(0, "", 0, 0, F_NUM, 0);
        default:
            if (k == 0) return pv(&lfo_tgt, "LFO>", 0, NKNOB - 1, F_LIST, L_KNOB);
            if (k == 1) { if (!P.ldep[sel_trk][lfo_tgt]) P.ldep[sel_trk][lfo_tgt] = LDEP_0; return pv(&P.ldep[sel_trk][lfo_tgt], "DEPTH", 1, 127, F_BIP, 0); }
            return pv(0, "", 0, 0, F_NUM, 0);
        }
    case SEC_FX:
        switch (page[SEC_FX] % 5u) {
        case 0:
            if (k == 0) return pv(&P.fx[FX_DTIME], "TIME", 0, 127, F_DTIME, 0);
            if (k == 1) return pv(&P.fx[FX_DFB], "FDBK", 0, 127, F_PCT, 0);
            if (k == 2) return pv(&P.fx[FX_DRANGE], "RANGE", 0, 1, F_LIST, L_RANGE);
            return pv(&P.fx[FX_DTONE], "TONE", 0, 1, F_LIST, L_TONE);
        case 1:
            if (k == 0) return pv(&P.fx[FX_DRATE], "RATE", 0, 127, F_NUM, 0);
            if (k == 1) return pv(&P.fx[FX_DDEPTH], "DEPTH", 0, 127, F_NUM, 0);
            if (k == 2) return pv(&P.fx[FX_DRET], "LEVEL", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        case 2: {
            static const uint8_t I[4] = {FX_CTHR, FX_CAMT, FX_CREL, FX_CGAIN};
            static const char *const N[4] = {"THRESH", "AMOUNT", "RELEAS", "GAIN"};
            return pv(&P.fx[I[k]], N[k], 0, 127, F_NUM, 0);
        }
        case 3:
            if (k == 0) return pv(&P.fx[FX_MDRIVE], "DRIVE", 0, 127, F_NUM, 0);
            if (k == 1) return pv(&P.fx[FX_VOL], "VOLUME", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        default:
            if (k == 0) return pv(&P.fx[FX_LSHAPE], "SHAPE", 0, NLS - 1, F_LIST, L_LSHAPE);
            if (k == 1) return pv(&P.fx[FX_LRATE], "RATE", 0, 127, F_LRATE, 0);
            if (k == 2) return pv(&P.fx[FX_LSYNC], "SYNC", 0, 1, F_LIST, L_LSYNC);
            return pv(&P.fx[FX_LLEVEL], "LEVEL", 0, 127, F_NUM, 0);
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
            return pv(0, "", 0, 0, F_NUM, 0);
        default:
            if (k == 0) return pv(&P.bpm, "BPM", 40, 250, F_PLAIN, 0);
            if (k == 1) return pv(&P.chain, "CHAIN", 1, NPAT, F_CHAIN, 0);
            if (k == 2) return pv(&P.glide, "GLIDE", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        }
    default:
        if (page[SEC_GLO] % 2u) {
            if (k == 0) return pv(&kit_sel, "KIT", 0, 2 * NKIT - 1, F_KIT, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        }
        if (k == 0) return pv(&P.bpm, "BPM", 40, 250, F_PLAIN, 0);
        if (k == 1) return pv(&set.ch, "CHAN", 0, 16, F_OMNI, 0);
        if (k == 2) return pv(&set.out, "OUT", 0, 3, F_LIST, L_OUT);
        return pv(&set.sync, "SYNC", 0, 1, F_LIST, L_SYNC);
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
static void fmt_val(const pval_t *v, char *d)
{
    uint32_t x = *v->p;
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
    case F_KIT: if (x < NKIT) put_s(d, KITS[x].name); else put_u(put_s(d, "USER "), x - NKIT + 1u); break;
    case F_LRATE:
        if (P.fx[FX_LSYNC]) put_s(d, L_LLEN[x * 7u / 128u]);
        else { uint32_t c = (9739u + x * x * 120u) * 100u / 97391u; d = put_u(d, c / 100u); *d++ = '.'; put_s(put_u(d, c / 10u % 10u), "Hz"); }
        break;
    default: put_u(d, x); break;
    }
}

static char msg[24];
static uint32_t msg_until;
static void say(const char *s) { put_s(msg, s); msg_until = fm1_ms + 1400u; }
static char *pat_name(char *d, uint32_t p) { *d++ = (char)('A' + p / 4u % 4u); *d++ = (char)('1' + p % 4u); *d = 0; return d; }

/* ======================================================================== the screen */
#define KNOB_Y 197
#define GRID_Y 52
#define ROW_H 34
static uint16_t col_scale(uint16_t c, uint32_t pct)
{
    uint32_t r = (c >> 11) * pct / 100u, g = ((c >> 5) & 63u) * pct / 100u, b = (c & 31u) * pct / 100u;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static uint16_t col_mix(uint16_t c, uint16_t d, uint32_t pct)
{
    uint32_t r = ((c >> 11) * (100u - pct) + (d >> 11) * pct) / 100u;
    uint32_t g = (((c >> 5) & 63u) * (100u - pct) + ((d >> 5) & 63u) * pct) / 100u;
    uint32_t b = ((c & 31u) * (100u - pct) + (d & 31u) * pct) / 100u;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static void knob_cell(uint32_t k, const char *name, const char *val, int32_t frac64, uint16_t tint, uint16_t vcol)
{
    int32_t x0 = (int32_t)k * 60, w;
    w = text_w(&FONT_S, name);
    cv_text(x0 + 30 - w / 2, KNOB_Y, &FONT_S, name, C_GREY);
    w = text_w(&FONT_S, val);
    cv_text(x0 + 30 - w / 2, KNOB_Y + 17, &FONT_S, val, vcol);
    cv_rect(x0 + 5, KNOB_Y + 36, 50, 3, C_DARK);
    if (frac64 > 0) cv_rect(x0 + 5, KNOB_Y + 36, frac64 * 50 / 64, 3, tint);
}
static int step_locked(uint32_t p, uint32_t t, uint32_t s)
{
    uint32_t i;
    for (i = 0; i < NKNOB; i++) if (P.pat[p].lock[t][s][i] != NOLOCK) return 1;
    return 0;
}

static void draw_screen(void)
{
    uint32_t strip, t, s, k;
    char a[40], b[24];
    uint16_t tint = TRK_COL[sel_trk];
    for (strip = 0; strip < 3u; strip++) {
        uint32_t y0 = strip * 80u;
        cv_begin(240, 80, C_BLACK);
        cv_oy = -(int32_t)y0;
        /* ---- the top: slot and pattern, where we are (or a message), the tempo */
        {
            char *d = put_s(a, "S");
            d = put_u(d, set.slot + 1u);
            *d++ = ' '; d = pat_name(d, playing ? cur_pat : edit_pat);
            if (next_pat < NPAT) { *d++ = '>'; d = pat_name(d, next_pat); }
            else if (playing && edit_pat != cur_pat) { *d++ = '/'; d = pat_name(d, edit_pat); }
            *d = 0;
            cv_text(3, 0, &FONT_S, a, C_GREY);
            put_u(a, P.bpm);
            cv_text(237 - text_w(&FONT_S, a), 0, &FONT_S, a, rec_on ? C_REC : C_GREY);
            if (fm1_ms < msg_until) { cv_text(120 - text_w(&FONT_S, msg) / 2, 0, &FONT_S, msg, C_BOLT); }
            else {
                d = a;
                if (rec_on) d = put_s(d, "REC ");
                if (section == SEC_VOICE) { d = put_s(d, TRK_NAME[sel_trk]); d = put_s(d, " "); d = put_s(d, VOICE_PG[page[0] % 4u]); }
                else if (section == SEC_FX) d = put_s(d, FX_PG[page[1] % 5u]);
                else if (section == SEC_SEQ) { d = put_s(d, SEQ_PG[page[2] % 3u]); if (page[2] % 3u < 2u) { d = put_s(d, " "); d = put_s(d, TRK_NAME[sel_trk]); } }
                else if (page[SEC_GLO] % 2u) d = put_s(d, "KIT  SAVE / SEL+SAVE");
                else { d = put_s(d, "GLOBAL CPU "); d = put_u(d, cpu_pct); put_s(d, "%"); }
                cv_text(120 - text_w(&FONT_S, a) / 2, 0, &FONT_S, a, rec_on ? C_REC : section == SEC_VOICE ? tint : C_WHITE);
            }
        }
        /* ---- the voice (its algorithm and mode) or the held step */
        {
            const uint8_t *q = P.vp[sel_trk];
            uint32_t e = engine_of(sel_trk, q);
            char *d = put_s(a, TRK_NAME[sel_trk]);
            d = put_s(d, "  ");
            if (held_step >= 0) {
                uint32_t x = P.pat[edit_pat].xstep[sel_trk][held_step];
                d = put_s(d, "STEP "); d = put_u(d, (uint32_t)held_step + 1u);
                if (X_RAT(x)) { d = put_s(d, "  x"); d = put_u(d, X_RAT(x) + 1u); }
                if (X_COND(x)) { d = put_s(d, "  "); d = put_s(d, L_COND[X_COND(x) % NCOND]); }
                if (step_locked(edit_pat, sel_trk, (uint32_t)held_step)) put_s(d, "  LOCK");
            } else { d = put_s(d, ALGO_NAME[e]); d = put_s(d, " / "); put_s(d, MODE_NAME[e][q[VP_MODE] % 3u]); }
            cv_text(120 - text_w(&FONT_S, a) / 2, 24, &FONT_S, a, held_step >= 0 ? C_BOLT : tint);
            cv_rect(20, 44, 200, 1, col_scale(tint, 40));
        }
        /* ---- the grid: four tracks of 16; a white top: accent, notches: ratchet, a dot: a condition, a corner: locks */
        for (t = 0; t < NTRK; t++) {
            int32_t y = GRID_Y + (int32_t)(t * ROW_H);
            uint32_t len = P.len[t] ? P.len[t] : 16u, sel = t == sel_trk, live = trk_live(t);
            uint16_t base = live ? TRK_COL[t] : RGB(110, 110, 110);
            if (y + ROW_H < (int32_t)y0 || y > (int32_t)y0 + 80) continue;
#define OUT_LOOP(s) (((s) - P.start[t]) & 15u) >= len
            if (sel) cv_rect(0, y, 4, ROW_H - 6, base);
            for (s = 0; s < NSTEP; s++) {
                uint32_t st = P.pat[edit_pat].step[t][s], x = P.pat[edit_pat].xstep[t][s], r;
                int32_t xx = 8 + (int32_t)s * 14;
                uint16_t c;
                if (OUT_LOOP(s)) c = RGB(14, 14, 16);
                else if (st & ST_ON) c = col_scale(base, sel ? 100u : 70u);
                else c = col_scale(base, (s & 3u) == 0u ? (sel ? 30u : 20u) : (sel ? 18u : 11u));
                if (playing && edit_pat == cur_pat && s == ui_pos[t]) c = col_mix(c, C_WHITE, 60);
                if (sel && (int32_t)s == held_step) c = col_mix(c, C_BOLT, 50);
                cv_rect(xx, y, 12, ROW_H - 6, c);
                if (OUT_LOOP(s)) continue;
                if ((st & ST_ON) && (st & ST_ACC)) cv_rect(xx, y, 12, 4, C_WHITE);
                for (r = 0; r < X_RAT(x); r++) cv_rect(xx + 1 + (int32_t)r * 3, y + ROW_H - 10, 2, 3, C_BLACK);
                if (X_COND(x)) cv_rect(xx + 4, y + 11, 4, 4, C_BLACK);
                if (step_locked(edit_pat, t, s)) cv_rect(xx + 8, y + 5, 4, 4, C_BOLT);
            }
        }
        /* ---- the knobs (a step held: the step's; a locked value in yellow) */
        for (k = 0; k < 4u; k++) {
            pval_t v = held_step >= 0 ? step_knob(k, (uint32_t)held_step) : knob(k);
            uint16_t vc = C_WHITE;
            if (!v.p) continue;
            if (held_step >= 0 && voice_knob_page()) vc = step_tmp == NOLOCK ? C_GREY : C_BOLT;
            fmt_val(&v, b);
            knob_cell(k, v.name, b, v.max > v.min ? ((int32_t)*v.p - v.min) * 64 / (v.max - v.min) : 0, section == SEC_VOICE ? tint : C_BOLT, vc);
        }
        cv_oy = 0;
        cv_blit(0, y0);
    }
}

static uint32_t screen_sig(void)
{
    uint32_t h = section * 31u + page[section] * 7u + sel_trk * 131u + edit_pat * 17u + cur_pat * 19u + next_pat * 23u +
                 playing * 29u + set.slot * 37u + P.bpm * 41u + P.mute * 43u + P.solo * 47u + rec_on * 53u +
                 (uint32_t)(held_step + 1) * 59u + (fm1_ms < msg_until ? msg_until : 0u) * 977u +
                 (section == SEC_GLO ? cpu_pct * 7919u : 0u);
    uint32_t i, k;
    for (i = 0; i < NTRK * NSTEP; i++) {
        uint32_t t = i / NSTEP, s = i % NSTEP;
        h = h * 31u + P.pat[edit_pat].step[t][s] + P.pat[edit_pat].xstep[t][s] * 7u + (uint32_t)step_locked(edit_pat, t, s) * 3u;
    }
    for (i = 0; i < NTRK; i++) h = h * 31u + P.len[i] + (playing ? ui_pos[i] * 1000u : 0u);
    for (i = 0; i < NVP; i++) h = h * 33u + P.vp[sel_trk][i];
    for (k = 0; k < 4u; k++) { pval_t v = held_step >= 0 ? step_knob(k, (uint32_t)held_step) : knob(k); h = h * 33u + (v.p ? *v.p : 0u); }
    for (i = 0; i < NFX; i++) h = h * 33u + P.fx[i];
    return h;
}

/* ======================================================================== the keys */
#define NKEY 27u
static const int8_t KEY_STEP[NKEY] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
enum { BK_V1 = 1, BK_V2 = 3, BK_V3 = 5, BK_V4 = 8, BK_A = 13, BK_B = 15, BK_C = 18, BK_D = 20, BK_BANK = 22 };
static int8_t black_trk(uint32_t k) { return k == BK_V1 ? 0 : k == BK_V2 ? 1 : k == BK_V3 ? 2 : k == BK_V4 ? 3 : -1; }
static int8_t black_pat(uint32_t k)            /* the pattern keys: 1..4 of the bank */
{
    int i = k == BK_A ? 0 : k == BK_B ? 1 : k == BK_C ? 2 : k == BK_D ? 3 : -1;
    return (int8_t)(i < 0 ? -1 : (int)bank * 4 + i);
}

static uint32_t key_t0[NKEY];
static uint8_t key_long[NKEY], key_off[NKEY], key_turned[NKEY];
static uint8_t key_trk[NKEY];                   /* (the track a step key was pressed on: let go on another, nothing) */

static int8_t step_key(uint32_t s);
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
    if (key_off[k] && !key_turned[k] && key_trk[k] == sel_trk) P.pat[edit_pat].step[sel_trk][s] = 0;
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
    if (playing) next_pat = (uint8_t)p;
    else cur_pat = (uint8_t)p;
}

/* live recording (REC, playing): a voice key or a MIDI note puts a hit on the nearest step of its track, in the
 * pattern playing. Late in a step it goes on the next one (forward tracks), which then doesn't play it twice. */
static void live_rec(uint32_t t, uint32_t vel)
{
    trk_t *k = &S.t[t];
    uint32_t len = P.len[t] ? P.len[t] : 16u, s = k->pos;
    if (k->frac >= Q24 / 2u && P.dir[t] == DIR_FWD) {
        s = (P.start[t] + (k->idx + 1u >= len ? 0u : k->idx + 1u)) & 15u;
        k->skip = 1;
    }
    P.pat[cur_pat % NPAT].step[t][s] = (uint8_t)(ST_ON | (vel >= 110u ? ST_ACC : 0u));
}

/* ARP: tap tempo (the average of the last taps, a new count after 2 s) */
static uint32_t tap_t, tap_n, tap_sum;
static void tap_tempo(void)
{
    uint32_t dt = fm1_ms - tap_t;
    char m[24];
    tap_t = fm1_ms;
    if (dt > 2000u || dt < 120u) { tap_n = 0; tap_sum = 0; say("TAP"); return; }
    tap_sum += dt; tap_n++;
    if (tap_n > 4u) { tap_sum = tap_sum * 3u / 4u; tap_n = 3u; }   /* (the last few count) */
    P.bpm = (uint8_t)clampi((int32_t)(60000u * tap_n / tap_sum), 40, 250);
    put_u(put_s(m, "TAP "), P.bpm); say(m);
}

/* the KIT page: SAVE keeps the four voices (and the master section) as a user kit; SEL + SAVE loads the kit chosen */
static void kit_save(void)
{
    static ukit_t u;
    char m[24];
    if (kit_sel < NKIT) { say("PICK A USER KIT"); return; }
    memcpy(u.vp, P.vp, sizeof u.vp); memcpy(u.ldep, P.ldep, sizeof u.ldep); memcpy(u.fx, P.fx, sizeof u.fx);
    u.magic = KIT_MAGIC;
    if (blob_save(kit_sel - NKIT, &u, sizeof u)) say("SAVE FAILED");
    else { put_u(put_s(m, "SAVED USER "), kit_sel - NKIT + 1u); say(m); }
}
static void kit_load(void)
{
    static ukit_t u;
    char m[24];
    memcpy(kit_prev_vp, P.vp, sizeof kit_prev_vp); kit_prev_ok = 1;
    if (kit_sel < NKIT) { kit_apply(&P, kit_sel); kit_cur = kit_sel; put_s(put_s(m, "KIT "), KITS[kit_sel].name); say(m); return; }
    if (blob_load(kit_sel - NKIT, &u, sizeof u) || u.magic != KIT_MAGIC) { say("EMPTY KIT"); return; }
    memcpy(P.vp, u.vp, sizeof u.vp); memcpy(P.ldep, u.ldep, sizeof u.ldep); memcpy(P.fx, u.fx, sizeof u.fx);
    put_u(put_s(m, "LOADED USER "), kit_sel - NKIT + 1u); say(m);
}

/* SEL + FX: every effect off at once (the delay's return and feedback, the compressor, the drive), again while they are
 * all still off: back as they were */
static uint8_t fx_kept[4], fx_kept_ok;
static uint8_t *const FX_AMT[4] = {&P.fx[FX_DRET], &P.fx[FX_DFB], &P.fx[FX_CAMT], &P.fx[FX_MDRIVE]};
static void fx_all_off(void)
{
    uint32_t i, on = 0;
    for (i = 0; i < 4u; i++) on |= *FX_AMT[i];
    if (!on && fx_kept_ok) { for (i = 0; i < 4u; i++) *FX_AMT[i] = fx_kept[i]; fx_kept_ok = 0; say("FX BACK"); }
    else { for (i = 0; i < 4u; i++) { fx_kept[i] = *FX_AMT[i]; *FX_AMT[i] = 0; } fx_kept_ok = on != 0; say("FX OFF"); }
}

/* ======================================================================== MIDI, tempo, storage */
static uint32_t clk_n, clk_t0, ext_x10, ext_last, ext_run;
static int8_t nudge;                            /* SEL + OCT- / OCT+ held: 4 % slower / faster */
static void set_tempo(void)
{
    uint32_t x10 = (set.sync && ext_x10 && fm1_ms - ext_last < 500u) ? ext_x10 : (uint32_t)P.bpm * 10u;
    if (x10 < 200u) x10 = 200u;
    if (nudge && !(set.sync && ext_run)) x10 = x10 * (uint32_t)(100 + nudge * 4) / 100u;
    tempo_inc = x10 * 253624u / 100000u;        /* 4 * 2^24 / (60 * 44100) = 25.3624 per BPM; x10 */
    if (ext_run && fm1_ms - ext_last > 500u) ext_run = 0;
    ext_lock = (uint8_t)(set.sync && ext_run);
}
static uint32_t idle_ok;
static void midi_in(void)
{
    uint8_t st, d1, d2;
    while (midi_get(&st, &d1, &d2)) {
        uint32_t ty = st & 0xF0u;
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
        if (set.ch && (st & 15u) != set.ch - 1u) continue;
        if (ty == 0x90u && d2) {                /* notes: the voices; the velocity is the level */
            int t = d1 >= 36u && d1 <= 39u ? (int)d1 - 36 : d1 == 35u ? 0 : d1 == 40u ? 2 : (d1 == 42u || d1 == 44u || d1 == 46u) ? 3 : -1;
            if (t >= 0) { trig_push((uint32_t)t, d2); if (rec_on && playing) live_rec((uint32_t)t, d2); }
        } else if (ty == 0xB0u && d1 >= 16u && d1 < 16u + NTRK * NKNOB) {   /* CC 16..47: V1's eight knobs, V2's, ... */
            P.vp[(d1 - 16u) / NKNOB][(d1 - 16u) % NKNOB] = (uint8_t)(d2 > 127u ? 127u : d2);
        }
    }
}
static void app_idle(void) { if (idle_ok) midi_in(); }

static int proj_load(uint32_t slot)
{
    static project_t t;
    if (slot_load(slot, &t, sizeof t) || t.magic != PROJ_MAGIC) return -1;
    P = t;
    return 0;
}

/* ======================================================================== the main loop */
static void section_button(uint32_t sec, uint32_t back)
{
    if (section == sec) {
        uint32_t n = NPAGES[sec];
        page[sec] = (uint8_t)((page[sec] % n + (back ? n - 1u : 1u)) % n);
    }
    section = (uint8_t)sec;
}

static void encoders(void)
{
    int32_t e;
    uint32_t k;
    if ((e = fm1_enc_take(ENC_SELECT)) != 0) {
        uint32_t n = NPAGES[section];
        page[section] = (uint8_t)((page[section] + (uint32_t)(e > 0 ? 1 : (int32_t)n - 1)) % n);
    }
    if ((e = fm1_enc_take(ENC_ALGORITHM)) != 0) {   /* the voice's algorithm and mode: 9 in a row */
        uint8_t *q = P.vp[sel_trk];
        int32_t i = clampi((int32_t)(q[VP_ALGO] % 3u) * 3 + (int32_t)(q[VP_MODE] % 3u) + e, 0, 8);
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
                uint8_t *l = step_lock(s, knob_vp(k)), base = P.vp[sel_trk][knob_vp(k)];
                int32_t x = (*l == NOLOCK ? base : *l) + e * ((e > 1 || e < -1) ? 3 : 1);
                *l = (uint8_t)clampi(x, 0, 127);
                P.pat[edit_pat].step[sel_trk][s] |= ST_ON;
            } else if (section == SEC_SEQ && k < 2u) {
                uint8_t *x = &P.pat[edit_pat].xstep[sel_trk][s];
                if (k == 0) *x = (uint8_t)((*x & ~7u) | (uint32_t)clampi((int32_t)X_RAT(*x) + e, 0, 4));
                else *x = (uint8_t)((*x & 7u) | (uint32_t)clampi((int32_t)(X_COND(*x) % NCOND) + e, 0, NCOND - 1) << 3);
                P.pat[edit_pat].step[sel_trk][s] |= ST_ON;
            }
            continue;
        }
        v = knob(k);
        if (!v.p) continue;
        if ((e > 1 || e < -1) && v.max - v.min > 40) e *= 3;   /* fast: bigger steps */
        if (rec_on && playing && voice_knob_page()) {   /* REC: into the step playing now, as a lock */
            uint8_t *l = &P.pat[cur_pat].lock[sel_trk][ui_pos[sel_trk]][knob_vp(k)];
            *l = (uint8_t)clampi((int32_t)(*l == NOLOCK ? *v.p : *l) + e, 0, 127);
            V[sel_trk].lk[knob_vp(k)] = *l;     /* (heard now) */
            continue;
        }
        if ((fm1_in.buttons >> BTN_SEL & 1u) && section == SEC_VOICE && page[SEC_VOICE] % 4u <= 2u) {
            uint32_t t, idx = (uint32_t)(v.p - P.vp[sel_trk]);   /* SEL + a knob: the same knob of every voice, by as much */
            for (t = 0; t < NTRK; t++) P.vp[t][idx] = (uint8_t)clampi((int32_t)P.vp[t][idx] + e, v.min, v.max);
            say("ALL VOICES");
            continue;
        }
        *v.p = (uint8_t)clampi((int32_t)*v.p + e, v.min, v.max);
    }
}

static void app_main(void)
{
    uint32_t prev = 0, k, gs = ~0u, set_dirty = 0, t_set = 0, last_set;
    if (settings_load(&set, sizeof set) || set.magic != SET_MAGIC || set.slot > 7u || set.ch > 16u) {
        set.slot = 0; set.ch = 0; set.out = 0; set.sync = 1; set.magic = SET_MAGIC;
    }
    if (proj_load(set.slot)) proj_default(&P, set.slot);
    kit_cur = set.slot;
    set_tempo();
    last_set = set.slot | set.ch << 4 | set.out << 9 | set.sync << 10;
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
                if (st >= 0) step_down(k, (uint32_t)st);
                else if (black_trk(k) >= 0) {
                    sel_trk = (uint8_t)black_trk(k);
                    held_step = -1;
                    if (!playing) trig_push(sel_trk, 100);   /* stopped: hear it */
                    else if (rec_on) { trig_push(sel_trk, 100); live_rec(sel_trk, 100); }   /* REC: play it into the track */
                } else if (black_pat(k) >= 0) select_pattern((uint32_t)black_pat(k));
                else if (k == BK_BANK) { char m[12]; bank = (uint8_t)((bank + 1u) % NBANK); m[0] = 'B'; m[1] = 'A'; m[2] = 'N'; m[3] = 'K'; m[4] = ' '; m[5] = (char)('A' + bank); m[6] = 0; say(m); }
            }
            if ((keys >> k & 1u) && st >= 0) step_hold(k, (uint32_t)st);
            if (up >> k & 1u) {
                if (st >= 0) step_up(k, (uint32_t)st);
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
        if (b & (1u << BTN_ARP)) tap_tempo();
        if (b & (1u << BTN_HOME)) {
            if (back) {                         /* SEL + HOME: the next kit (the voices before kept for SEL + GLO) */
                char m[24];
                memcpy(kit_prev_vp, P.vp, sizeof kit_prev_vp); kit_prev_ok = 1;
                kit_cur = (uint8_t)((kit_cur + 1u) % NKIT);
                kit_apply(&P, kit_cur);
                put_s(put_s(m, "KIT "), KITS[kit_cur].name); say(m);
            } else { section = SEC_VOICE; page[SEC_VOICE] = 0; }
        }
        if (b & (1u << BTN_EDIT)) section_button(SEC_VOICE, back);
        if (b & (1u << BTN_FX)) { if (back) fx_all_off(); else section_button(SEC_FX, 0); }
        if (b & (1u << BTN_SEQ)) section_button(SEC_SEQ, back);
        if (b & (1u << BTN_GLO)) {
            if (back && kit_prev_ok) {          /* SEL + GLO: the voices before the last kit (again: back) */
                uint8_t t[NTRK][NVP];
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
                if (kk >= 0) key_turned[kk] = 1;
                say("STEP CLEARED");
            } else if (back) {                  /* SEL + REC: the track's locks in this pattern cleared */
                memset(P.pat[edit_pat].lock[sel_trk], NOLOCK, sizeof P.pat[edit_pat].lock[sel_trk]);
                rec_on = 0;
                say("LOCKS CLEARED");
            } else {
                rec_before = rec_on;
                rec_on = (uint8_t)!rec_on;
                if (rec_on && !playing) play_req = 1;
                say(rec_on ? "REC KNOBS" : "REC OFF");
            }
        }
        if ((b & (1u << BTN_SAVE)) && section == SEC_GLO && page[SEC_GLO] % 2u) {   /* the KIT page */
            if (back) kit_load(); else kit_save();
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
        while (hitq_r != hitq_w) {
            uint32_t n = hitq[hitq_r % 32u], ch = set.ch ? set.ch - 1u : 9u;
            hitq_r++;
            if (set.out & 1u) { midi_send(0x90u | ch, n, 100); midi_send(0x80u | ch, n, 0); }
        }
        {                                       /* MIDI clock out (OUT CLOCK / BOTH): 24 a quarter, start, stop */
            static uint32_t sent, was_playing;
            if ((set.out & 2u) && !ext_lock) {
                if (playing && !was_playing) { midi_send(0xFAu, 0, 0); sent = 0; }
                if (!playing && was_playing) midi_send(0xFCu, 0, 0);
                if (playing) {
                    uint32_t due = gstep * 6u + (uint32_t)(((uint64_t)S.frac * 6u) >> 24) + 1u;
                    while (sent < due && due - sent < 48u) { midi_send(0xF8u, 0, 0); sent++; }
                    if (due - sent >= 48u) sent = due;
                }
            }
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
            uint32_t sig = set.slot | set.ch << 4 | set.out << 9 | set.sync << 10;
            if (sig != last_set) { last_set = sig; set_dirty = 1; t_set = fm1_ms; }
            if (set_dirty && !playing && fm1_ms - t_set > 2000u) { settings_save(&set, sizeof set); set_dirty = 0; }
        }
    }
}
