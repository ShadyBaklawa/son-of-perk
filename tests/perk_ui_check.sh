#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Son of Perk's panel on the host (tests/scripts/ui.txt), checked on the screen: what each press should have drawn.
set -e
cd "$(dirname "$0")/.."
rm -f build/host/perk-*.png
sh tests/run_host.sh tests/scripts/ui.txt >/dev/null
python3 - <<'PY'
import sys
from PIL import Image
GRID_Y, ROW_H = 52, 34                                  # (perk.c)
def shot(ms): return Image.open("build/host/perk-%d.png" % ms).convert("RGB")   # (480 x 480: the screen x 2)
def px(im, t, s, top=False): return im.getpixel((2 * (8 + s * 14 + 6), 2 * (GRID_Y + t * ROW_H + (1 if top else 16))))
def on(im, t, s): return max(px(im, t, s)) > 120
def row(im, t): return "".join(("X" if min(px(im, t, s, True)) > 240 else "#") if on(im, t, s) else "." for s in range(16))
ok = True
def check(name, cond, got=""):
    global ok
    print(("ok   " if cond else "FAIL ") + name + (("  (" + got + ")") if not cond else "")); ok &= cond
a = shot(600)
check("V3 selected, tap: step 2 on", on(a, 2, 1), row(a, 2))
b = shot(1300)
check("hold: step 3 on and accented (white top)", row(b, 2)[:5] == ".#X.X", row(b, 2))
m = px(shot(1500), 2, 4)
check("ENV mutes V3: its steps grey", abs(m[0] - m[1]) < 20 and abs(m[1] - m[2]) < 20, str(m))
c = shot(1900)
check("SEQ K3: V3 12 steps long (13..16 dark)", max(px(c, 2, 12)) < 30 and on(c, 2, 4), row(c, 2))
d = shot(2300)
check("A held + D: D is a copy of A (the top line says D)", row(d, 2)[:5] == ".#X.X" and row(d, 0) == row(shot(1900), 0), row(d, 2))
check("tap after SAVE changed the pattern", row(shot(2650), 2)[0] == "#", row(shot(2650), 2))
e = shot(2900)
check("SEL + SAVE loads the saved project: the change is gone", row(e, 2)[:5] == ".#X.X", row(e, 2))
sys.exit(0 if ok else 1)
PY
