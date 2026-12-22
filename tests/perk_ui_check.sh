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
GRID_Y, GRID_P = 128, 9                                 # (perk.c: the same in every view; five rows)
def sx(s): return 12 + s * 13 + s // 4                  # a step's left edge
def shot(ms): return Image.open("build/host/perk-%d.png" % ms).convert("RGB")   # (480 x 480: the screen x 2)
def px(im, t, s): return im.getpixel((2 * (sx(s) + 2), 2 * (GRID_Y + t * GRID_P + 2)))  # (clear of the marks)
def on(im, t, s): return max(px(im, t, s)) > 120
def acc(c): return c[0] > 200 and c[1] < 80               # red: an accent
def row(im, t): return "".join(("X" if acc(px(im, t, s)) else "#") if on(im, t, s) else "." for s in range(16))
ok = True
def check(name, cond, got=""):
    global ok
    print(("ok   " if cond else "FAIL ") + name + (("  (" + got + ")") if not cond else "")); ok &= cond
a = shot(600)
check("V3 selected, tap: step 2 on", on(a, 2, 1), row(a, 2))
b = shot(1300)
check("hold: step 3 on and accented (red)", row(b, 2)[:5] == ".#X.X", row(b, 2))
m = px(shot(1500), 2, 4)
check("ENV mutes V3: its steps grey", abs(m[0] - m[1]) < 20 and abs(m[1] - m[2]) < 20, str(m))
c = shot(1900)
check("SEQ K2: V3 12 steps long (13..16 dark)", max(px(c, 2, 12)) < 30 and on(c, 2, 4), row(c, 2))
d = shot(2300)
check("A held + D: D is a copy of A (the top line says D)", row(d, 2)[:5] == ".#X.X" and row(d, 0) == row(shot(1900), 0), row(d, 2))
check("tap after SAVE changed the pattern", row(shot(2650), 2)[0] == "#", row(shot(2650), 2))
e = shot(2900)
check("SEL + SAVE loads the saved project: the change is gone", row(e, 2)[:5] == ".#X.X", row(e, 2))
f = shot(3400 - 100)
check("a step held on SEQ: K1 ratchet x3 (notches), K2 a condition (a dot)",
      max(f.getpixel((2 * (sx(2) + 3), 2 * (GRID_Y + 2 * GRID_P + 6)))) < 40 and max(f.getpixel((2 * (sx(2) + 5), 2 * (GRID_Y + 2 * GRID_P + 3)))) < 40 and on(f, 2, 2),
      str(f.getpixel((2 * (sx(2) + 3), 2 * (GRID_Y + 2 * GRID_P + 6)))))
g = shot(4000)
lk = g.getpixel((2 * (sx(4) + 9), 2 * (GRID_Y + 2 * GRID_P + 1)))
check("a step held on SOUND + K1: a lock (an amber corner), the step still on", lk[0] > 200 and lk[1] > 180 and lk[2] < 120 and on(g, 2, 4), str(lk))
def top_msg(im): return sum(1 for x in range(140, 340) for y in range(4, 30) if (lambda c: c[0] > 200 and c[1] > 180 and c[2] < 120)(im.getpixel((x, y))))
check("SEL + HOME: a kit's name on top", top_msg(shot(4300)) > 30, str(top_msg(shot(4300))))
check("SEL + FX: FX OFF on top", top_msg(shot(4600)) > 30, str(top_msg(shot(4600))))
sys.exit(0 if ok else 1)
PY
# part 2 (tests/scripts/ui2.txt): the MIDI out goes to the run's output
rm -f build/host/perk-*.png
sh tests/run_host.sh tests/scripts/ui2.txt > build/host/ui2.log
python3 - <<'PY'
import sys
from PIL import Image
GRID_Y, GRID_P = 128, 9
def sx(s): return 12 + s * 13 + s // 4
def shot(ms): return Image.open("build/host/perk-%d.png" % ms).convert("RGB")
def px(im, t, s): return im.getpixel((2 * (sx(s) + 2), 2 * (GRID_Y + t * GRID_P + 2)))  # (clear of the marks)
def on(im, t, s): return max(px(im, t, s)) > 120
def n_on(im, t): return sum(on(im, t, s) for s in range(16))
def top_msg(im): return sum(1 for x in range(140, 340) for y in range(4, 30) if (lambda c: c[0] > 200 and c[1] > 180 and c[2] < 120)(im.getpixel((x, y))))
log = open("build/host/ui2.log").read()
ok = True
def check(name, cond, got=""):
    global ok
    print(("ok   " if cond else "FAIL ") + name + (("  (" + str(got) + ")") if not cond else "")); ok &= bool(cond)
