#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Twelve real screens in a grid, for the README: docs/showcase/sop-screens.png.
Runs the firmware source on this computer (tests/run_host.sh) with three of the test scripts and picks its shots.

  python3 tools/make_showcase.py
"""
import shutil
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from make_banner import text, text_w, OFF, PANEL, DARK, GREY  # noqa: E402  (the 5x7 font and palette)

# (script, shot ms, caption)
PICK = [
    ("screens", 1000, "V1 SOUND"),
    ("hd01_pages", 2700, "CHORD STRUM"),
    ("hd01_pages", 3200, "DIGI BYTES"),
    ("screens", 2900, "V2 OUT"),
    ("bass_pages", 800, "BASS"),
    ("bass_pages", 3000, "BASS SPECTRUM"),
    ("screens", 5800, "SEQ SCOPES"),
    ("hd01_pages", 1700, "SEQ TEMPO"),
    ("bass_pages", 4300, "BASS MOD"),
    ("screens", 7900, "SIGNAL PATH"),
    ("bass_pages", 7000, "DELAY"),
    ("hd01_pages", 700, "MIDI"),
]
TMP = ROOT / "build/showcase"
TMP.mkdir(parents=True, exist_ok=True)
for script in sorted({p[0] for p in PICK}):
    for old in (ROOT / "build/host").glob("perk-*.png"):
        old.unlink()
    subprocess.run(["sh", "tests/run_host.sh", f"tests/scripts/{script}.txt"], cwd=ROOT, check=True,
                   stdout=subprocess.DEVNULL)
    for png in (ROOT / "build/host").glob("perk-*.png"):
        shutil.move(png, TMP / f"{script}-{png.name}")

S, G, CAP, COLS = 360, 24, 34, 4
rows = (len(PICK) + COLS - 1) // COLS
W, H = COLS * S + (COLS + 1) * G, rows * (S + CAP) + (rows + 1) * G
im = Image.new("RGB", (W, H), OFF)
d = ImageDraw.Draw(im)
for i, (script, ms, cap) in enumerate(PICK):
    x = G + (i % COLS) * (S + G)
    y = G + (i // COLS) * (S + CAP + G)
    d.rectangle([x - 4, y - 4, x + S + 3, y + S + CAP + 3], fill=PANEL, outline=DARK, width=2)
    im.paste(Image.open(TMP / f"{script}-perk-{ms}.png").resize((S, S), Image.NEAREST), (x, y))
    text(d, x + (S - text_w(cap, 3)) // 2, y + S + 8, cap, 3, GREY)
out = ROOT / "docs/showcase/sop-screens.png"
out.parent.mkdir(parents=True, exist_ok=True)
im.save(out, optimize=True)
print("showcase ->", out.relative_to(ROOT))
