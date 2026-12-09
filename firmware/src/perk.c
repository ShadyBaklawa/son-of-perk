/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: a four-voice drum synthesizer for the M-VAVE FM-1. An original work in the spirit of the big hybrid drum
 * machines: four voices with the same eight knobs, three algorithms of three modes each, a drive and a send per voice,
 * a delay, a compressor. No code, samples or artwork of any other instrument; every sound is synthesised.
 *
 *   KEYS   white: the 16 steps of the selected track (tap: on / off; hold: accent)
 *          black: F#3 V1  G#3 V2  A#3 V3  C#4 V4  (select; stopped: play it)
 *                 F#4 A  G#4 B  A#4 C  C#5 D  (the pattern: queued to the bar; hold one and press another: copy)
 *   PLAY   start / stop      HOME  the voice's first page     EDIT  its next page (SEL + EDIT: the page before)
 *   FX     the master section (again: its next page)    SEQ  tempo, swing, the track's length    GLO  global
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

/* ======================================================================== the project */
/* a kit: TUNE DECAY P1 P2  CUT DRIVE SEND LEVEL  ALGO MODE VCF */
static const uint8_t KIT0[NTRK][NVP] = {
    {40, 52, 70, 30,  127, 40, 0, 120,  0, 1, VCF_LP, 0},      /* V1: FOLD with a noise transient */
    {70, 46, 60, 80,  110, 20, 30, 104, 2, 0, VCF_LP, 0},      /* V2: CPLX */
    {60, 46, 60, 70,  127, 30, 20, 104, 0, 0, VCF_LP, 0},      /* V3: SNARE */
    {64, 50, 40, 60,  40, 10, 10, 96,   1, 0, VCF_HP, 0},      /* V4: METAL, closed */
};
static void proj_default(project_t *p)
{
    /* the demo: A four to the floor, B broken, C rolling, D sparse. x on, X accent */
    static const char *const PAT[NPAT][NTRK] = {
        {"X...x...X...x...", "..x...x...x..x.x", "....X.......X...", "x.x.X.x.x.x.X.xx"},
        {"X.....x...X..x..", "...x.....x....x.", "....X..x....X...", "xxXxxxXxxxXxxxXx"},
        {"X...x...X...x.x.", "x..x..x..x..x..x", "....X...x...X..x", "..X...X...X...X."},
        {"X.........x.....", "........x.......", "........X.......", "x...x...x...x..."},
    };
    static const uint8_t FX0[NFX] = {70, 50, 1, 0,  20, 10, 70, 0,  80, 50, 60, 30,  0, 110, 0, 0};
    uint32_t a, t, s;
    for (a = 0; a < sizeof *p; a++) ((uint8_t *)p)[a] = 0;
    for (a = 0; a < NPAT; a++)
        for (t = 0; t < NTRK; t++)
            for (s = 0; s < NSTEP; s++) {
                char c = PAT[a][t][s];
                p->step[a][t][s] = (uint8_t)(c == 'x' ? ST_ON : c == 'X' ? (ST_ON | ST_ACC) : 0u);
            }
    for (t = 0; t < NTRK; t++) { p->len[t] = 16; for (a = 0; a < NVP; a++) p->vp[t][a] = KIT0[t][a]; }
    for (a = 0; a < NFX; a++) p->fx[a] = FX0[a];
    p->bpm = 128;
    p->swing = 0;
    p->magic = PROJ_MAGIC;
}

static struct { uint8_t slot, ch, out, sync; uint32_t magic; } set;
#define SET_MAGIC 0x5053u

/* ======================================================================== the parameters on the screen */
enum { F_NUM, F_DECAY, F_HZ, F_LIST, F_PCT, F_PLAIN, F_OMNI, F_DTIME };
typedef struct { uint8_t *p; const char *name; int32_t min, max; uint8_t fmt; const char *const *list; } pval_t;

static const char *const TRK_NAME[NTRK] = {"V1", "V2", "V3", "V4"};
static const uint16_t TRK_COL[NTRK] = {RGB(255, 90, 50), RGB(255, 196, 40), RGB(70, 210, 255), RGB(190, 120, 255)};
#define C_BOLT RGB(255, 226, 60)
#define C_GREY RGB(120, 120, 130)
#define C_DARK RGB(34, 34, 40)

static const char *const L_VCF[] = {"LP", "BP", "HP"};
static const char *const L_ALGO_N[] = {"1", "2", "3"};
static const char *const L_RANGE[] = {"SHORT", "LONG"};
static const char *const L_TONE[] = {"DARK", "BRIGHT"};
static const char *const L_OFFON[] = {"OFF", "ON"};
static const char *const L_SYNC[] = {"INT", "MIDI"};

