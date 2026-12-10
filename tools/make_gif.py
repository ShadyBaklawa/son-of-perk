#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The screen as it plays, as an animated GIF for the README: docs/showcase/sop-live.gif.
The firmware source runs on this computer (tests/host.c's film mode: a frame every 1/FPS s) through a test script.

  python3 tools/make_gif.py [tests/scripts/screens.txt] [FPS]
"""
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = sys.argv[1] if len(sys.argv) > 1 else "tests/scripts/screens.txt"
FPS = int(sys.argv[2]) if len(sys.argv) > 2 else 12
SIZE = 320

film = ROOT / "build/film"
film.mkdir(parents=True, exist_ok=True)
for old in film.glob("f-*.ppm"):
    old.unlink()
exe = ROOT / "build/host/perk"
subprocess.run(["cc", "-O2", "-Wall", "-Wno-unused-function", "-DDINGHY_HOST", '-DAPP_VER="dev"', "-Ifirmware/hal",
                "-Ifirmware/src", "-Ifirmware/gen", "-o", str(exe), "firmware/src/perk.c"], cwd=ROOT, check=True)
subprocess.run([str(exe), str(film / "f"), SCRIPT, str(FPS)], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)

frames = []
for p in sorted(film.glob("f-*.ppm")):
    im = Image.open(p).convert("RGB")
    if not frames and im.getbbox() is None:      # (the black frames before the first draw)
        continue
    frames.append(im.resize((SIZE, SIZE), Image.NEAREST).quantize(colors=64, method=Image.Quantize.MEDIANCUT))
out = ROOT / "docs/showcase/sop-live.gif"
out.parent.mkdir(parents=True, exist_ok=True)
frames[0].save(out, save_all=True, append_images=frames[1:], duration=round(1000 / FPS), loop=0, optimize=True)
print("gif ->", out.relative_to(ROOT), len(frames), "frames,", out.stat().st_size // 1024, "KB")
