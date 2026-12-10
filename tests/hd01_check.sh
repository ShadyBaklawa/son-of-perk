#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Son of Perk 0.8: the HD-01 extras on the panel: ROTATE, the track cleared, MIDI MULTI with VELO REC, CCs for the
# switches and CC IN OFF, the factory reset (what was saved), and MIDI THRU, CC OUT, the clock while stopped, the
# channels of MULTI (what was sent).
set -e
cd "$(dirname "$0")/.."
mkdir -p build/host
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/hd01_check tests/hd01_check.c
H=build/host
fail=0
save() { HOST_SLOT_OUT="$H/hd_$1.bin" sh tests/run_host.sh "$H/hd_$1.txt" > "$H/hd_$1.log"; }
printf '300 btn 9\n800 end\n' > $H/hd_base.txt; save base
# ROTATE: SEQ, page FEEL, K3 one to the right
printf '200 btn 11\n300 enc 0 1\n400 enc 4 1\n600 btn 9\n1000 end\n' > $H/hd_rot.txt; save rot
$H/hd01_check rotate $H/hd_base.bin $H/hd_rot.bin || fail=1
# the track cleared: SEL + REC, twice
printf '200 btndown 3\n250 btn 13\n500 btn 13\n550 btnup 3\n700 btn 9\n1100 end\n' > $H/hd_clr.txt; save clr
$H/hd01_check clear $H/hd_base.bin $H/hd_clr.bin || fail=1
# GLO > OPTIONS > VELO REC, MIDI > MULTI; play, REC, a note on channel 2 (V2), stop
printf '200 btn 7\n300 enc 0 1\n350 enc 0 1\n400 enc 4 1\n500 enc 0 1\n600 enc 2 1\n700 btn 12\n800 btn 13\n1000 midi 0x91 60 40\n1600 btn 12\n1900 btn 8\n2000 btn 9\n2400 end\n' > $H/hd_velo.txt; save velo
$H/hd01_check velo $H/hd_base.bin $H/hd_velo.bin || fail=1
# CC 62 (V3's ALGO) 127; GLO > MIDI > CC IN OFF; CC 16 (V1's TUNE) 5
printf '200 midi 0xB0 62 127\n300 btn 7\n400 enc 0 1\n420 enc 0 1\n440 enc 0 1\n500 enc 3 1\n600 midi 0xB0 16 5\n700 btn 8\n800 btn 9\n1200 end\n' > $H/hd_cc.txt; save cc
$H/hd01_check cc $H/hd_base.bin $H/hd_cc.bin || fail=1
# SEL + ALGO on V3's SWITCH page, all the way up: V1 V2 stop at their 3rd algorithm, V3 V4 at their 4th
printf '200 keys 0x20\n300 keys 0\n400 btn 8\n500 btn 6\n600 btn 6\n700 btndown 3\n750 enc 2 5\n800 btnup 3\n900 btn 9\n1200 end\n' > $H/hd_alg.txt; save alg
$H/hd01_check algos $H/hd_base.bin $H/hd_alg.bin || fail=1
# the factory reset: rotate and save, then SYSTEM > RESET YES, SAVE; then save again (HOME first)
printf '200 btn 11\n300 enc 0 1\n400 enc 4 3\n500 btn 9\n900 btn 7\n1000 enc 0 -1\n1100 enc 2 1\n1200 btn 9\n4000 btn 8\n4100 btn 9\n4500 end\n' > $H/hd_rst.txt; save rst
$H/hd01_check same $H/hd_base.bin $H/hd_rst.bin || fail=1
grep -q "FACTORY RESET" $H/hd_rst.log 2>/dev/null || true
# MIDI: THRU (a CC 100 comes back out), CC OUT (V1's TUNE turned: CC 16 on channel 10), CLOCK ALWAYS (OUT CLOCK,
# stopped: ~2.1 clocks every 100 ms at 128), MULTI (V2's notes on channel 2)
printf '200 btn 7\n300 enc 0 -1\n350 enc 0 -1\n400 enc 4 1\n500 enc 5 1\n700 midi 0xB0 100 5\n800 btn 8\n900 enc 2 1\n1000 btn 7\n1100 enc 0 -1\n1200 enc 5 1\n1300 enc 0 -1\n1350 enc 0 -1\n1500 enc 4 2\n3500 end\n' > $H/hd_midi.txt
sh tests/run_host.sh $H/hd_midi.txt > $H/hd_midi.log
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; fail=1; fi; }
check "THRU: the CC 100 comes back out" 'grep -q "MIDI out B0 100 5" $H/hd_midi.log'
check "CC OUT: V1's TUNE turned, CC 16 on channel 10" 'grep -q "MIDI out B9 16 " $H/hd_midi.log'
n=$(grep -c "MIDI out F8" $H/hd_midi.log || true)
check "CLOCK ALWAYS: the clock while stopped (2 s at 128: ~102, got $n)" '[ "$n" -ge 80 ] && [ "$n" -le 115 ]'
printf '200 btn 7\n300 enc 0 -1\n350 enc 0 -1\n400 enc 2 1\n450 enc 0 1\n500 enc 0 1\n600 enc 4 1\n700 btn 12\n2700 btn 12\n3000 end\n' > $H/hd_multi.txt
sh tests/run_host.sh $H/hd_multi.txt > $H/hd_multi.log
check "MULTI: V1's notes on channel 1, V2's on channel 2" 'grep -q "MIDI out 90 36 " $H/hd_multi.log && grep -q "MIDI out 91 37 " $H/hd_multi.log'
# settings saved by 0.8 (16 bytes: the OPTIONS and MIDI pages) load as they were, OUTPUT off; turning OUTPUT to +6 dB
# saves 20 bytes with the rest kept
python3 -c "import struct,sys; sys.stdout.buffer.write(bytes([0,0,0,1])+struct.pack('<I',0x5053)+bytes([1,1,1,1, 1,0,1,1]))" > $H/hd_set08.bin
printf '200 btn 7\n300 enc 0 -1\n400 enc 3 1\n4000 end\n' > $H/hd_set.txt
rm -f $H/hd_set_out.bin
HOST_SET_IN=$H/hd_set08.bin HOST_SET_OUT=$H/hd_set_out.bin sh tests/run_host.sh $H/hd_set.txt > $H/hd_set.log
check "settings from 0.8: kept, OUTPUT +6 dB added (20 bytes)" 'python3 -c "import sys; a=open(sys.argv[1],\"rb\").read(); b=open(sys.argv[2],\"rb\").read(); sys.exit(0 if len(b)==20 and b[:16]==a and b[16]==1 else 1)" $H/hd_set08.bin $H/hd_set_out.bin'
[ "$fail" = 0 ] && echo "HD01 EXTRAS PASSED" || echo "HD01 EXTRAS FAILED"
exit "$fail"
