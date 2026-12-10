#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Son of Perk: write firmware/src/perk_tables.h (the chip has no double and no exp/tan: everything is a table).

  python3 tools/gen_tables.py
"""
import math
from pathlib import Path

FS = 44100
OUT = Path(__file__).resolve().parent.parent / "firmware" / "src" / "perk_tables.h"


def arr(name, ctype, vals, per=8):
    lines = [f"static const {ctype} {name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), per):
        lines.append("    " + ", ".join(str(v) + ("u" if ctype.startswith("uint") else "") for v in vals[i:i + per]) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */",
           "/* Son of Perk tables: written by tools/gen_tables.py, do not edit. */",
           "#pragma once", "#include <stdint.h>", ""]

    # sine, 1024 points + 1 guard (linear interpolation), Q15
    sine = [round(32767 * math.sin(2 * math.pi * i / 1024)) for i in range(1025)]
    out.append("/* one sine cycle, Q15, 1024 points and a guard */")
    out.append(arr("SINE_T", "int16_t", sine, 16))
    out.append("")

    # phase increment per MIDI note: f * 2^32 / FS
    inc = [min(round(440 * 2 ** ((n - 69) / 12) * 2 ** 32 / FS), 2 ** 31 - 1) for n in range(128)]
    out.append("/* phase increment of MIDI note n at 44.1 kHz: f * 2^32 / 44100 */")
    out.append(arr("INC_NOTE", "uint32_t", inc, 6))
    out.append("")

    # semitone fractions for fine pitch: 2^(i/16/12) Q16, i = 0..15 (1/16 semitone)
    fine = [round(65536 * 2 ** (i / 16 / 12)) for i in range(16)]
    out.append("/* 2^(i / 192): sixteenths of a semitone, Q16 */")
    out.append(arr("FINE_Q16", "uint32_t", fine, 8))
    out.append("")

    # decay: per-sample multiplier (Q32) to fall 60 dB in t60, t60 from 8 ms to 6 s over 128 steps (exponential)
    t_lo, t_hi = 0.008, 6.0
    dk = []
    for i in range(128):
        t60 = t_lo * (t_hi / t_lo) ** (i / 127)
        k = 10 ** (-3 / (t60 * FS))
        dk.append(min(round(k * 2 ** 32), 2 ** 32 - 1))
    out.append(f"/* exponential decay, -60 dB in {t_lo * 1000:.0f} ms .. {t_hi:.0f} s: env = env * k >> 32 each sample */")
    out.append(arr("DECAY_K", "uint32_t", dk, 6))
    out.append("")
    # the decay times in ms (for the screen)
    dms = [round(t_lo * (t_hi / t_lo) ** (i / 127) * 1000) for i in range(128)]
    out.append("/* DECAY_K's times in ms (the screen) */")
    out.append(arr("DECAY_MS", "uint16_t", dms, 16))
    out.append("")

    # SVF (zero delay feedback) g = tan(pi fc / fs), Q16, fc 25 Hz .. 18 kHz over 128 steps
    f_lo, f_hi = 25.0, 18000.0
    g = []
    hz = []
    for i in range(128):
        fc = f_lo * (f_hi / f_lo) ** (i / 127)
        g.append(round(math.tan(math.pi * fc / FS) * 65536))
        hz.append(round(fc))
    out.append(f"/* filter: g = tan(pi fc / fs) Q16, fc {f_lo:.0f} Hz .. {f_hi / 1000:.0f} kHz */")
    out.append(arr("SVF_G", "uint32_t", g, 8))
    out.append("")
    out.append("/* SVF_G's cutoffs in Hz (the screen) */")
    out.append(arr("SVF_HZ", "uint16_t", hz, 16))
    out.append("")

    # sample playback: 2^48 / INC_NOTE[60], so (inc_n16(n * 16) * RECIP60) >> 32 is the pitch ratio of n against C4, Q16
    out.append("/* 2^48 / INC_NOTE[60]: the pitch ratio of a note against C4, Q16, is inc * RECIP60 >> 32 */")
    out.append(f"#define RECIP60 {round(2 ** 48 / inc[60])}u")
    out.append("")

    # the reverb (at half rate): RT60 0.12 s .. 21.6 s; the gain per frame for -60 dB in that time, Q31
    rfs = FS / 2
    rd, rms = [], []
    for i in range(128):
        rt = 0.12 * 180 ** (i / 127)
        rd.append(min(2 ** 31 - 1, round(2 ** 31 * 10 ** (-3 / (rt * rfs)))))
        rms.append(round(rt * 1000))
    out.append("/* the reverb: TIME 0..127 -> RT60 0.12 .. 21.6 s; the gain per half-rate frame for -60 dB in it, Q31 */")
    out.append(arr("RV_DECAY", "uint32_t", rd, 6))
    out.append("")
    out.append("/* RV_DECAY's times in ms (the screen) */")
    out.append(arr("RV_MS", "uint16_t", rms, 16))
    out.append("")


    # the bass (perk_bass.c): its nine spectra, 32 partials each, Q15 (the strongest 32767; a minus: that partial inverted)
    def spec(w, k):
        odd = k % 2 == 1
        if w == 0: return 1 / k                                     # SAW
        if w == 1: return (1 / k) * (2.2 if not odd else 1.0)       # DUAL: a saw and its octave
        if w == 2: return 1 / math.sqrt(k)                          # BRIGHT: a saw that falls slower
        if w == 3: return 1 / k if odd else 0.0                     # SQUARE
        if w == 4: return abs(math.sin(math.pi * k / 4)) / k        # PULSE 25 %
        if w == 5: return abs(math.sin(math.pi * k / 8)) / k        # NARROW 12.5 %
        if w == 6: return 1.0                                       # IMPULSE: every partial alike
        if w == 7: return (1 if (k // 2) % 2 == 0 else -1) / (k * k) if odd else 0.0   # TRIANGLE
        return (1 / k) * (1 + 3 * math.exp(-((k - 7) / 2.0) ** 2))  # FORMANT: a bump around the 7th
    spc = []
    for w in range(9):
        row = [spec(w, k) for k in range(1, 33)]
        m = max(abs(x) for x in row)
        spc += [round(32767 * x / m) for x in row]
    out.append("/* the bass: nine spectra (SAW DUAL BRIGHT, SQUARE PULSE NARROW, IMPULSE TRIANGLE FORMANT), 32 partials, Q15 */")
    out.append(arr("BASS_SPEC", "int16_t", spc, 16))
    out.append("")
    out.append("/* log2(k) Q8, k = 0..32 (the periodic filter's LOG mode) */")
    out.append(arr("LOG2_Q8", "uint16_t", [0] + [round(256 * math.log2(k)) for k in range(1, 33)], 11))
    out.append("")
    out.append("/* each partial's share of the beating, Q8 (-256..256): a fixed spread */")
    out.append(arr("BEAT_SPREAD", "int16_t", [round(256 * math.sin(k * 2.39996)) for k in range(1, 33)], 16))
    out.append("")
    OUT.write_text("\n".join(out) + "\n")
    print("tables ->", OUT)


if __name__ == "__main__":
    main()
