/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the project (what is saved) and the names of things. One project = one blob (< 4 KiB). */
#pragma once
#include <stdint.h>

#define NSTEP 16u
#define NPAT 16u                                /* A1..A4 B1..B4 C1..C4 D1..D4: four banks of four */
#define NBANK 4u
#define NTRK 5u                                 /* five tracks: the four drum voices and the bass */
#define NDRUM 4u                                /* the drum voices (V1..V4); the kits are theirs */
#define TRK_BASS 4u                             /* the bass (BS): an additive mono synth, a note per step */
#define NVP 16u                                 /* parameters per voice */
#define NKNOB 8u                                /* the eight knobs every voice has (VP_TUNE .. VP_LEVEL): lockable */
#define NFX 20u                                 /* the master section and the LFO */
#define NOLOCK 0xFFu

/* a step */
#define ST_ON 1u
#define ST_ACC 2u
#define ST_SLIDE 4u                             /* (the bass) glide into this step's note: no new envelopes */
/* a step's extras (xstep): the ratchet (1..5 hits) in bits 0..2 (0 = 1 hit), the condition in bits 3..7 */
#define X_RAT(x) ((x) & 7u)
#define X_COND(x) ((x) >> 3)
enum { C_ALWAYS, C_1_2, C_1_3, C_1_4, C_1_8, C_2_3, C_3_4, C_4_5, C_7_8, C_P10, C_P25, C_P50, C_P90, NCOND };

/* a voice: the same eight knobs on every voice (TUNE DECAY P1 P2 / CUTOFF DRIVE SEND LEVEL), three switches, the LFO */
enum {
    VP_TUNE, VP_DECAY, VP_P1, VP_P2,
    VP_CUT, VP_DRIVE, VP_SEND, VP_LEVEL,
    VP_ALGO, VP_MODE, VP_VCF, VP_PAN,           /* PAN: signed, -63 (left) .. 0 (the middle, as before 0.9) .. +63 */
    VP_PAD12, VP_PAD13, VP_PAD14, VP_PAD15,
};
enum { VCF_LP, VCF_BP, VCF_HP };

/* the master: the delay, its modulation, the compressor, the output; the LFO */
enum {
    FX_DTIME, FX_DFB, FX_DRANGE, FX_DTONE,      /* delay: time, feedback, SHORT / LONG, DARK / BRIGHT / VINTAGE */
    FX_DRATE, FX_DDEPTH, FX_DRET, FX_DSYNC,     /* its own sine LFO on the time; the return level; its time synced (0: off) */
    FX_CTHR, FX_CAMT, FX_CREL, FX_CGAIN,        /* compressor: threshold, amount, release, make-up gain */
    FX_MDRIVE, FX_VOL, FX_BIG, FX_FAT,          /* master drive, volume, BIGGER's amount, FAT's (1.0; 0 in older saves: off) */
    FX_LSHAPE, FX_LRATE, FX_LSYNC, FX_LLEVEL,   /* the LFO: shape, rate (free) or length (synced), sync, master level */
};
/* the BIT effect (perk_bit.c): bits, sample rate, threshold clip, filters, a tuned stutter, its modulation */
enum {
    BX_ACT, BX_INV, BX_SHIFT, BX_MIX,           /* bit masks (1 = on / inverted), rotate (7 = none), dry / wet (0 = off) */
    BX_SWAP, BX_ERR, BX_SPREAD, BX_SR,          /* nibble swap, error only, per-bit delays, rate reduction (12 = octave) */
    BX_THR, BX_CLIP, BX_PLUS, BX_RES,           /* threshold; the clipped and the cut-off part's levels (64 = 0); res */
    BX_PHP, BX_PLP, BX_POLP, BX_POHP,           /* pre high / low pass, post low / high pass */
    BX_HOLD, BX_SIZE, BX_SPEED, BX_PAD,         /* stutter: on, size (a note), speed (64 = 0, 96 = x1) */
    BX_LDST, BX_LDEP, BX_EDST, BX_EDEP,         /* the LFO and the envelope follower: a target each, depth (64 = 0) */
    NBX
};
/* the bass's own settings (not lockable; its eight knobs are as every voice's: TUNE = the note, DECAY, P1 BRIGHT,
 * P2 LASER, CUTOFF DRIVE SEND LEVEL). Additive: up to 32 partials, each its own sine. */