static uint8_t sel_trk, edit_pat, section, page[4];
enum { SEC_VOICE, SEC_FX, SEC_SEQ, SEC_GLO };
static const uint8_t NPAGES[4] = {3, 4, 1, 1};
static const char *const VOICE_PG[3] = {"SOUND", "OUT", "SWITCH"};
static const char *const FX_PG[4] = {"DELAY", "DELAY MOD", "COMP", "MASTER"};
static uint32_t cpu_pct;
static uint8_t nothing;

static pval_t pv(uint8_t *p, const char *name, int32_t min, int32_t max, uint8_t fmt, const char *const *list)
{
    pval_t v;
    v.p = p; v.name = name; v.min = min; v.max = max; v.fmt = fmt; v.list = list;
    return v;
}
static pval_t knob(uint32_t k)
{
    uint8_t *q = P.vp[sel_trk];
    uint32_t e = engine_of(sel_trk, q);
    switch (section) {
    case SEC_VOICE:
        switch (page[SEC_VOICE] % 3u) {
        case 0: {
            static const uint8_t I[4] = {VP_TUNE, VP_DECAY, VP_P1, VP_P2};
            const char *n = k == 0 ? "TUNE" : k == 1 ? "DECAY" : P_NAME[e][k - 2u];
            return pv(&q[I[k]], n, 0, 127, k == 1 ? F_DECAY : F_NUM, 0);
        }
        case 1: {
            static const uint8_t I[4] = {VP_CUT, VP_DRIVE, VP_SEND, VP_LEVEL};
            static const char *const N[4] = {"CUTOFF", "DRIVE", "SEND", "LEVEL"};
            return pv(&q[I[k]], N[k], 0, 127, k == 0 ? F_HZ : F_NUM, 0);
        }
        default:
            if (k == 0) return pv(&q[VP_ALGO], "ALGO", 0, 2, F_LIST, L_ALGO_N);
            if (k == 1) return pv(&q[VP_MODE], "MODE", 0, 2, F_LIST, L_ALGO_N);
            if (k == 2) return pv(&q[VP_VCF], "VCF", 0, 2, F_LIST, L_VCF);
            return pv(0, "", 0, 0, F_NUM, 0);
        }
    case SEC_FX:
        switch (page[SEC_FX] % 4u) {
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
        default:
            if (k == 0) return pv(&P.fx[FX_MDRIVE], "DRIVE", 0, 127, F_NUM, 0);
            if (k == 1) return pv(&P.fx[FX_VOL], "VOLUME", 0, 127, F_NUM, 0);
            return pv(0, "", 0, 0, F_NUM, 0);
        }
    case SEC_SEQ:
        if (k == 0) return pv(&P.bpm, "BPM", 40, 250, F_PLAIN, 0);
        if (k == 1) return pv(&P.swing, "SWING", 0, 100, F_PCT, 0);
        if (k == 2) return pv(&P.len[sel_trk], "LENGTH", 1, 16, F_PLAIN, 0);
        return pv(0, "", 0, 0, F_NUM, 0);
    default:
        if (k == 0) return pv(&P.bpm, "BPM", 40, 250, F_PLAIN, 0);
        if (k == 1) return pv(&set.ch, "CHAN", 0, 16, F_OMNI, 0);
        if (k == 2) return pv(&set.out, "OUT", 0, 1, F_LIST, L_OFFON);
        return pv(&set.sync, "SYNC", 0, 1, F_LIST, L_SYNC);
    }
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
    default: put_u(d, x); break;
    }
}

