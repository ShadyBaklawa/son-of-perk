#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Son of Perk's signal flow, drawn in the firmware's 5x7 font and palette: docs/signal-flow.png.
It follows the code: perk_voice.c (voices_render2) for the strips, perk_fx.c (fx_render) for the master.

  python3 tools/make_signal_flow.py
"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from make_banner import text, text_w, WHITE, GREY, DARK, PANEL, OFF, ORANGE, RED, AMBER  # noqa: E402

W, H = 2000, 1000
im = Image.new("RGB", (W, H), OFF)
d = ImageDraw.Draw(im)
d.rectangle([12, 12, W - 13, H - 13], fill=PANEL, outline=DARK, width=3)
FP = 3                                   # font pixel
LINE = (120, 120, 115)


def box(x, y, w, h, label, sub=None, col=WHITE, edge=DARK, fill=(30, 30, 30)):
    d.rectangle([x, y, x + w, y + h], fill=fill, outline=edge, width=3)
    ty = y + (h - (7 * FP if not sub else 7 * FP + 6 + 7 * 2)) // 2
    text(d, x + (w - text_w(label, FP)) // 2, ty, label, FP, col)
    if sub:
        text(d, x + (w - text_w(sub, 2)) // 2, ty + 7 * FP + 6, sub, 2, GREY)
    return (x, y, w, h)


def arrow(x0, y0, x1, y1, col=LINE, wdt=3):
    d.line([x0, y0, x1, y1], fill=col, width=wdt)
    if x1 != x0:                       # horizontal head
        s = 1 if x1 > x0 else -1
        d.polygon([(x1, y1), (x1 - 12 * s, y1 - 7), (x1 - 12 * s, y1 + 7)], fill=col)
    else:
        s = 1 if y1 > y0 else -1
        d.polygon([(x1, y1), (x1 - 7, y1 - 12 * s), (x1 + 7, y1 - 12 * s)], fill=col)


# Title
text(d, 40, 36, "SIGNAL FLOW", 4, ORANGE)
text(d, 40 + text_w("SIGNAL FLOW", 4) + 30, 44, "STEREO, 44.1 KHZ, FOLLOWS PERK_VOICE.C AND PERK_FX.C", 2, GREY)

# The sequencer and LFOs, above the strips
box(40, 92, 300, 60, "SEQUENCER", "16 PATTERNS / 5 TRACKS", col=AMBER, edge=AMBER)
box(370, 92, 300, 60, "LFO PER VOICE", "LFO> ANY KNOB", col=AMBER, edge=AMBER)

# Five strips
names = [("V1", "3 ALGOS x 3 MODES"), ("V2", "3 ALGOS x 3 MODES"), ("V3", "4 ALGOS x 3 MODES"),
         ("V4", "4 ALGOS x 3 MODES"), ("BS", "ADDITIVE BASS")]
stages = [("ENV", "PITCH + AMP"), ("VCF", "LP / BP / HP"), ("DRIVE", None), ("LEVEL", None), ("PAN", "L - MID - R")]
y0, rh, gap = 190, 80, 22
SX, SW = 40, 220
CW, CG = 150, 18
mix_x = SX + SW + len(stages) * (CW + CG) + 30
send_y = y0 + 5 * (rh + gap) + 6
sb_x0 = SX + SW + 4 * (CW + CG) + 6
for r, (nm, sub) in enumerate(names):
    y = y0 + r * (rh + gap)
    box(SX, y, SW, rh, nm + " ENGINE", sub, col=ORANGE if nm != "BS" else RED, edge=ORANGE if nm != "BS" else RED)
    x = SX + SW
    for (st, ss) in stages:
        arrow(x, y + rh // 2, x + CG, y + rh // 2)
        box(x + CG, y + 8, CW, rh - 16, st, ss)
        x += CG + CW
    arrow(x, y + rh // 2, mix_x, y + rh // 2)
    # SEND: taken after LEVEL, down to the send bus
    sx = SX + SW + 4 * (CW + CG) + 6
    d.line([sx, y + rh // 2, sx, y + rh // 2 + 3], fill=AMBER, width=3)
    d.line([sx, y + rh // 2 + 3, sx, y + rh + 8], fill=AMBER, width=3)
    d.line([sx, y + rh + 8, sb_x0, y + rh + 8], fill=AMBER, width=3)

# Sequencer to the engines, LFO to the strips
arrow(190, 152, 190, y0)
for xx in range(520, SX + SW + 5 * (CW + CG) - 40, 16):
    d.line([xx, 172, xx + 8, 172], fill=AMBER, width=2)
d.line([520, 152, 520, 172], fill=AMBER, width=2)
text(d, 700, 116, "THE LFO MOVES ONE KNOB OF ITS VOICE", 2, AMBER)

# The send bus
text(d, sb_x0 + 12, send_y - 4, "SEND BUS", 2, AMBER)

# The mix bus (L / R)
d.rectangle([mix_x, y0, mix_x + 14, y0 + 5 * (rh + gap) - gap], fill=WHITE)
text(d, mix_x - 24, y0 - 40, "MIX L/R", 2, WHITE)

# The delay: send bus in, return into the mix
dx, dy, dw, dh = sb_x0 - 380, send_y + 40, 420, 100
box(dx, dy, dw, dh, "BBD DELAY", "SYNC PING VINTAGE FDBK TONE", col=AMBER, edge=AMBER)
d.line([sb_x0, y0 + rh + 8, sb_x0, send_y + 4], fill=AMBER, width=3)
arrow(sb_x0, send_y + 4, sb_x0, dy, col=AMBER)
d.line([dx + dw, dy + dh // 2, mix_x + 7, dy + dh // 2], fill=AMBER, width=3)
arrow(mix_x + 7, dy + dh // 2, mix_x + 7, y0 + 5 * (rh + gap) - gap + 2, col=AMBER)
text(d, mix_x + 20, dy + dh // 2 - 8, "RETURN", 2, AMBER)

# The master chain, top to bottom on the right
mx = mix_x + 110
mw, mh, mg = 300, 74, 30
chain = [("BIT", "BITS RATE CLIP STUTTER", RED), ("BIGGER  /  FAT", "ONE KNOB / FAT + COLOR", WHITE), ("MASTER DRIVE", None, WHITE), ("COMPRESSOR", "THR AMT REL GAIN", WHITE),
         ("VOLUME", "x0 .. x4", WHITE), ("LIMITER", "CEILING, 12 MS", WHITE), ("SOFT CLIP", None, WHITE)]
arrow(mix_x + 14, y0 + 40, mx, y0 + 40, col=WHITE)
y = y0
for i, (nm, sub, col) in enumerate(chain):
    box(mx, y, mw, mh, nm, sub, col=col, edge=col if col != WHITE else DARK)
    if i:
        arrow(mx + mw // 2, y - mg, mx + mw // 2, y)
    y += mh + mg
# Outputs
ox = mx + mw + 60
oy = y - mh - mg
arrow(mx + mw, oy + mh // 2, ox, oy + mh // 2, col=WHITE)
box(ox, oy - 70, 340, 60, "HEADPHONES / LINE", "+6 DB SWITCH: GLO > SYSTEM", col=WHITE)
box(ox, oy + 10, 340, 60, "USB AUDIO", "TO THE COMPUTER", col=WHITE)
d.line([ox - 30, oy - 40, ox - 30, oy + 40], fill=WHITE, width=3)
arrow(ox - 30, oy - 40, ox, oy - 40, col=WHITE)
arrow(ox - 30, oy + 40, ox, oy + 40, col=WHITE)

# Legend
ly = H - 60
for i, (col, lab) in enumerate([(ORANGE, "DRUM VOICE"), (RED, "BASS / BIT"), (AMBER, "MODULATION / DELAY"),
                                 (WHITE, "MASTER")]):
    x = 40 + i * 420
    d.rectangle([x, ly, x + 22, ly + 22], fill=col)
    text(d, x + 34, ly + 1, lab, 3, GREY)

out = ROOT / "docs/signal-flow.png"
im.save(out, optimize=True)
print("signal flow ->", out.relative_to(ROOT))