enum {
    BV_PARTS, BV_BEAT, BV_DISP, BV_SUB,         /* partials 4..32; beating (their drift, Hz); dispersion (64 = 0); sub */
    BV_PFAMT, BV_PFCYC, BV_PFPEAK, BV_PFLOG,    /* the periodic filter: amount, cycles 1..16, peak, LIN / LOG */
    BV_MASK, BV_SHIFT, BV_BAL, BV_PHASE,        /* group B (every 2nd..8th partial, 0 = none): its shift (64 = 0),
                                                 * the A / B balance (64 = both); the phases: RESET FREE RANDOM */
    BV_MATK, BV_MDEC, BV_M2BRT, BV_M2PF,        /* the mod envelope: attack, decay; its depth on BRIGHT, LASER (64 = 0) */
    BV_GLIDE, BV_M2CUT, BV_ACC, BV_RES,         /* slide time; the envelope on CUTOFF (64 = 0); accent; resonance */
    NBV
};
enum { RM_AMT, RM_LEN, RM_TONE, RM_PUMP, NRM };  /* RUMBLE (perk_rumble.c): amount, length, tone; PUMP */
enum { PH_RESET, PH_FREE, PH_RANDOM };
enum { BM_OFF, BM_SR, BM_SHIFT, BM_SPREAD, BM_THR, BM_PLP, BM_POLP, BM_MIX, BM_ACT, NBM };
enum { LS_SINE, LS_RAMP, LS_TRI, LS_PULSE, LS_DDSAW, LS_SAW, LS_RANDOM, NLS };
enum { DIR_FWD, DIR_REV, DIR_PING, DIR_RND };
enum { GR_OFF, GR_A, GR_B, GR_C, GR_RND };
#define NCLK 11u                                /* the tracks' clock: /8 /4 /3 /2 x3/4 x1 x3/2 x2 x3 x4 x8 (x3/4, x3/2: triplets) */
#define CLK_X1 5u
#define LDEP_0 64u                              /* an LFO depth of 0 (ldep[]: 1..127 = -63..+63) */

typedef struct {
    uint8_t step[NTRK][NSTEP];                  /* ST_ bits */
    uint8_t xstep[NTRK][NSTEP];                 /* ratchet and condition */
    uint8_t lock[NTRK][NSTEP][NKNOB];           /* a step's knob values (NOLOCK: the voice's own; the bass's TUNE: the note) */
    uint8_t vel[NTRK][NSTEP];                   /* a step's velocity as recorded from MIDI (0: none, the step's own) */
} pattern_t;

