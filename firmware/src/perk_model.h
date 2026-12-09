/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the project (what is saved) and the names of things. One project = one blob (< 4 KiB). */
#pragma once
#include <stdint.h>
#include <stddef.h>

#define NSTEP 16u
#define NPAT 4u                                 /* A B C D */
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
    VP_ALGO, VP_MODE, VP_VCF, VP_LDEST,         /* LDEST: what the LFO moves (0 none, 1..8 the knobs) */
    VP_LDEPTH, VP_PAD13, VP_PAD14, VP_PAD15,    /* its depth here, 0..127 */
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
#define NCLK 9u                                 /* the tracks' clock: /8 /4 /3 /2 x1 x2 x3 x4 x8 */
#define CLK_X1 4u

typedef struct {
    uint8_t step[NPAT][NTRK][NSTEP];            /* ST_ bits */
    uint8_t xstep[NPAT][NTRK][NSTEP];           /* ratchet and condition */
    uint8_t lock[NPAT][NTRK][NSTEP][NKNOB];     /* a step's knob values (NOLOCK: the voice's own) */
    uint8_t len[NTRK];                          /* 1..16 per track */
    uint8_t clk[NTRK];                          /* 0..8: /8 .. x8 */
    uint8_t dir[NTRK];                          /* DIR_ */
    uint8_t shuf[NTRK];                         /* 0..15: swing per track */
    uint8_t groove[NTRK];                       /* GR_ */
    uint8_t bpm, chain;                         /* 40..250; the chain: 1 = A only, 2 = A B, 3 = A B C, 4 = A B C D */
    uint8_t mute, solo;                         /* bit per track */
    uint8_t vp[NTRK][NVP];
    uint8_t fx[NFX];
    uint8_t pad[8];
    uint32_t magic;                             /* PROJ_MAGIC: a valid project */
} project_t;
#define PROJ_MAGIC 0x32504F53u                  /* "SOP2" (0.1 was never released: its "SOP1" is not loaded) */
_Static_assert(sizeof(project_t) < 4000u, "a project is one blob");
