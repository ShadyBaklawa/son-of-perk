<p align="center"><img src="docs/brand/sop-banner.png" alt="SON OF PERK in the firmware's own 5x7 dot-matrix font, over a scope trace of its demo pattern. 4-voice drum synth, M-VAVE FM-1 firmware" width="900"></p>

# Son of Perk

<h3 align="center">⬇&nbsp; <a href="https://github.com/ShadyBaklawa/son-of-perk/releases/latest">Install on an FM-1</a> &nbsp;·&nbsp; 📖&nbsp; <a href="docs/MANUAL.md">Read the manual</a> &nbsp;·&nbsp; 💾&nbsp; <a href="https://github.com/ShadyBaklawa/son-of-perk/releases/latest/download/son-of-perk.fwsc">Download the .fwsc</a> &nbsp;·&nbsp; 🔊&nbsp; <a href="https://shadybaklawa.github.io/son-of-perk/">Listen</a></h3>

**Original 4-voice drum synth inspired by the workflow of the Erica Synths Perkons HD-01. Not affiliated with or
endorsed by Erica Synths.**

Firmware for the **M-VAVE FM-1**, GPL-3.0: every sound is synthesised by its own code, with no samples. The full
manual is in [docs/MANUAL.md](docs/MANUAL.md).

> **Status: 0.9. Installs and runs on a real FM-1 (tested by ShadyBaklawa, 2026-12-10).** The host tests
> (`tests/run_host_tests.sh`) run all of it on a computer, and CI builds the FM-1 package.

<p align="center"><img src="docs/showcase/sop-screens.png" alt="Twelve Son of Perk screens from the real firmware: voice pages (V1 sound, chord strum, digi bytes, V2 out), the bass (sound, spectrum, mod), the sequencer (scopes, tempo), the master signal path and delay, and MIDI" width="900"></p>
<p align="center"><sub>Every screen above is the real firmware, run on a computer by <code>tools/make_showcase.py</code>.</sub></p>

<p align="center"><img src="docs/showcase/sop-live.gif" width="320" alt="Son of Perk's screen while it plays: a voice page, the SEQ scopes and meters, the signal path and the GLO page, ten seconds from the real firmware"></p>

<p align="center"><img src="docs/signal-flow.png" alt="Signal flow: five voices (V1 to V4 and the BS bass), each engine, envelope, filter, drive, level and pan, into the stereo mix; sends to the BBD delay, which returns into the mix; then BIT, BIGGER and FAT, master drive, compressor, volume, limiter and soft clip, out to headphones and USB audio" width="900"></p>

## The idea

Four voices sit side by side, and **every voice has the same eight knobs**:

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| SOUND (HOME) | TUNE | DECAY | P1 | P2 |
| OUT (EDIT) | CUTOFF | DRIVE | SEND | LEVEL |
| SWITCH (EDIT again) | ALGO | MODE | VCF (LP / BP / HP) | |
| LFO (EDIT again) | LFO> (which knob the LFO moves) | DEPTH | PAN (MID: as before) | |

The **ALGORITHM** knob steps through a voice's nine sounds (3 algorithms × 3 modes; V3 and V4 have a fourth algorithm,
so twelve) and plays each one when stopped.
**DECAY at the top turns the voice into a drone**: it stays open and the steps only restart its envelopes.

| Voice | Algorithm 1 | Algorithm 2 | Algorithm 3 |
| --- | --- | --- | --- |
| **V1** (low) | FOLD: sine, pitch envelope, wavefolder. Modes: clean / noise transient / pulse transient. P1 pitch env, P2 fold | WAVE: a morphing wave. Modes: ANALOG (sine → triangle → saw → square) / PHASE (bent sine) / STEP (stepped sine). P1 pitch env, P2 wave | FM: 2-operator kick. Modes: ratio 1 / 2 / 3.5. P1 pitch env, P2 FM |
| **V2** (mid) | FOLD, as V1 | WAVE, as V1 | CPLX: FM with a free modulator. Modes: sine / triangle / square. P1 FM, P2 modulator pitch |
| **V3** (snare) | SNARE: two sines and noise. Modes: tight / fat / rim. P1 snap, P2 tone | CLAP: 2, 3 or 4 bursts of band-passed noise. P1 spread, P2 tone | STRING: a plucked string, excited by noise / a click / FM. P1 damping, P2 tone |
| **V4** (metal) | NOISE: white / crushed / ring-modulated. P1 attack, P2 tone | METAL: six squares. Modes: closed / open / ride. P1 noise, P2 spread | CYMBAL: inharmonic FM and noise. Modes: bell / gong / crash. P1 bell, P2 bright |