static char msg[24];
static uint32_t msg_until;
static void say(const char *s) { put_s(msg, s); msg_until = fm1_ms + 1400u; }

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
static void knob_cell(uint32_t k, const char *name, const char *val, int32_t frac64, uint16_t tint)
{
    int32_t x0 = (int32_t)k * 60, w;
    w = text_w(&FONT_S, name);
    cv_text(x0 + 30 - w / 2, KNOB_Y, &FONT_S, name, C_GREY);
    w = text_w(&FONT_S, val);
    cv_text(x0 + 30 - w / 2, KNOB_Y + 17, &FONT_S, val, C_WHITE);
    cv_rect(x0 + 5, KNOB_Y + 36, 50, 3, C_DARK);
    if (frac64 > 0) cv_rect(x0 + 5, KNOB_Y + 36, frac64 * 50 / 64, 3, tint);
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
            *d++ = ' '; *d++ = (char)('A' + (playing ? cur_pat : edit_pat));
            if (next_pat < NPAT) { *d++ = '>'; *d++ = (char)('A' + next_pat); }
            else if (playing && edit_pat != cur_pat) { *d++ = '/'; *d++ = (char)('A' + edit_pat); }
            *d = 0;
            cv_text(3, 0, &FONT_S, a, C_GREY);
            put_u(a, P.bpm);
            cv_text(237 - text_w(&FONT_S, a), 0, &FONT_S, a, C_GREY);
            if (fm1_ms < msg_until) { cv_text(120 - text_w(&FONT_S, msg) / 2, 0, &FONT_S, msg, C_BOLT); }
            else {
                d = a;
                if (section == SEC_VOICE) { d = put_s(d, TRK_NAME[sel_trk]); d = put_s(d, " "); d = put_s(d, VOICE_PG[page[0] % 3u]); }
                else if (section == SEC_FX) d = put_s(d, FX_PG[page[1] % 4u]);
                else if (section == SEC_SEQ) d = put_s(d, "SEQUENCE");
                else { d = put_s(d, "GLOBAL CPU "); d = put_u(d, cpu_pct); put_s(d, "%"); }
                cv_text(120 - text_w(&FONT_S, a) / 2, 0, &FONT_S, a, section == SEC_VOICE ? tint : C_WHITE);
            }
        }
        /* ---- the voice: its algorithm and mode, a bolt under it */
        {
            const uint8_t *q = P.vp[sel_trk];
            uint32_t e = engine_of(sel_trk, q);
            char *d = put_s(a, TRK_NAME[sel_trk]);
            d = put_s(d, "  ");
            d = put_s(d, ALGO_NAME[e]);
            d = put_s(d, " / ");
            put_s(d, MODE_NAME[e][q[VP_MODE] % 3u]);
            cv_text(120 - text_w(&FONT_S, a) / 2, 24, &FONT_S, a, tint);
            cv_rect(20, 44, 200, 1, col_scale(tint, 40));
        }
        /* ---- the grid: four tracks of 16 */
        for (t = 0; t < NTRK; t++) {
            int32_t y = GRID_Y + (int32_t)(t * ROW_H);
            uint32_t len = P.len[t] ? P.len[t] : 16u, sel = t == sel_trk, live = trk_live(t);
            uint16_t base = live ? TRK_COL[t] : RGB(110, 110, 110);
            if (y + ROW_H < (int32_t)y0 || y > (int32_t)y0 + 80) continue;
            if (sel) cv_rect(0, y, 4, ROW_H - 6, base);
            for (s = 0; s < NSTEP; s++) {
                uint32_t st = P.step[edit_pat][t][s];
                int32_t x = 8 + (int32_t)s * 14;
                uint16_t c;
                if (s >= len) c = RGB(14, 14, 16);
                else if (st & ST_ON) c = col_scale(base, sel ? 100u : 70u);
                else c = col_scale(base, (s & 3u) == 0u ? (sel ? 30u : 20u) : (sel ? 18u : 11u));
                if (playing && edit_pat == cur_pat && s == ui_pos[t]) c = col_mix(c, C_WHITE, 60);
                cv_rect(x, y, 12, ROW_H - 6, c);
                if ((st & ST_ON) && (st & ST_ACC) && s < len) cv_rect(x, y, 12, 4, C_WHITE);
            }
        }
        /* ---- the knobs */
        for (k = 0; k < 4u; k++) {
            pval_t v = knob(k);
            if (!v.p) continue;
            fmt_val(&v, b);
            knob_cell(k, v.name, b, v.max > v.min ? ((int32_t)*v.p - v.min) * 64 / (v.max - v.min) : 0, section == SEC_VOICE ? tint : C_BOLT);
        }
        cv_oy = 0;
        cv_blit(0, y0);
    }
}

static uint32_t screen_sig(void)
{
    uint32_t h = section * 31u + page[section] * 7u + sel_trk * 131u + edit_pat * 17u + cur_pat * 19u + next_pat * 23u +
                 playing * 29u + set.slot * 37u + P.bpm * 41u + P.mute * 43u + P.solo * 47u +
                 (fm1_ms < msg_until ? msg_until : 0u) * 977u + (section == SEC_GLO ? cpu_pct * 7919u : 0u);
    uint32_t i, k;
    const uint8_t *b = &P.step[edit_pat][0][0];
    for (i = 0; i < NTRK * NSTEP; i++) h = h * 31u + b[i];
    for (i = 0; i < NTRK; i++) h = h * 31u + P.len[i] + (playing ? ui_pos[i] * 1000u : 0u);
    for (i = 0; i < NVP; i++) h = h * 33u + P.vp[sel_trk][i];
    for (k = 0; k < 4u; k++) { pval_t v = knob(k); h = h * 33u + (v.p ? *v.p : 0u); }
    if (section == SEC_FX) for (i = 0; i < NFX; i++) h = h * 33u + P.fx[i];
    return h;
}

