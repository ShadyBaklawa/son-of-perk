#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The 16 factory presets as cards, for the README: docs/showcase/sop-presets.png. Each card is the preset's name,
2.5 s of its sound (the scope) and its spectrum (16 bands), all from the firmware source run on this computer
(tests/scripts/presets_tour.txt: SEL + HOME every 3 s, so DUST first and STORM, the start-up kit, last).

  python3 tools/make_presets.py
"""
import re
import subprocess
import sys
import wave
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from make_banner import text, text_w, WHITE, GREY, DARK, PANEL, OFF, ORANGE, RED, AMBER  # noqa: E402

# The presets in perk.c's order (the first 16 names of its table)
src = (ROOT / "firmware/src/perk.c").read_text()
NAMES = re.findall(r'^    \{"([A-Z]+)"', src, re.M)[:16]
ORDER = NAMES[1:] + NAMES[:1]                    # the tour's order: SEL + HOME from STORM goes to DUST first

subprocess.run(["sh", "tests/run_host.sh", "tests/scripts/presets_tour.txt"], cwd=ROOT, check=True,
               stdout=subprocess.DEVNULL)
w = wave.open(str(ROOT / "build/host/perk.wav"))
sr, ch = w.getframerate(), w.getnchannels()
pcm = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").reshape(-1, ch).astype(np.float32).mean(axis=1)

CW, CH, G, COLS = 420, 190, 20, 4
rows = (len(ORDER) + COLS - 1) // COLS
W, H = COLS * CW + (COLS + 1) * G, rows * CH + (rows + 1) * G
im = Image.new("RGB", (W, H), OFF)
d = ImageDraw.Draw(im)
for k, name in enumerate(ORDER):
    t0 = 1.0 + k * 3.0 + 0.25                    # a quarter second after the load, for 2.5 s
    seg = pcm[int(t0 * sr):int((t0 + 2.5) * sr)]
    x, y = G + (k % COLS) * (CW + G), G + (k // COLS) * (CH + G)
    full = NAMES.index(name) >= 8                # TOXIC .. FURNACE also set the master section
    edge = RED if full else ORANGE
    d.rectangle([x, y, x + CW, y + CH], fill=PANEL, outline=DARK, width=2)
    d.rectangle([x, y, x + 8, y + CH], fill=edge)
    text(d, x + 22, y + 14, name, 4, edge)
    tag = "FULL PRESET" if full else "KIT"
    text(d, x + CW - 14 - text_w(tag, 2), y + 20, tag, 2, GREY)
    text(d, x + CW - 14 - text_w("%02d" % (NAMES.index(name) + 1), 2), y + 40, "%02d" % (NAMES.index(name) + 1), 2,
         DARK)
    # the scope
    sx0, sx1, sy0, sy1 = x + 22, x + CW - 14, y + 62, y + 132
    mid = (sy0 + sy1) / 2
    d.line([sx0, mid, sx1, mid], fill=(40, 40, 40))
    cols = sx1 - sx0
    peak = max(1.0, float(np.abs(seg).max()))
    for i in range(cols):
        part = seg[i * len(seg) // cols:(i + 1) * len(seg) // cols]
        lo, hi = float(part.min()) / peak, float(part.max()) / peak
        d.line([sx0 + i, mid - hi * 33, sx0 + i, mid - lo * 33], fill=AMBER if full else ORANGE)
    # the spectrum: 16 bands, 40 Hz .. 16 kHz, log spaced, as LED columns
    spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    freqs = np.fft.rfftfreq(len(seg), 1 / sr)
    edges = np.geomspace(40, 16000, 17)
    bands = np.array([spec[(freqs >= a) & (freqs < b)].sum() + 1e-9 for a, b in zip(edges[:-1], edges[1:])])
    db = 10 * np.log10(bands / bands.max())
    lvl = np.clip((db + 48) / 48 * 6, 0, 6).round().astype(int)
    bw = (CW - 36) // 16
    for b in range(16):
        bx = x + 22 + b * bw
        for r in range(6):
            on = r < lvl[b]
            col = (RED if r >= 5 else AMBER if r >= 3 else WHITE) if on else (34, 34, 34)
            d.rectangle([bx, y + CH - 14 - r * 7 - 5, bx + bw - 4, y + CH - 14 - r * 7], fill=col)

out = ROOT / "docs/showcase/sop-presets.png"
out.parent.mkdir(parents=True, exist_ok=True)
im.save(out, optimize=True)
print("presets ->", out.relative_to(ROOT), ", ".join(ORDER))