The fourth algorithms: **V3 CHORD**, a chord of three or four oscillators (STAB / STRUM / WIDE; P1 WAVE, P2 the chord:
5TH, MAJ, MIN, SUS4, MAJ7, MIN7, SUS2, DIM), and **V4 DIGI**, digital noise from a shift register at the voice's pitch
(LONG / SHORT / BYTES; P1 TIMBRE, P2 ATTACK).

The output is stereo: each voice and the bass have a **PAN** (MID, where they start, sounds as before 0.9). The saw and
square waves (WAVE, CHORD, METAL) are band-limited with PolyBLEP, so high notes stay clean.

**The master section (FX):**
- **DELAY:** a bucket-brigade-style echo, fed by each voice's SEND. TIME, FDBK (it can run away, softly), RANGE (SHORT 1–60 ms for chorus and flange, LONG 40 ms–1 s, PING: LONG with the echoes left and right in turn), TONE (dark / bright / vintage: darker, wobbly, a little hiss). The time glides when you turn it.
- **DELAY MOD:** its own sine LFO on the time (RATE, DEPTH), LEVEL (the delay's return) and SYNC (the time from the tempo:
  1/32 … 1/1D, triplets and dotted too; OFF: TIME sets it).
- **COMP:** THRESH, AMOUNT (0 is off), RELEASE, GAIN.
- **MASTER:** DRIVE and VOLUME (64 = x1, up to x4, then a peak limiter and a soft clip: loud without clipping hard),
  and **BIGGER**: one knob that makes the mix bigger: a low shelf (punch) and a high shelf (air), a glue compressor
  with make-up gain and parallel saturation, all turned up together. Clearly louder and fatter; 0 is off.
- **FAT** (its own page): two knobs. FAT drives the bus up to +30 dB into a smooth saturating curve, kept so the
  loudest hits stay where they were and everything quieter comes up: compression and saturation in one, from dense
  to greasy to distorted. COLOR pushes the highs into the curve for brighter, edgier harmonics. An original effect
  inspired by the workflow of Dada Life's Sausage Fattener; not affiliated with or endorsed by Dada Life.
- **LFO:** one for all voices. SHAPE (sine, ramp, triangle, pulse, double-decay saw, saw, random), RATE (0.1–20 Hz, or
  1/8 bar … 8 bars when synced), SYNC, LEVEL. Each voice picks the knob it moves and how much on its LFO page.
- **BIT** (6 pages): a bit-level destroyer on the bus: 8-bit ACTIVE / INVERT masks (on the BIT page the white keys
  are the bits), rotate, nibble swap, error, per-bit delays, sample-rate reduction, a threshold clipper with separate
  levels for the clipped and the cut-off part, pre / post filters, a tuned stutter (HOLD, SIZE, SPEED), and LFO /
  envelope modulation. Inspired by Reaktor's Bit Designer; an original effect. See the manual.
- **SEL + FX:** every effect off at once (delay return and feedback, compressor, drive, BIT, BIGGER, FAT); again: back as they were.

## The bass