/* ======================================================================== the keys */
#define NKEY 27u
static const int8_t KEY_STEP[NKEY] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
enum { BK_V1 = 1, BK_V2 = 3, BK_V3 = 5, BK_V4 = 8, BK_A = 13, BK_B = 15, BK_C = 18, BK_D = 20 };
static int8_t black_trk(uint32_t k) { return k == BK_V1 ? 0 : k == BK_V2 ? 1 : k == BK_V3 ? 2 : k == BK_V4 ? 3 : -1; }
static int8_t black_pat(uint32_t k) { return k == BK_A ? 0 : k == BK_B ? 1 : k == BK_C ? 2 : k == BK_D ? 3 : -1; }

static uint32_t key_t0[NKEY];
static uint8_t key_long[NKEY], key_off[NKEY];

static void step_down(uint32_t k, uint32_t s)
{
    uint8_t *st = &P.step[edit_pat][sel_trk][s];
    key_long[k] = 0;
    if (*st & ST_ON) key_off[k] = 1;            /* on: off when let go (unless held for the accent) */
    else { *st = ST_ON; key_off[k] = 0; }
}
static void step_hold(uint32_t k, uint32_t s)
{
    uint8_t *st = &P.step[edit_pat][sel_trk][s];
    if (!key_long[k] && fm1_ms - key_t0[k] > 350u) { key_long[k] = 1; *st = (uint8_t)(ST_ON | ((*st & ST_ACC) ^ ST_ACC)); key_off[k] = 0; }
}
static void step_up(uint32_t k, uint32_t s)
{
    if (key_off[k]) P.step[edit_pat][sel_trk][s] = 0;
    key_off[k] = 0;
}

static uint8_t pat_held = 0xFF;
static void select_pattern(uint32_t p)
{
    if (pat_held < NPAT && pat_held != p) {     /* hold one, press another: copy */
        uint32_t t, s;
        for (t = 0; t < NTRK; t++) for (s = 0; s < NSTEP; s++) P.step[p][t][s] = P.step[pat_held][t][s];
        say("COPIED");
        edit_pat = (uint8_t)p;
        return;
    }
    pat_held = (uint8_t)p;
    edit_pat = (uint8_t)p;
    if (playing) next_pat = (uint8_t)p;
    else cur_pat = (uint8_t)p;
}

/* ======================================================================== MIDI, tempo, storage */
static uint32_t clk_n, clk_t0, ext_x10, ext_last, ext_run;
static void set_tempo(void)
{
    uint32_t x10 = (set.sync && ext_x10 && fm1_ms - ext_last < 500u) ? ext_x10 : (uint32_t)P.bpm * 10u;
    if (x10 < 200u) x10 = 200u;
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
        if (ty == 0x90u && d2) {
            uint32_t acc = d2 >= 100u;
            if (d1 >= 36u && d1 <= 39u) trig_push(d1 - 36u, acc);   /* V1..V4 */
            else if (d1 == 35u) trig_push(0, acc);
            else if (d1 == 40u) trig_push(2, acc);
            else if (d1 == 42u || d1 == 44u || d1 == 46u) trig_push(3, acc);
        }
    }
}
static void app_idle(void) { if (idle_ok) midi_in(); }

static int proj_load(uint32_t slot)
{
    static project_t t;
    if (blob_load(slot, &t, sizeof t) || t.magic != PROJ_MAGIC) return -1;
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
        if (!playing) trig_push(sel_trk, 0);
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
        v = knob(k);
        if (!v.p) continue;
        if ((e > 1 || e < -1) && v.max - v.min > 40) e *= 3;   /* fast: bigger steps */
        *v.p = (uint8_t)clampi((int32_t)*v.p + e, v.min, v.max);
    }
}

