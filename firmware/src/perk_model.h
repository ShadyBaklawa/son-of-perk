/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the project (what is saved) and the names of things. One project = one blob (< 4 KiB). */
#pragma once
#include <stdint.h>
#include <stddef.h>

#define NSTEP 16u
#define NPAT 16u                                /* A1..A4 B1..B4 C1..C4 D1..D4: four banks of four */
#define NBANK 4u
#define NTRK 4u                                 /* four voices, four tracks */
#define NVP 16u                                 /* parameters per voice */
#define NKNOB 8u                                /* the eight knobs every voice has (VP_TUNE .. VP_LEVEL): lockable */
#define NFX 20u                                 /* the master section and the LFO */
#define NOLOCK 0xFFu

/* a step */
#define ST_ON 1u
#define ST_ACC 2u
/* a step's extras (xstep): the ratchet (1..5 hits) in bits 0..2 (0 = 1 hit), the condition in bits 3..7 */
#define X_RAT(x) ((x) & 7u)
#define X_COND(x) ((x) >> 3)
enum { C_ALWAYS, C_1_2, C_1_3, C_1_4, C_1_8, C_2_3, C_3_4, C_4_5, C_7_8, C_P10, C_P25, C_P50, C_P90, NCOND };

/* a voice: the same eight knobs on every voice (TUNE DECAY P1 P2 / CUTOFF DRIVE SEND LEVEL), three switches, the LFO */
enum {
    VP_TUNE, VP_DECAY, VP_P1, VP_P2,
    VP_CUT, VP_DRIVE, VP_SEND, VP_LEVEL,
    VP_ALGO, VP_MODE, VP_VCF, VP_PAD11,
    VP_PAD12, VP_PAD13, VP_PAD14, VP_PAD15,
};
enum { VCF_LP, VCF_BP, VCF_HP };

/* the master: the delay, its modulation, the compressor, the output; the LFO */
enum {
    FX_DTIME, FX_DFB, FX_DRANGE, FX_DTONE,      /* delay: time, feedback, SHORT / LONG, DARK / BRIGHT */
    FX_DRATE, FX_DDEPTH, FX_DRET, FX_DPAD,      /* its own sine LFO on the time; the return level */
    FX_CTHR, FX_CAMT, FX_CREL, FX_CGAIN,        /* compressor: threshold, amount, release, make-up gain */
    FX_MDRIVE, FX_VOL, FX_PAD1, FX_PAD2,        /* master drive, volume */
    FX_LSHAPE, FX_LRATE, FX_LSYNC, FX_LLEVEL,   /* the LFO: shape, rate (free) or length (synced), sync, master level */
};
enum { LS_SINE, LS_RAMP, LS_TRI, LS_PULSE, LS_DDSAW, LS_SAW, LS_RANDOM, NLS };
enum { DIR_FWD, DIR_REV, DIR_PING, DIR_RND };
enum { GR_OFF, GR_A, GR_B, GR_C, GR_RND };
#define NCLK 11u                                /* the tracks' clock: /8 /4 /3 /2 x3/4 x1 x3/2 x2 x3 x4 x8 (x3/4, x3/2: triplets) */
#define CLK_X1 5u
#define LDEP_0 64u                              /* an LFO depth of 0 (ldep[]: 1..127 = -63..+63) */

typedef struct {
    uint8_t step[NTRK][NSTEP];                  /* ST_ bits */
    uint8_t xstep[NTRK][NSTEP];                 /* ratchet and condition */
    uint8_t lock[NTRK][NSTEP][NKNOB];           /* a step's knob values (NOLOCK: the voice's own) */
} pattern_t;

typedef struct {
    pattern_t pat[NPAT];
    uint8_t start[NTRK];                        /* the loop's first step 0..15 */
    uint8_t len[NTRK];                          /* 1..16 per track */
    uint8_t clk[NTRK];                          /* 0..NCLK-1 */
    uint8_t dir[NTRK];                          /* DIR_ */
    uint8_t shuf[NTRK];                         /* 0..15: swing per track */
    uint8_t groove[NTRK];                       /* GR_ */
    uint8_t bpm, chain, glide, pad0;            /* 40..250; the chain: 1 = off, 2..16 patterns from A1; glide 0..127 */
    uint8_t mute, solo;                         /* bit per track */
    uint8_t vp[NTRK][NVP];
    uint8_t ldep[NTRK][NKNOB];                  /* the LFO's depth on each knob of each voice (LDEP_0: none) */
    uint8_t fx[NFX];
    uint8_t pad[8];
    uint32_t magic;                             /* PROJ_MAGIC: a valid project */
} project_t;
#define PROJ_MAGIC 0x33504F53u                  /* "SOP3" (nothing older was ever released) */
_Static_assert(sizeof(project_t) < 16372u, "a project is one slot (4 sectors)");

/* a kit of your own (KIT page: SAVE): the four voices, their LFO depths, the master section */
typedef struct {
    uint8_t vp[NTRK][NVP];
    uint8_t ldep[NTRK][NKNOB];
    uint8_t fx[NFX];
    uint32_t magic;
} ukit_t;
#define KIT_MAGIC 0x4B504F53u                   /* "SOPK" */