check("OUT CLOCK: start and clocks go out", "MIDI out FA" in log and log.count("MIDI out F8") > 40, log.count("MIDI out F8"))
check("OUT CLOCK: stop goes out", "MIDI out FC" in log)
check("tap tempo: four taps 500 ms apart make it 120 (a message on top)", top_msg(shot(2100)) > 30, top_msg(shot(2100)))
check("live recording: V2 has more steps than the demo's 5", n_on(shot(3100), 1) > 5, n_on(shot(3100), 1))
check("bank B, key 1: editing the empty B1", n_on(shot(3600), 0) == 0 and n_on(shot(3600), 1) == 0, n_on(shot(3600), 0))
c = shot(4100)
check("step copy: hold step 1, press step 2: both on", on(c, 1, 0) and on(c, 1, 1) and n_on(c, 1) == 2, n_on(c, 1))
check("SEL + K1 on SOUND: ALL VOICES", top_msg(shot(4450)) > 30, top_msg(shot(4450)))
check("KIT page, USER 1, SAVE: saved", top_msg(shot(4750)) > 30 and "blob 0" in log, "blob 0" in log)
r = shot(4900)
check("SEL + ARP: RANDOM ALL on top, a kick on step 1", top_msg(r) > 30 and on(r, 0, 0), top_msg(r))
check("SEL + GLO right after: swapped back (a message)", top_msg(shot(5100)) > 30, top_msg(shot(5100)))
sys.exit(0 if ok else 1)
PY
# part 3 (tests/scripts/bit_demo.txt): the BIT page, its keys, the stutter
rm -f build/host/perk-*.png
sh tests/run_host.sh tests/scripts/bit_demo.txt > /dev/null
python3 - <<'PY'
import sys, wave, array
from PIL import Image
def shot(ms): return Image.open("build/host/perk-%d.png" % ms).convert("RGB")
def sx(s): return 12 + s * 13 + s // 4
def bitbox(im, s): return im.getpixel((2 * (sx(s) + 1), 2 * 141))
ok = True
def check(name, cond, got=""):
    global ok
    print(("ok   " if cond else "FAIL ") + name + (("  (" + str(got) + ")") if not cond else "")); ok &= bool(cond)
a, b = shot(2000), shot(4500)
check("BIT page: all 8 bits active, none inverted", all(bitbox(a, s)[0] > 200 for s in range(8)) and all(bitbox(a, s)[0] < 100 for s in range(8, 16)), bitbox(a, 7))
check("white keys 8 and 7 turn bits 0 and 1 off", bitbox(b, 7)[0] < 100 and bitbox(b, 6)[0] < 100 and bitbox(b, 5)[0] > 200, bitbox(b, 7))
w = wave.open("build/host/perk.wav"); a = array.array("h", w.readframes(w.getnframes()))
dc = sum(a) / len(a)
check("no DC from the bits (mean under 5 %; the plain demo: under 1 %)", abs(dc) < 1640, dc)
sys.exit(0 if ok else 1)
PY
# part 4 (tests/scripts/fx_tabs.txt): SELECT through the FX pages lights the tabs one after another, none jumped over
rm -f build/host/perk-*.png
sh tests/run_host.sh tests/scripts/fx_tabs.txt > /dev/null
python3 - <<'PY'
import sys
from PIL import Image
ROWS = [["DLY", "MOD", "CMP", "MST", "LFO", "FAT", "RUM"], ["BIT", "X", "CLIP", "FILT", "STUT", "MOD"]]
def left(row, i):                                       # perk.c tabs(): 8 px a letter, the lit box starts 3 px before the name
    gap = 6 if len(row) > 6 else 10
    w = sum(8 * len(n) + gap for n in row)
    return 120 - (w - gap) // 2 + sum(8 * len(n) + gap for n in row[:i]) - 3
WHERE = {left(r, i): n for r in ROWS for i, n in enumerate(r)}
def tab(ms):                                            # -> the lit tab's name, from where its box starts
    im = Image.open("build/host/perk-%d.png" % ms).convert("RGB")
    lit = lambda c: c[0] > 200 and c[1] > 130 and c[2] < 120
    x = [x for x in range(240) if all(lit(im.getpixel((2 * x, 2 * y))) for y in range(213, 229))]
    return WHERE.get(x[0], "?") if x else "-"
got = [tab(400 + 200 * i) for i in range(14)]
want = ROWS[0] + ROWS[1] + ["DLY"]
print(("ok   " if got == want else "FAIL ") + "SELECT walks the FX tabs in the order shown: 7, then BIT's 6, then round" + ("" if got == want else "  (%s)" % got))
sys.exit(0 if got == want else 1)
PY
