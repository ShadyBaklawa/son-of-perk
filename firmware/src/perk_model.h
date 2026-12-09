/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk: the project (what is saved) and the names of things. One project = one blob (< 4 KiB). */
#pragma once
#include <stdint.h>
#include <stddef.h>

#define NSTEP 16u
#define NPAT 4u                                 /* A B C D */
#define NTRK 4u                                 /* four voices, four tracks */
#define NVP 12u                                 /* parameters per voice */
#define NFX 16u                                 /* the master section */

/* a step */
#define ST_ON 1u
#define ST_ACC 2u

/* a voice: the same eight knobs on every voice (TUNE DECAY P1 P2 / CUTOFF DRIVE SEND LEVEL), three switches */
enum {
    VP_TUNE, VP_DECAY, VP_P1, VP_P2,
    VP_CUT, VP_DRIVE, VP_SEND, VP_LEVEL,
    VP_ALGO, VP_MODE, VP_VCF, VP_PAD,
};
enum { VCF_LP, VCF_BP, VCF_HP };

/* the master: the delay, its modulation, the compressor, the output */
enum {
    FX_DTIME, FX_DFB, FX_DRANGE, FX_DTONE,      /* delay: time, feedback, SHORT / LONG, DARK / BRIGHT */
    FX_DRATE, FX_DDEPTH, FX_DRET, FX_DPAD,      /* its own sine LFO on the time; the return level */
    FX_CTHR, FX_CAMT, FX_CREL, FX_CGAIN,        /* compressor: threshold, amount, release, make-up gain */
    FX_MDRIVE, FX_VOL, FX_PAD1, FX_PAD2,        /* master drive, volume */
};

typedef struct {
    uint8_t step[NPAT][NTRK][NSTEP];            /* ST_ bits */
    uint8_t len[NTRK];                          /* 1..16 per track */
    uint8_t bpm, swing;                         /* 40..250; 0..100 % */
    uint8_t mute, solo;                         /* bit per track */
    uint8_t vp[NTRK][NVP];
    uint8_t fx[NFX];
    uint8_t pad[8];
    uint32_t magic;                             /* PROJ_MAGIC: a valid project */
} project_t;
#define PROJ_MAGIC 0x31504F53u                  /* "SOP1" */
_Static_assert(sizeof(project_t) < 4000u, "a project is one blob");
