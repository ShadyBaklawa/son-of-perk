#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Son of Perk's tests that need no toolchain and no FM-1: the voices, the demo, the sound tour.
#   sh tests/run_host_tests.sh        (tests/run_tests.sh adds the platform's: the update path, the packages)
set -e
cd "$(dirname "$0")/.."
mkdir -p build/host
fail=0
run() { echo "== $1"; shift; "$@" || fail=1; }
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/voice_test tests/voice_test.c
run "voices: all 51 sounds (CHORD and DIGI, the bass's 9 too) and a drone sound, stay under full scale and end" build/host/voice_test
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/seq_test tests/seq_test.c
run "sequencer: ratchets, odds, chances, clocks, directions, the chain, locks, the LFO, the bass's notes and slides" build/host/seq_test
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/stereo_test tests/stereo_test.c
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/big_test tests/big_test.c -lm
run "BIGGER and FAT: off untouched, louder and denser turned up, peaks bounded, the sides kept, silence and full scale" build/host/big_test
cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o build/host/rumble_test tests/rumble_test.c -lm
run "RUMBLE and PUMP: off untouched, rolls on the 16ths, ducked at the kick, bounded, silent after" build/host/rumble_test
run "stereo: PAN, the delay's PING, BIT keeping the sides apart" build/host/stereo_test
run "the demo: patterns A-D, a knob sweep, the delay, the pages" sh tests/run_host.sh tests/scripts/demo.txt
run "the sound tour: each voice's 9 sounds from the ALGORITHM knob" sh tests/run_host.sh tests/scripts/tour.txt
run "the panel: steps, accent, mute, length, copy, save / load, a step's ratchet / condition / lock, kits, FX off" sh tests/perk_ui_check.sh
run "old projects (0.5, 0.7: four tracks) load as they were, the bass silent" sh tests/proj_migrate_check.sh
run "the HD-01 extras: ROTATE, track clear, VELO REC, MULTI, CCs, CC IN OFF, factory reset, THRU, CC OUT, CLOCK ALWAYS" sh tests/hd01_check.sh
run "the new pages: OPTIONS, MIDI, SYSTEM, SYNC, VINTAGE, ROTATE, MASTER, BPM, CHORD, DIGI, the instant switch" sh tests/run_host.sh tests/scripts/hd01_pages.txt
[ "$fail" = 0 ] && echo "HOST TESTS PASSED" || echo "SOME HOST TESTS FAILED"
exit "$fail"