static void app_main(void)
{
    uint32_t prev = 0, k, gs = ~0u, set_dirty = 0, t_set = 0, last_set;
    if (settings_load(&set, sizeof set) || set.magic != SET_MAGIC || set.slot > 7u || set.ch > 16u) {
        set.slot = 0; set.ch = 0; set.out = 0; set.sync = 1; set.magic = SET_MAGIC;
    }
    if (proj_load(set.slot)) proj_default(&P);
    set_tempo();
    last_set = set.slot | set.ch << 4 | set.out << 9 | set.sync << 10;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    (void)nothing;

    for (;;) {
        uint32_t keys, down, up, b, rel, back;
        platform_poll();

        /* ---- keys */
        keys = fm1_in.notes;
        down = keys & ~prev;
        up = prev & ~keys;
        prev = keys;
        for (k = 0; k < NKEY; k++) {
            int8_t s = KEY_STEP[k];
            if (down >> k & 1u) {
                key_t0[k] = fm1_ms;
                if (s >= 0) step_down(k, (uint32_t)s);
                else if (black_trk(k) >= 0) {
                    sel_trk = (uint8_t)black_trk(k);
                    if (!playing) trig_push(sel_trk, 0);   /* stopped: hear it */
                } else if (black_pat(k) >= 0) select_pattern((uint32_t)black_pat(k));
            }
            if ((keys >> k & 1u) && s >= 0) step_hold(k, (uint32_t)s);
            if (up >> k & 1u) {
                if (s >= 0) step_up(k, (uint32_t)s);
                else if (black_pat(k) >= 0 && (uint8_t)black_pat(k) == pat_held) pat_held = 0xFF;
            }
        }

        /* ---- buttons */
        b = fm1_input_edges(&rel);
        back = (fm1_in.buttons >> BTN_SEL) & 1u;
        if (b & (1u << BTN_PLAY)) { ext_run = 0; if (playing) stop_req = 1; else play_req = 1; }
        if (b & (1u << BTN_HOME)) { section = SEC_VOICE; page[SEC_VOICE] = 0; }
        if (b & (1u << BTN_EDIT)) section_button(SEC_VOICE, back);
        if (b & (1u << BTN_FX)) section_button(SEC_FX, back);
        if (b & (1u << BTN_SEQ)) section_button(SEC_SEQ, back);
        if (b & (1u << BTN_GLO)) section_button(SEC_GLO, back);
        if (b & (1u << BTN_OCT_DOWN)) sel_trk = (uint8_t)((sel_trk + NTRK - 1u) % NTRK);
        if (b & (1u << BTN_OCT_UP)) sel_trk = (uint8_t)((sel_trk + 1u) % NTRK);
        if (b & (1u << BTN_ENV)) { P.mute ^= (uint8_t)(1u << sel_trk); say(P.mute >> sel_trk & 1u ? "MUTE" : "UNMUTE"); }
        if (b & (1u << BTN_LFO)) { P.solo ^= (uint8_t)(1u << sel_trk); say(P.solo >> sel_trk & 1u ? "SOLO" : "SOLO OFF"); }
        if (b & (1u << BTN_SAVE)) {
            char s[24];
            if (back) {
                if (playing) say("STOP TO LOAD");
                else if (proj_load(set.slot)) { proj_default(&P); say("NEW PROJECT"); edit_pat = cur_pat = 0; next_pat = 0xFF; }
                else { put_u(put_s(s, "LOADED S"), set.slot + 1u); say(s); edit_pat = cur_pat = 0; next_pat = 0xFF; }
            } else if (playing) say("STOP TO SAVE");
            else {
                P.magic = PROJ_MAGIC;
                if (blob_save(set.slot, &P, sizeof P)) say("SAVE FAILED");
                else { put_u(put_s(s, "SAVED S"), set.slot + 1u); say(s); set_dirty = 1; t_set = fm1_ms; }
            }
        }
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
            if (set.out) { midi_send(0x90u | ch, n, 100); midi_send(0x80u | ch, n, 0); }
        }

        /* ---- the LEDs */
        for (k = 0; k < NKEY; k++) {
            int8_t s = KEY_STEP[k];
            int on = 0, glow = 0;
            if (s >= 0) {
                on = (P.step[edit_pat][sel_trk][s] & ST_ON) != 0u && (uint32_t)s < (P.len[sel_trk] ? P.len[sel_trk] : 16u);
                if (playing && edit_pat == cur_pat && (uint32_t)s == ui_pos[sel_trk]) on = !on;
            } else if (black_trk(k) >= 0) { on = black_trk(k) == (int8_t)sel_trk; glow = 1; }
            else if (black_pat(k) >= 0) { on = black_pat(k) == (int8_t)edit_pat; glow = black_pat(k) == (int8_t)cur_pat; }
            fm1_led_key(KEY_LED(k), on);
            fm1_led_key_glow(KEY_LED(k), glow);
        }
        fm1_led_key(BTN_PLAY, playing && (ui_pos[0] & 3u) != 3u);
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
