# Son of Perk

A four-voice drum synthesizer for the **M-VAVE FM-1**. Original GPL-3.0 firmware: every sound is synthesised by its
own code, with no samples.

> **Status: 0.1 in progress, not tested on an FM-1 yet.** The voices, the master section and a simple 16-step
> sequencer run on the computer (`tests/run_host.sh`). Coming next: per-step ratchets, odds and probability, clock
> divide/multiply and direction per track, parameter locks and recorded knob moves, an LFO, kits and chains.

![the screen](docs/screen.png)

## The idea

Four voices sit side by side, and **every voice has the same eight knobs**:

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| SOUND (HOME) | TUNE | DECAY | P1 | P2 |
| OUT (EDIT) | CUTOFF | DRIVE | SEND | LEVEL |
| SWITCH (EDIT again) | ALGO | MODE | VCF (LP / BP / HP) | |

The **ALGORITHM** knob steps through a voice's nine sounds (3 algorithms × 3 modes) and plays each one when stopped.
**DECAY at the top turns the voice into a drone**: it stays open and the steps only restart its envelopes.

| Voice | Algorithm 1 | Algorithm 2 | Algorithm 3 |
| --- | --- | --- | --- |
| **V1** (low) | FOLD: sine, pitch envelope, wavefolder. Modes: clean / noise transient / pulse transient. P1 pitch env, P2 fold | WAVE: a morphing wave. Modes: ANALOG (sine → triangle → saw → square) / PHASE (bent sine) / STEP (stepped sine). P1 pitch env, P2 wave | FM: 2-operator kick. Modes: ratio 1 / 2 / 3.5. P1 pitch env, P2 FM |
| **V2** (mid) | FOLD, as V1 | WAVE, as V1 | CPLX: FM with a free modulator. Modes: sine / triangle / square. P1 FM, P2 modulator pitch |
| **V3** (snare) | SNARE: two sines and noise. Modes: tight / fat / rim. P1 snap, P2 tone | CLAP: 2, 3 or 4 bursts of band-passed noise. P1 spread, P2 tone | STRING: a plucked string, excited by noise / a click / FM. P1 damping, P2 tone |
| **V4** (metal) | NOISE: white / crushed / ring-modulated. P1 attack, P2 tone | METAL: six squares. Modes: closed / open / ride. P1 noise, P2 spread | CYMBAL: inharmonic FM and noise. Modes: bell / gong / crash. P1 bell, P2 bright |

**The master section (FX):**
- **DELAY:** a bucket-brigade-style echo, fed by each voice's SEND. TIME, FDBK (it can run away, softly), RANGE (SHORT 1–60 ms for chorus and flange, LONG 40 ms–1 s), TONE (dark / bright). The time glides when you turn it.
- **DELAY MOD:** its own sine LFO on the time (RATE, DEPTH), and LEVEL, the delay's return.
- **COMP:** THRESH, AMOUNT (0 is off), RELEASE, GAIN.
- **MASTER:** DRIVE and VOLUME.

## The panel

| | |
| --- | --- |
| White keys | the 16 steps of the selected track: tap on/off, hold for an accent (a white top) |
| Black keys | F#3 V1 · G#3 V2 · A#3 V3 · C#4 V4 (select; stopped, it plays) · F#4 A · G#4 B · A#4 C · C#5 D (patterns, switched at the bar; hold one and press another to copy) |
| PLAY | start / stop |
| HOME / EDIT | the voice's pages (SEL + EDIT goes back) |
| FX | the master section; again for its next page |
| SEQ | BPM, SWING, the selected track's LENGTH (1–16, each track its own) |
| GLO | BPM, MIDI channel, MIDI out, sync; the CPU load |
| ALGORITHM | the selected voice's algorithm and mode |
| SELECT / K1–K4 / PRESETS | page / values / project slot (1–8) |
| SAVE · SEL + SAVE | save to the slot · load it (stopped) |
| ENV · LFO | mute · solo the selected track |
| OCT− / OCT+ | previous / next track |

**MIDI:** notes 36–39 play V1–V4 (and GM 35, 40, 42, 44 and 46 do too); a velocity of 100 or more is an accent. The
clock and start/stop are followed when SYNC is MIDI. With OUT on, every hit goes out as notes 36–39.

## Install

Son of Perk isn't released yet. When it is, its installer page and the FM-1 Firmware Hub will install it with one
click, like other FM-1 firmwares. Its identity is FM-1_847, and its projects are its own: they don't touch another
firmware's.

## Build

As Dinghy: `./build.sh` (the JieLi toolchain and SDK, see `tools/get_toolchain.sh`), or let GitHub Actions build it
on every push (`zvenson/fm1-build`). On the computer, with no toolchain:

```sh
sh tests/run_host_tests.sh                 # the voices, the demo, the sound tour, the panel
sh tests/run_host.sh tests/scripts/demo.txt   # build/host/perk.wav and the screens as PNG
```

## Credits

Built on [Dinghy](https://github.com/zvenson/dinghy) (zvenson), which is built on
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita) and [SLOOP](https://github.com/isod89/sloop-fm1)
(isod89). The build and install tools come from KALK by the same author. See `LICENSING.md`.

Son of Perk is an independent work inspired by four-voice hybrid drum machines. It is not made or endorsed by any
instrument maker.