A fifth track, **BS** (D#4): a mono additive bass of up to 32 sine partials, with its own envelope, glide and resonant
filter. An original design inspired by additive bass synths such as the Reaktor ensemble Lazerbass.

- **SOUND:** NOTE, DECAY, BRIGHT (rolls off the upper partials), LASER (sweeps the periodic filter's peaks along the
  partials). OUT and LFO as the voices; SWITCH adds RESO. ALGO: SAW, SQUARE, SPECT (impulse, triangle, formant).
- **PART:** PARTS (4–32), BEAT (each partial a little off), DISP (stretched or squeezed partials), SUB (a sine an octave
  down). **SPECT:** the periodic filter's AMOUNT, CYCLES, PEAK, LIN / LOG. **GROUP:** MASK (every 2nd … 8th partial),
  SHIFT and BAL of that group, PHASE (reset, free, random). **MOD:** its envelope's ATTACK and DECAY, and how far it
  moves BRIGHT and LASER. **GLIDE:** GLIDE, >CUT (the envelope on the cutoff), ACCENT, RESO.
- **Notes:** hold a step and turn K1 on SOUND. **SLIDE:** hold a step, K3 on SEQ (the note glides into the next one).
- **SEL + HOME** with BS selected: its 8 sounds (LASER, ACID, SUB, FORMANT, METAL, ZAP, DRONE, GROWL). The kits leave
  the bass alone; RANDOM ALL gives it a new sound and line.

## The sequencer

Five tracks of 16 steps, one per voice and one for the bass, in 16 patterns (banks A–D, four each: A1 … D4).

- **SEQ, page LOOP (per track):** START (the loop's first step), LENGTH 1–16, CLOCK (/8 /4 /3 /2 x3/4 x1 x3/2 x2 x3
  x4 x8; x3/4 and x3/2 are the triplet clocks), DIR (forward, reverse, ping-pong, random).
- **Page FEEL (per track):** SHUFFLE 0–15, GROOVE (A, B, C level maps, or RND), ROTATE (the track's steps one step
  later or earlier, within its loop, all they hold with them).
- **Page TEMPO:** BPM (20–420), CHAIN (off, or patterns 1 to 2 … 16 played in order, a bar each), GLIDE (knob changes
  and locks slide instead of jumping), MASTER (a master length of 1–64 16ths: every track restarts there, and patterns
  change there).
- **Hold a step** and turn a knob:
  - on SEQ: K1 RATCHET (x1–x5 hits in the step), K2 CONDITION (odds 1/2 1/3 1/4 1/8 2/3 3/4 4/5 7/8, or a chance of
    10 / 25 / 50 / 90 %);
  - on the voice's SOUND or OUT page: the knobs **lock** that step's values (a yellow corner on the step; locked values
    show in yellow).
  - A held step + REC clears its locks, ratchet, condition and velocity.
  - Hold a step and press another: the first is copied onto it (hit, accent, ratchet, condition, locks).
- **REC:** while playing, knob moves on SOUND / OUT are recorded into the steps as they pass, as locks, and the voice
  keys (or MIDI notes) play hits into the track, on the nearest step. Hold REC and turn a knob to clear that knob's
  locks on the track. SEL + REC clears all the track's locks in this pattern; twice within 2 s clears the whole track.
  With VELO REC (GLO > OPTIONS), MIDI notes record their velocity into the steps.
- Patterns change at the bar (or at MASTER); SEL + a pattern key while playing changes at once. Hold one and press
  another to copy it (steps, ratchets, conditions, velocities, locks).
- **Tempo:** ARP taps the tempo; SEL + OCT− / OCT+ held nudges it 4 % slower / faster; SEL + PLAY starts every track
  again from its first step, still playing.

## The LFO

One LFO (FX, page LFO: SHAPE, RATE, SYNC to the tempo or free, LEVEL). Each voice's LFO page picks a knob (LFO>) and
sets how far the LFO moves it, up or down (DEPTH); every one of the eight knobs can have its own depth.

## Kits

Sixteen factory presets: the kits STORM, DUST, IRON, RUBBER, GLASS, DEEP, BROKEN, DRONE, and the full presets
TOXIC, RUST, SIGNAL, MOTOR, HOLLOW, ACID, VOID, FURNACE (these set the delay, compressor, drive and LFO too); and eight
user kits. **SEL + ARP** is RANDOM ALL: every voice, the bass and a bass line, the master section, the LFO, each track's feel and a new pattern
in the one being edited; **SEL + GLO** right after swaps back (and again to the random). **SEL + HOME** loads
the next built-in kit into the four voices (the pattern stays); **SEL + GLO** swaps back to the voices before. On GLO's
KIT page, K1 picks a kit: SAVE keeps the four voices, the bass, their LFO depths and the master section as the user kit picked,
SEL + SAVE loads the kit picked. Each empty project slot starts with its own kit.

<p align="center"><img src="docs/showcase/sop-presets.png" alt="The 16 factory presets as cards: each name, 2.5 seconds of its sound as a scope and a 16-band spectrum. Kits in orange, full presets in red" width="900"></p>
<p align="center"><sub>Each card is 2.5 s of the preset playing in the real firmware (<code>tools/make_presets.py</code>).</sub></p>

## The screen

One industrial style in three views, with the 5 × 16 LED grid in the same place in each:

- **Panel** (the voice pages and GLO): four drawn knobs for the page, the voice's other four knobs as bars, the track's
  loop, and a level meter per voice and for the output.
- **Telemetry** (SEQ): a channel per voice with a live scope, a meter and its decay, cutoff, drive and send; the page's
  four values and tabs; the step, the bar and the CPU load.
- **Signal path** (FX): the voices, their filters, the send, the delay, the drive, the compressor (with its gain
  reduction), the output and the LFO, the box of the page being edited lit in amber; the voices light up as they play.

Orange LEDs are steps, red ones accents, white the step playing, amber the held step; a notch is a ratchet, a dot a
condition, an amber corner a lock, an S a bass slide.

## The panel

| | |
| --- | --- |
| White keys | the 16 steps of the selected track: tap on/off, hold for an accent (a white top); held, the knobs edit the step |
| Black keys | F#3 V1 · G#3 V2 · A#3 V3 · C#4 V4 · D#4 BS, the bass (select; stopped, it plays; REC on, it records) · F#4 G#4 A#4 C#5 patterns 1–4 of the bank (switched at the bar, with SEL at once; hold one and press another to copy) · D#5 the next bank (A–D) |
| PLAY | start / stop (SEL + PLAY: back to the start) |
| HOME / EDIT | the voice's pages (SEL + EDIT goes back; SEL + HOME: the next kit, or with BS selected the next bass sound) |
| FX | the master section and the LFO; again for its next page (SEL + FX: every effect off) |
| SEQ | the track's loop (start, length, clock, direction); shuffle, groove, rotate; tempo, chain, glide, master length |
| REC | record knob moves and hits into the steps (held + a knob: clear that knob's locks; SEL + REC: clear the track's locks; twice: the whole track) |
| GLO | GLOBAL (BPM, MIDI channel, MIDI out, sync; the CPU load), KITS, OPTIONS (inverse odds, mute mode, velocity recording, clock while stopped), MIDI (single / multi channel, CC in on / off, thru, CC out), SYSTEM (factory reset: RESET YES, then SAVE; OUTPUT +6 dB: the output chip's full range) (SEL + GLO: the kit before) |
| ALGORITHM | the selected voice's algorithm and mode (9 sounds; V3, V4: 12) |
| SELECT / K1–K4 / PRESETS | page / values / project slot (1–8) |
| SAVE · SEL + SAVE | save to the slot · load it (stopped) |
| ENV · LFO | mute · solo the selected track |
| OCT− / OCT+ | previous / next track (with SEL held: nudge the tempo) |
| ARP | tap tempo (SEL + ARP: RANDOM ALL) |
| SEL + a knob | on a voice page: the same change on all four drum voices |

**MIDI, SINGLE mode:** notes 36–39 play V1–V4 (and GM 35, 40, 42, 44 and 46 do too); the velocity sets the level. Notes 48 and up play the bass two octaves down (C3 plays C1; velocity 120+ is an accent). CC 16–23 are V1's eight knobs (TUNE … LEVEL), 24–31 V2's, 32–39 V3's, 40–47 V4's, 48–55 the bass's; 56–70 the ALGO, MODE and VCF switches, three a track. The
clock and start/stop are followed when SYNC is MIDI. OUT sends every hit as notes 36–39 and the bass as its own notes on the next channel (OMNI: drums on 10, the bass on 1) (NOTES), the MIDI clock and start / stop (CLOCK), or both.
**MULTI mode:** a channel a track from CHAN up; any note plays the track, and on a drum voice it sets the pitch (TUNE, a
semitone at a time); CC 16–23 and 56–58 on each channel. CC IN OFF ignores CCs, CC OUT sends knob changes as CCs, THRU
passes MIDI on, CLOCK ALWAYS sends the clock while stopped. See the manual.

## Install

**Son of Perk 0.9 is out:** [release v0.9](https://github.com/ShadyBaklawa/son-of-perk/releases/tag/v0.9).

1. Download **son-of-perk-0.9-installer.html** from the release and open it in Chrome or Edge on a computer.
2. Connect the FM-1, switched on, straight to the computer with a USB data cable.
3. Press **Install**, allow MIDI when the browser asks, and wait until it says it's done. Don't unplug part way.

The FM-1 Firmware Hub listing (one click, no download) is on its way. The release also has the bare
`son-of-perk-0.9.fwsc` for other installers, and `SHA256SUMS`.

Its identity is FM-1_847, and its projects are its own: they don't touch another firmware's. **Back to stock:**
M-VAVE's V15 installer (or the Hub's *Back to official V15*), or hold OCT− at power-on for USB rescue.

## Build

As Dinghy: `./build.sh` (the JieLi toolchain and SDK, see `tools/get_toolchain.sh`), or let GitHub Actions build it
on every push (`zvenson/fm1-build`). On the computer, with no toolchain:

```sh
sh tests/run_host_tests.sh                 # the voices, the sequencer, the demos, the panel
sh tests/run_host.sh tests/scripts/demo.txt   # build/host/perk.wav and the screens as PNG
```

## Credits

Built on [Dinghy](https://github.com/zvenson/dinghy) (zvenson), which is built on
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita) and [SLOOP](https://github.com/isod89/sloop-fm1)
(isod89). The build and install tools come from KALK by the same author. See `LICENSING.md`.

Son of Perk is an independent work inspired by the workflow of the Erica Synths Perkons HD-01. It is not affiliated
with or endorsed by Erica Synths, and uses none of their code, samples or artwork. Perkons and Erica Synths are their
owners' trademarks, named here only to describe what inspired it.
