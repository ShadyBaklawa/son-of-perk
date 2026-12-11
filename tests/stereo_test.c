/* SPDX-License-Identifier: GPL-3.0-only */
/* Son of Perk 0.9: stereo. PAN (the middle: both sides as before; hard left: nothing right), the delay's PING (echoes
 * left and right in turn), BIT keeping the sides apart (a stutter of the left alone leaves the right silent).
 *   cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/stereo_test tests/stereo_test.c && build/host/stereo_test */
#include <stdio.h>
#include <string.h>
#include "perk_model.h"
static project_t P;
#include "perk_dsp.h"
#include "perk_voice.c"
#include "perk_seq.c"
#include "perk_bit.c"
#include "perk_big.c"
#include "perk_fat.c"
#include "perk_fx.c"

static int fails;
static void check(const char *what, int ok, long got)
{
    printf("%s %s (%ld)\n", ok ? "ok  " : "FAIL", what, got);
    if (!ok) fails++;
}
static void fx_defaults(void)
{
    static const uint8_t FX0[NFX] = {70, 50, 1, 0,  20, 10, 70, 0,  80, 50, 60, 30,  0, 64, 0, 0,  LS_SINE, 64, 1, 0};
    memcpy(P.fx, FX0, NFX); bx_default(P.bx);
    memset(&D, 0, sizeof D); D.cgain = 32767; memset(dl_buf, 0, sizeof dl_buf); lim_env = LIM_CEIL;
}
/* a V1 hit at PAN p: the peak of each side */
static void pan_peaks(int8_t p, int32_t *pl, int32_t *pr)
{
    static const uint8_t Q[NVP] = {40, 70, 60, 50, 127, 0, 0, 127, 0, 0, VCF_LP, 0};
    int32_t l[32], r[32], s[32];
    uint32_t b, i;
    memset(V, 0, sizeof V); memcpy(P.vp[0], Q, NVP); P.vp[0][VP_PAN] = (uint8_t)p;
    voice_trigger(0, 127, 0);
    *pl = *pr = 0;
    for (b = 0; b < 300u; b++) {
        memset(l, 0, sizeof l); memset(r, 0, sizeof r); memset(s, 0, sizeof s);
        voices_render2(l, r, s, 32);
        for (i = 0; i < 32u; i++) {
            if ((l[i] < 0 ? -l[i] : l[i]) > *pl) *pl = l[i] < 0 ? -l[i] : l[i];
            if ((r[i] < 0 ? -r[i] : r[i]) > *pr) *pr = r[i] < 0 ? -r[i] : r[i];
        }
    }
}

