# Changes

What each version of Son of Perk adds and fixes, newest first. When a version is tagged, the release workflow puts
its section here at the top of its GitHub release (`tools/release_notes.py`).

0.9 was the first public release. 0.1 to 0.8 were test builds, installed from the test page while it was being made.

## 1.1 (not released)

New
- **RUMBLE** (FX > RUM, after FAT): the techno rumble, made from V1's own hits. Three rolls on the 16ths between
  the kicks, in time with the tempo, into a small dark reverb, filtered, driven and ducked by each kick. LENGTH and
  TONE shape it.
- **PUMP** (same page): each V1 hit pushes everything else down and it swells back: a sidechain.
- Both are off in old projects and new ones. SEL + FX turns them off too.

Fixed
- The FX pages now scroll in the order the tabs show them. FAT stood right after LFO in the tab row, but SELECT went
  through the six BIT pages before it got there. FAT and RUM now follow LFO, and the BIT pages come last.
- A ratchet on a swung step lost its last hits (SHUFFLE 15: x5 played 3 times). They now fit in what is left of the step.
- BIGGER's PUNCH lifts the bass under about 110 Hz, as it was meant to. In 1.0 its shelf sat at about 6 kHz and lifted
  nearly everything, so BIGGER now sounds deeper and less loud in the mids.
- A user kit didn't keep FAT's COLOR or BIT, though it kept the rest of the master section. It does now, and RUMBLE and
  PUMP. Kits saved before load as they did.

## 1.0

**Installs and runs on a real FM-1, BIGGER and FAT included** (tested by ShadyBaklawa, 2026-12-20).

New
- **BIGGER** (FX > MST, K3): one knob for punch, air, glue compression with make-up and parallel saturation.
- **FAT** (a new FX page after BMOD): FAT (up to +30 dB into a level-kept saturating curve) and COLOR (brighter
  harmonics). Inspired by the workflow of Dada Life's Sausage Fattener.
- Both are off in old projects (they use spare bytes; the save layout is the same). SEL + FX turns them off too.

## 0.9

**Installs and runs on a real FM-1** (tested by ShadyBaklawa, 2026-12-10).

New
- Stereo. Each voice has PAN (voice page LFO, K3). Old projects and kits load centred.
- Delay RANGE **PING**: a ping-pong delay, the first repeat left, the next right.
- Band-limited waves (WAVE ANALOG, CHORD, METAL): 13 to 16 dB less aliasing.
- GLO > SYSTEM > OUTPUT **+6 dB** for quiet headphones and line inputs. USB audio stays as it was.
- The release page has a one-click installer (no TEST banner).

Changed
- BIT, drive, compressor and limiter run in stereo, linked.

## 0.8

New
- **BS**, a fifth track (D#4): a mono additive bass. Up to 32 partials (SAW, SQUARE, SPECT), BRIGHT, a moving
  periodic filter (LASER), dispersion, beating, partial groups, a sub, a mod envelope, accent and glide, its own
  resonant filter. 9 pages, 8 sounds on SEL + HOME, notes 48 and up over MIDI.
- A fourth algorithm on V3 (CHORD: STAB, STRUM, WIDE, 8 chords) and V4 (DIGI: LONG, SHORT, BYTES).
- Delay SYNC to the tempo (1/32 to 1/1 dotted, triplets) and TONE VINTAGE (darker, a wandering clock, a little hiss).
- SEQ: ROTATE, a MASTER length (1 to 64), BPM 20 to 420, per-step velocity from MIDI (GLO > OPTIONS > VELO REC).
- GLO > OPTIONS: ODDS INVERSE, MUTE SOUND, CLOCK ALWAYS. GLO > SYSTEM: factory reset.
- MIDI: MULTI mode (a channel per track), CCs for ALGO, MODE and VCF, THRU, CC IN and CC OUT switches.
- SEL + a pattern key while playing switches at once. SEL + REC twice clears the whole track.
- Page counters on every voice and GLO page (SOUND 1/4, MOD 8/9).

Fixed
- A voice unmuted after its sound ended no longer fades in on its next hit.
- CC OUT sends at most 8 CCs a pass, so a kit change can't push notes and clock out of the USB queue.
- DIGI's TUNE works over its whole range.
- SEL + ALGO on V3 or V4 no longer gives V1 and V2 an algorithm they don't have.

Older projects and user kits load as they were, with the bass silent.

## 0.7

New
- **BIT**, a bit-level destroyer on the master after the delay: bits, rate, threshold clip, filters, a tuned stutter
  and modulation, on 6 FX pages. The white keys toggle bits on the BIT page. In RANDOM ALL and SEL + FX.

Fixed
- The third pattern key is A#4 (it was set to B4, a step key).

## 0.6

New
- The industrial screen: PANEL (voice pages and GLO), TELEMETRY (SEQ, with scopes and meters) and SIGNAL PATH (FX),
  in a 5x7 font of its own, about 12 frames a second while it plays.
- The manual (docs/MANUAL.md) and a test installer page on GitHub Pages.
- 8 full presets (TOXIC to FURNACE) that also set the master section and the LFO: 16 in all.
- **RANDOM ALL** on SEL + ARP. SEL + GLO right after it swaps back.

Changed, after the first hardware test
- Louder: VOLUME 64 is x1, up to x4, then a peak limiter and a soft clip (the demo goes from -20 to about -13 dBFS).
- Bigger, brighter text on the screen.

## 0.5

New
- 16 patterns in 4 banks, live recording, glide, loop start, triplet clocks, LFO depth per knob, tap tempo, nudge
  and reset, MIDI clock out, 8 user kits, step copy, REC + knob to clear a lock, SEL + knob for all voices.

## 0.2 to 0.4

New
- The sequencer: per-track length, clock, direction, shuffle and groove, ratchets, odds and chances, chains.
- Knob locks per step, the LFO, and kits.

Fixed
- Letting go of a step key on another track no longer clears that track's step.

## 0.1

- Four voices with the same eight knobs, 3 algorithms x 3 modes each, drones at full DECAY.
- The master section: delay, compressor, drive. A 16-step grid.
