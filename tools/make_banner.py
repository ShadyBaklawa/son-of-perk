#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Son of Perk's README banner, drawn in the firmware's own 5x7 font and palette, with a scope trace of the
firmware's own sound: docs/brand/sop-banner.png.

  sh tests/run_host.sh tests/scripts/demo.txt     # build/host/perk.wav (the demo, from the real firmware source)
  python3 tools/make_banner.py [build/host/perk.wav] [docs/brand/sop-banner.png]
"""
import re
import struct
import sys
import wave
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
WAV = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build/host/perk.wav"
OUT = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "docs/brand/sop-banner.png"

# The screen's colours (firmware/src/perk.c, I_*)
WHITE, GREY, DARK = (225, 225, 220), (160, 160, 155), (60, 60, 60)
PANEL, OFF = (22, 22, 22), (14, 14, 14)
ORANGE, RED, AMBER = (255, 110, 20), (230, 40, 30), (255, 190, 40)

# The firmware's 5x7 font, read from the header it is compiled from
FONT = {}
for line in (ROOT / "firmware/gen/perk_font5.h").read_text().splitlines():
    m = re.match(r"\s*\{([^}]*)\},\s*/\* '(.)' \*/", line)
    if m:
        FONT[m.group(2)] = [int(x, 16) for x in m.group(1).split(",")]
FONT[" "] = [0] * 7


def text(d, x, y, s, px, col, ghost=None, gap=1):
    """Dot-matrix text: each font pixel a px-sized square; unlit dots in ghost (an LED matrix)."""
    for ch in s.upper():
        if ch == " ":
            x += 6 * px
            continue
        rows = FONT.get(ch, FONT["?"])
        for r, bits in enumerate(rows):
            for c in range(5):
                on = bits & (1 << (4 - c))
                col_ = col if on else ghost
                if col_:
                    x0, y0 = x + c * px, y + r * px
                    d.rectangle([x0, y0, x0 + px - 1 - gap, y0 + px - 1 - gap], fill=col_)
        x += 6 * px
    return x


def text_w(s, px):
    return len(s) * 6 * px - px


def main():
    W, H = 1800, 520
    im = Image.new("RGB", (W, H), OFF)
    d = ImageDraw.Draw(im)

    # The plate: a panel with a frame, corner screws and a fine grid (the screen's grid at y128)
    M = 24
    d.rectangle([M, M, W - M - 1, H - M - 1], fill=PANEL, outline=DARK, width=3)
    for gx in range(M + 40, W - M, 40):
        d.line([gx, M + 3, gx, H - M - 4], fill=(28, 28, 28))
    for gy in range(M + 40, H - M, 40):
        d.line([M + 3, gy, W - M - 4, gy], fill=(28, 28, 28))
    for sx, sy in ((M + 22, M + 22), (W - M - 22, M + 22), (M + 22, H - M - 22), (W - M - 22, H - M - 22)):
        d.ellipse([sx - 9, sy - 9, sx + 9, sy + 9], fill=(40, 40, 40), outline=DARK, width=2)
        d.line([sx - 6, sy - 6, sx + 6, sy + 6], fill=(14, 14, 14), width=3)

    # Title: SON OF PERK, the 5x7 font as an LED matrix
    px = 22
    title = "SON OF PERK"
    tx = (W - text_w(title, px)) // 2
    text(d, tx, 70, title, px, ORANGE, ghost=(34, 30, 28), gap=3)

    # Nameplate line
    sub = "4-VOICE DRUM SYNTH  /  M-VAVE FM-1 FIRMWARE"
    spx = 5
    text(d, (W - text_w(sub, spx)) // 2, 248, sub, spx, WHITE, gap=1)

    # The scope: 4 seconds of the demo, as the TELEMETRY view would draw it
    sy0, sy1 = 296, 418
    sx0, sx1 = M + 60, W - M - 60
    d.rectangle([sx0 - 8, sy0 - 8, sx1 + 8, sy1 + 8], outline=DARK, width=2)
    mid = (sy0 + sy1) // 2
    for gx in range(sx0, sx1 + 1, (sx1 - sx0) // 16):
        d.line([gx, sy0, gx, sy1], fill=(34, 34, 34))
    d.line([sx0, mid, sx1, mid], fill=DARK)
    try:
        w = wave.open(str(WAV))
        n, ch = w.getnframes(), w.getnchannels()
        start = int(1.0 * w.getframerate())
        span = min(n - start, 4 * w.getframerate())
        w.setpos(start)
        raw = w.readframes(span)
        s = struct.unpack("<%dh" % (len(raw) // 2), raw)
        mono = [(s[i] + s[i + 1]) / 2 if ch == 2 else s[i] for i in range(0, len(s), ch)]
        cols = sx1 - sx0
        per = max(1, len(mono) // cols)
        peak = max(1, max(abs(v) for v in mono))
        half = (sy1 - sy0) / 2 - 4
        for i in range(cols):
            seg = mono[i * per:(i + 1) * per] or [0]
            lo, hi = min(seg) / peak, max(seg) / peak
            x = sx0 + i
            d.line([x, mid - hi * half, x, mid - lo * half], fill=AMBER if (i // 8) % 2 else ORANGE)
    except (FileNotFoundError, wave.Error):
        text(d, sx0 + 20, mid - 10, "RUN TESTS/RUN_HOST.SH FIRST", 3, RED)

    # Footer marks
    foot = "FM-1_847   GPL-3.0   NO SAMPLES"
    text(d, sx0 - 8, H - M - 46, foot, 3, GREY)
    v = "SYNTHESISED"
    text(d, sx1 + 8 - text_w(v, 3), H - M - 46, v, 3, GREY)
    d.rectangle([sx1 + 8 - text_w(v, 3) - 30, H - M - 46, sx1 + 8 - text_w(v, 3) - 14, H - M - 26], fill=RED)

    OUT.parent.mkdir(parents=True, exist_ok=True)
    im.save(OUT, optimize=True)
    print("banner ->", OUT.relative_to(ROOT) if OUT.is_relative_to(ROOT) else OUT)


if __name__ == "__main__":
    main()