int main(void)
{
    int32_t pl, pr;
    /* PAN */
    pan_peaks(0, &pl, &pr);
    check("PAN MID: both sides the same", pl == pr && pl > 4000, pl - pr);
    {
        int32_t mid = pl;
        pan_peaks(-63, &pl, &pr);
        check("PAN L63: the left as in the middle", pl == mid, pl);
        check("PAN L63: nothing on the right", pr == 0, pr);
        pan_peaks(63, &pl, &pr);
        check("PAN R63: nothing on the left", pl == 0, pl);
        pan_peaks(32, &pl, &pr);
        check("PAN R32: the left about half", pl > mid * 4 / 10 && pl < mid * 6 / 10, pl * 100 / mid);
    }
    /* PING: an impulse into the delay, 100 ms: the left at 100, the right at 200, the left at 300 ms */
    {
        static int32_t L[44100], R[44100];
        int32_t l[32], r[32], s[32], o[64];
        uint32_t b, i, n = 0;
        fx_defaults();
        P.fx[FX_DRANGE] = DR_PING; P.fx[FX_DFB] = 100; P.fx[FX_DRET] = 127; P.fx[FX_DDEPTH] = 0; P.fx[FX_CAMT] = 0;
        P.fx[FX_DTIME] = 0;
        {   /* TIME for ~100 ms in LONG: lo + (hi - lo) x^2 / 16129 = 4410 */
            uint32_t x = 0;
            while ((1764u + (44100u - 1764u) * x * x / 16129u) < 4410u) x++;
            P.fx[FX_DTIME] = (uint8_t)x;
        }
        D.t_q8 = (int32_t)dl_target_q8();
        for (b = 0; b < 44100u / 32u; b++) {
            memset(l, 0, sizeof l); memset(r, 0, sizeof r); memset(s, 0, sizeof s);
            if (b == 0) s[0] = 20000;
            fx_render(l, r, s, o, 32);
            for (i = 0; i < 32u; i++, n++) { L[n] = o[2 * i]; R[n] = o[2 * i + 1]; }
        }
        {
            uint32_t t = (uint32_t)(D.t_q8 >> 8), k, al = 0, ar = 0, bl = 0, br = 0, cl = 0, cr = 0;
            for (k = 0; k < 200u; k++) {   /* around t, 2t, 3t */
                uint32_t a = t - 100u + k, b2 = 2u * t - 100u + k, c = 3u * t - 100u + k;
                if ((uint32_t)(L[a] < 0 ? -L[a] : L[a]) > al) al = (uint32_t)(L[a] < 0 ? -L[a] : L[a]);
                if ((uint32_t)(R[a] < 0 ? -R[a] : R[a]) > ar) ar = (uint32_t)(R[a] < 0 ? -R[a] : R[a]);
                if ((uint32_t)(L[b2] < 0 ? -L[b2] : L[b2]) > bl) bl = (uint32_t)(L[b2] < 0 ? -L[b2] : L[b2]);
                if ((uint32_t)(R[b2] < 0 ? -R[b2] : R[b2]) > br) br = (uint32_t)(R[b2] < 0 ? -R[b2] : R[b2]);
                if ((uint32_t)(L[c] < 0 ? -L[c] : L[c]) > cl) cl = (uint32_t)(L[c] < 0 ? -L[c] : L[c]);
                if ((uint32_t)(R[c] < 0 ? -R[c] : R[c]) > cr) cr = (uint32_t)(R[c] < 0 ? -R[c] : R[c]);
            }
            printf("     PING at %u frames: t L %u R %u, 2t L %u R %u, 3t L %u R %u\n", t, al, ar, bl, br, cl, cr);
            check("PING: the 1st echo on the left", al > 1000u && ar < al / 20u, (long)al);
            check("PING: the 2nd on the right, one feedback down", br > 1000u && br < al && bl < br / 20u, (long)br);
            check("PING: the 3rd on the left again, lower still", cl > 300u && cl < br && cr < cl / 20u, (long)cl);
        }
    }
    /* BIT, the sides apart: the left alone in, BIT on (bits, rate, a stutter): nothing on the right */
    {
        int32_t l[32], r[32], s[32], o[64], peak_r = 0, peak_l = 0;
        uint32_t b, i;
        fx_defaults();
        P.fx[FX_DRET] = 0; P.fx[FX_DFB] = 0; P.fx[FX_CAMT] = 0;
        P.bx[BX_MIX] = 127; P.bx[BX_SR] = 24; P.bx[BX_ACT] = 0xF0;
        for (b = 0; b < 2000u; b++) {
            if (b == 1000u) P.bx[BX_HOLD] = 1;
            for (i = 0; i < 32u; i++) { l[i] = sin15((b * 32u + i) * 40000000u) / 2; r[i] = 0; s[i] = 0; }
            fx_render(l, r, s, o, 32);
            for (i = 0; i < 32u; i++) {
                if ((o[2 * i] < 0 ? -o[2 * i] : o[2 * i]) > peak_l) peak_l = o[2 * i] < 0 ? -o[2 * i] : o[2 * i];
                if ((o[2 * i + 1] < 0 ? -o[2 * i + 1] : o[2 * i + 1]) > peak_r) peak_r = o[2 * i + 1] < 0 ? -o[2 * i + 1] : o[2 * i + 1];
            }
        }
        check("BIT on the left alone: the left sounds", peak_l > 3000, peak_l);
        check("BIT on the left alone: the right silent (bits, rate, stutter)", peak_r < 64, peak_r);
    }
    printf(fails ? "STEREO TEST FAILED (%d)\n" : "STEREO TEST PASSED\n", fails);
    return fails != 0;
}