typedef struct {
    pattern_t pat[NPAT];
    uint8_t start[NTRK];                        /* the loop's first step 0..15 */
    uint8_t len[NTRK];                          /* 1..16 per track */
    uint8_t clk[NTRK];                          /* 0..NCLK-1 */
    uint8_t dir[NTRK];                          /* DIR_ */
    uint8_t shuf[NTRK];                         /* 0..15: swing per track */
    uint8_t groove[NTRK];                       /* GR_ */
    uint8_t chain, glide, mlen, pad0;           /* the chain: 1 = off, 2..16 patterns from A1; glide 0..127; the master
                                                 * length: 0 = off (a bar), 1..64 16ths */
    uint16_t bpm;                               /* 20..420 */
    uint8_t mute, solo;                         /* bit per track */
    uint8_t vp[NTRK][NVP];
    uint8_t ldep[NTRK][NKNOB];                  /* the LFO's depth on each knob of each voice (LDEP_0: none) */
    uint8_t fx[NFX];
    uint8_t bx[NBX];                            /* the BIT effect */
    uint8_t bv[NBV];                            /* the bass */
    uint8_t fcol;                               /* (1.0) FAT's COLOR (a spare byte before: 0 in older saves) */
    uint8_t rum[NRM];                           /* (1.1) RUMBLE and PUMP; rum_ok 0 (older saves): not set yet */
    uint8_t rum_ok;
    uint8_t pad[2];
    uint32_t magic;                             /* PROJ_MAGIC: a valid project */
} project_t;
/* a project from before 1.1 has zeros there: RUMBLE and PUMP off, the other two in the middle */
#define RUM_SET(p) do { (p)->rum[RM_AMT] = (p)->rum[RM_PUMP] = 0; (p)->rum[RM_LEN] = 70; (p)->rum[RM_TONE] = 64; (p)->rum_ok = 1; } while (0)
#define PROJ_MAGIC 0x35504F53u                  /* "SOP5": five tracks (0.8) */
#define NALGO(v) ((v) == 2u || (v) == 3u ? 4u : 3u)   /* algorithms of a voice: V3 and V4 have a fourth (CHORD, DIGI) */
_Static_assert(sizeof(project_t) < 16372u, "a project is one slot (4 sectors)");

/* the projects saved before the bass (0.5 .. 0.7: four tracks); they load into the new one with the bass silent */
#define NTRK4 4u
typedef struct {
    uint8_t step[NTRK4][NSTEP];
    uint8_t xstep[NTRK4][NSTEP];
    uint8_t lock[NTRK4][NSTEP][NKNOB];
} pattern4_t;
typedef struct {
    pattern4_t pat[NPAT];
    uint8_t start[NTRK4], len[NTRK4], clk[NTRK4], dir[NTRK4], shuf[NTRK4], groove[NTRK4];
    uint8_t bpm, chain, glide, pad0;
    uint8_t mute, solo;
    uint8_t vp[NTRK4][NVP];
    uint8_t ldep[NTRK4][NKNOB];
    uint8_t fx[NFX];
    uint8_t pad[8];
    uint32_t magic;                             /* PROJ4_MAGIC */
    uint8_t bx[NBX];                            /* (0.6) the BIT effect; saved before it: the project ends at magic */
    uint32_t magic2;                            /* BX_MAGIC */
} project4_t;
#define BX_MAGIC 0x42504F53u                    /* "SOPB" */
#define PROJ4_MAGIC 0x33504F53u                 /* "SOP3" */
#define PROJ4_SIZE_V05 ((uint32_t)__builtin_offsetof(project4_t, bx))

/* a kit of your own (KIT page: SAVE): the five voices, their LFO depths, the master section, the bass's settings */
typedef struct {
    uint8_t vp[NTRK][NVP];
    uint8_t ldep[NTRK][NKNOB];
    uint8_t fx[NFX];
    uint8_t bv[NBV];
    uint32_t magic;                             /* KIT_MAGIC5; saved before 1.1: the kit ends here */
    uint8_t bx[NBX];                            /* (1.1) the rest of the master section: BIT, FAT's COLOR, RUMBLE */
    uint8_t fcol, rum[NRM], pad[3];
    uint32_t magic2;                            /* KIT_MAGIC6 */
} ukit_t;
#define KIT_SIZE_V10 ((uint32_t)__builtin_offsetof(ukit_t, bx))
#define KIT_MAGIC6 0x4D504F53u                  /* "SOPM" */
#define KIT_MAGIC5 0x4C504F53u                  /* "SOPL" */
/* a user kit saved before the bass: the four drum voices and the master section */
typedef struct {
    uint8_t vp[NTRK4][NVP];
    uint8_t ldep[NTRK4][NKNOB];
    uint8_t fx[NFX];
    uint32_t magic;
} ukit4_t;
#define KIT_MAGIC 0x4B504F53u                   /* "SOPK" */
