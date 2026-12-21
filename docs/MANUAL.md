# Son of Perk: manual

Original 4-voice drum synth inspired by the workflow of the Erica Synths Perkons HD-01. Not affiliated with or
endorsed by Erica Synths.

Son of Perk is free GPL-3.0 firmware for the **M-VAVE FM-1**. It turns the FM-1 into a four-voice drum synthesizer
and an additive bass synth, with a 5-track step sequencer. Every sound is synthesised in real time; there are no
samples.

> Version 1.0. Installs and runs on a real FM-1 (tested by ShadyBaklawa, 2026-12-20).

Every picture in this manual is the real screen, taken from the firmware's own source run on a computer
(`tools/make_showcase.py`).

**Contents:** [1. Quick start](#1-quick-start) · [2. The panel](#2-the-panel) · [3. The voices](#3-the-voices) ·
[4. The master section](#4-the-master-section-fx) · [5. The sequencer](#5-the-sequencer) ·
[6. Recording](#6-recording) · [7. Tempo and sync](#7-tempo-and-sync) · [8. Kits and projects](#8-kits-and-projects) ·
[9. MIDI](#9-midi) · [10. The screen](#10-the-screen) · [11. What the FM-1 can't do](#11-what-the-fm-1-cant-do) ·
[12. Install and credits](#12-install-and-credits) · [13. Quick reference](#13-quick-reference) ·
[14. If something goes wrong](#14-if-something-goes-wrong)

---

## 1. Quick start

1. Press **PLAY**. The demo pattern A1 plays.
2. Press a **black key** (F#3, G#3, A#3 or C#4) to pick a voice, V1 to V4.
3. Tap the **white keys** to turn that voice's 16 steps on and off.
4. Turn **K1–K4** to shape the voice. Press **EDIT** for its next page.
5. Turn **ALGORITHM** to hear the voice's sounds (nine; V3 and V4 have twelve).
6. Press **SEL + HOME** to load the next kit.
7. Press **D#4** for the bass (BS). Hold a step and turn **K1** to set its note. **SEL + HOME** now steps through
   the bass's 8 sounds.
8. To keep your work, stop, pick a slot with **PRESETS** and press **SAVE**.

---

## 2. The panel

| Control | What it does |
| --- | --- |
| White keys | The 16 steps of the selected track. Tap: on / off. Hold: accent. While a step is held, the knobs edit that step. |
| F#3 G#3 A#3 C#4 | Select V1, V2, V3, V4. When stopped, the key plays the voice. With REC on, it records a hit. |
| D#4 | Select the bass (BS), the same way. |
| F#4 G#4 A#4 C#5 | Patterns 1–4 of the current bank. They change at the end of the bar; **SEL + a pattern key** while playing changes at once. Hold one and press another to copy it. |
| D#5 | Next bank (A, B, C, D). |
| PLAY | Start / stop. **SEL + PLAY**: restart every track from its first step, still playing. |
| REC | Record knob moves and hits. **SEL + REC**: clear the track's locks; press it twice: clear the whole track. See section 6. |
| HOME | The voice's SOUND page. **SEL + HOME**: the next built-in kit; with the bass selected, its next sound. |
| EDIT | The voice's next page (SOUND, OUT, SWITCH, LFO; the bass has five more). **SEL + EDIT**: the page before. |
| FX | The master section, then its next page. **SEL + FX**: every effect off; again: back on. |
| SEQ | The sequencer pages. |
| GLO | Global pages: GLOBAL, KITS, OPTIONS, MIDI, SYSTEM (section 8). **SEL + GLO**: swap back to the voices before the last kit. |
| ALGORITHM | The selected voice's algorithm and mode (9 sounds; V3 and V4: 12). |
| SELECT | The page. |
| K1–K4 | The four values on the screen. **SEL + a knob** on a voice page: the same change on all four drum voices. |
| PRESETS | The project slot, 1–8. |
| SAVE | Save the project to the slot (stopped). **SEL + SAVE**: load it (stopped). |
| ENV | Mute the selected track. |
| LFO (button) | Solo the selected track. |
| OCT− / OCT+ | The previous / next track. With SEL held: nudge the tempo 4 % slower / faster. |
| ARP | Tap tempo. **SEL + ARP**: RANDOM ALL (see section 8). |

---

## 3. The voices

Each of the four voices has **the same eight knobs** on two pages:

<p align="center"><img src="manual/voice-sound.png" width="240" alt="V1 on its SOUND page: TUNE, DECAY, P.ENV and FOLD as drawn knobs, the step grid, the meters"> <img src="manual/voice-lfo.png" width="240" alt="V2 on its LFO page: LFO> DRIVE, DEPTH +63, PAN MID"></p>

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| SOUND | TUNE | DECAY | P1 | P2 |
| OUT | CUTOFF | DRIVE | SEND | LEVEL |
| SWITCH | ALGO (V3, V4: 1–4) | MODE | VCF (LP / BP / HP) | |
| LFO | LFO> (the knob the LFO moves) | DEPTH (+/−) | PAN (L63 … MID … R63) | |

- **DECAY all the way up makes the voice a drone.** It stays open, and each step only restarts its envelopes.
- **SEND** feeds the voice into the delay.
- **DRIVE** saturates the voice before its level.
- **PAN** places the voice (and the bass) left or right. MID, where every voice starts, sounds as before 0.9: full on
  both sides. Turning it takes the far side down; the near side stays.
- The saw and square waves (WAVE, CHORD, METAL) are band-limited (PolyBLEP), so high notes don't add off-pitch tones.
- **P1 and P2** change with the algorithm (see the table).

| Voice | Algorithm 1 | Algorithm 2 | Algorithm 3 |
| --- | --- | --- | --- |
| **V1** low | FOLD: sine with a pitch envelope and a wavefolder. Modes: clean, noise transient, pulse transient. P1 pitch env, P2 fold. | WAVE: a morphing wave. Modes: ANALOG, PHASE, STEP. P1 pitch env, P2 wave. | FM: 2-operator kick. Modes: ratio 1, 2, 3.5. P1 pitch env, P2 FM amount. |
| **V2** mid | FOLD, as V1 | WAVE, as V1 | CPLX: FM with a free modulator. Modes: sine, triangle, square. P1 FM, P2 modulator pitch. |
| **V3** snare | SNARE: two sines and noise. Modes: tight, fat, rim. P1 snap, P2 tone. | CLAP: 2, 3 or 4 noise bursts. P1 spread, P2 tone. | STRING: a plucked string, struck by noise, a click or FM. P1 damping, P2 tone. |
| **V4** metal | NOISE: white, crushed, ring-modulated. P1 attack, P2 tone. | METAL: six square waves. Modes: closed, open, ride. P1 noise, P2 spread. | CYMBAL: inharmonic FM and noise. Modes: bell, gong, crash. P1 bell, P2 brightness. |

**V3 and V4 have a fourth algorithm** (ALGO 4 on the SWITCH page, or the last three steps of the ALGORITHM knob):

- **V3 CHORD**: three or four oscillators playing a chord. Modes: STAB (all at once), STRUM (one after another),
  WIDE (spread over two octaves, detuned). P1 WAVE (sine to saw to square), P2 the CHORD: 5TH, MAJ, MIN, SUS4, MAJ7,
  MIN7, SUS2, DIM.
- **V4 DIGI**: digital noise from a shift register, clocked at the voice's pitch. Modes: LONG (long noise, 1 to 8
  bits), SHORT (short, tonal loops), BYTES (a repeating loop of 2 to 64 random bytes). P1 TIMBRE, P2 ATTACK.

### The bass (BS)

The fifth track is a mono **additive** bass. It builds its sound from up to 32 sine partials, shapes that spectrum,
then sends it through its own resonant filter and drive. It is an original design inspired by additive bass synths
such as the Reaktor ensemble Lazerbass.

<p align="center"><img src="manual/bass-sound.png" width="240" alt="The bass on its SOUND page: NOTE A1, DECAY, BRIGHT, LASER"> <img src="manual/bass-spect.png" width="240" alt="The bass on its SPECT page: AMOUNT, CYCLES, PEAK, MODE"></p>

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| SOUND | NOTE (C1–C5) | DECAY | BRIGHT | LASER |
| OUT | CUTOFF | DRIVE | SEND | LEVEL |
| SWITCH | ALGO | MODE | VCF (LP / BP / HP) | RESO |
| LFO | LFO> | DEPTH (+/−) | | |
| PART | PARTS (4–32) | BEAT | DISP | SUB |
| SPECT | AMOUNT | CYCLES | PEAK | MODE (LIN / LOG) |
| GROUP | MASK | SHIFT | BAL | PHASE (RESET / FREE / RANDOM) |
| MOD | ATTACK | DECAY | >BRITE | >LASER |
| GLIDE | GLIDE | >CUT | ACCENT | RESO |

- **ALGO** picks the spectrum: SAW, SQUARE or SPECT. **MODE** picks a variant of it: SAW (plain, DUAL, BRIGHT),
  SQUARE (plain, PULSE, NARROW), SPECT (IMPULSE, TRIANGLE, FORMANT).
- **BRIGHT** rolls off the upper partials. **LASER** moves the peaks of the periodic filter (SPECT page) along the
  partials: the laser sweep. AMOUNT sets its depth, CYCLES how many peaks, PEAK how narrow, MODE spaces them evenly
  (LIN) or by octaves (LOG).
- **PARTS** is the number of partials. **BEAT** detunes them a little each, for a slow shimmer. **DISP** stretches
  (+) or squeezes (−) the upper partials. **SUB** adds a sine an octave down.
- **GROUP:** MASK picks every 2nd … 8th partial as group B. SHIFT detunes group B, BAL sets the balance of A and B.
  PHASE says how the partials start on each note.
- **MOD** is the bass's own envelope: ATTACK, DECAY, and how far it moves BRIGHT, LASER and (on GLIDE) the CUTOFF.
  **ACCENT** (GLIDE page) is how much further an accented step pushes that envelope.
- **GLIDE** is the slide time (see SLIDE in section 5).
- **DECAY** all the way up makes the bass a drone, as with the voices.
- **SEL + HOME** with the bass selected loads its next sound: LASER, ACID, SUB, FORMANT, METAL, ZAP, DRONE, GROWL.
  The notes and the pattern stay.

---

## 4. The master section (FX)

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| DELAY | TIME | FDBK | RANGE (SHORT 1–60 ms, LONG 40 ms–1 s, PING) | TONE (DARK / BRIGHT / VINTAGE) |
| DELAY MOD | RATE | DEPTH | LEVEL (the delay's return) | SYNC (OFF, 1/32 … 1/1D) |
| COMP | THRESH | AMOUNT (0 = off) | RELEASE | GAIN |
| MASTER | DRIVE | VOLUME (64 = x1, up to x4 into a limiter) | BIGGER (0 = off) | |
| LFO | SHAPE | RATE | SYNC (FREE / SYNC) | LEVEL |
| BIT … MOD | see BIT below | | | |
| FAT | FAT (0 = off, up to +30 dB of drive) | COLOR | | |
| RUM | see RUMBLE and PUMP below | | | |

<p align="center"><img src="manual/master.png" width="240" alt="The SIGNAL PATH view: five strips into BIT, DRIVE, OUT, COMP, DELAY and LFO boxes, the MOD page"> <img src="manual/delay.png" width="240" alt="The DLY page: TIME 331 ms, FDBK, RANGE LONG, TONE DARK"></p>

- **The delay** is a bucket-brigade-style echo. Its time glides when you turn it. Feedback can run away, softly.
- **SYNC** locks the delay time to the tempo: 1/32, 1/16T, 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/2T, 1/4D,
  1/2, 1/1T, 1/2D, 1/1, 1/1D (T triplet, D dotted). The screen shows the time in ms. The longest the delay holds is
  about 1 s, so long values at slow tempos stop there. OFF: TIME sets it.
- **VINTAGE** is a darker, wobbly, slightly hissy tone, like a worn bucket-brigade chip.
- **PING** is LONG with its echoes going left and right in turn: the first on the left, the next on the right, one
  feedback quieter, and so on. The echoes are at most about 0.5 s apart.
- **The LFO** is shared by all four voices. Its shapes are sine, ramp, triangle, pulse, double-decay saw, saw and
  random. RATE runs 0.1–20 Hz free, or 1/8 bar to 8 bars when synced. Each voice picks its own target knob and depth
  on its own LFO page, and all eight knobs can have their own depth.
- **BIGGER** (MST page, K3) makes the whole mix bigger with one knob. Turning it up raises, together: a low shelf
  under about 110 Hz (PUNCH, up to +6 dB), a high shelf over about 7 kHz (AIR, up to +5 dB), a stereo-linked glue
  compressor whose threshold falls and ratio rises (to about 4:1, at most 12 dB of reduction, a slow attack that
  keeps each hit's front) with make-up gain up to +9 dB, and parallel saturation (HEAT). The MST page shows the
  four as bars; GLUE is the gain reduction now. The output limiter keeps it from clipping.
- **FAT** (its own page, after BMOD) is a fattener. FAT drives the bus up to +30 dB into a smooth saturating curve,
  a little lopsided as it rises (warmth), and scales it so a hit at about -2.5 dBFS comes out where it went in:
  the loud parts stay, everything quieter comes up. Low settings thicken, the middle is dense and greasy, the top
  distorts. COLOR pushes the highs above about 1.3 kHz into the curve and takes part of them back out after it:
  brighter, edgier harmonics. The page draws the curve as it is. Inspired by the workflow of Dada Life's Sausage
  Fattener; an original effect, not affiliated with Dada Life.

  <p align="center"><img src="manual/bigger.png" width="240" alt="The MST page with BIGGER at 127: PUNCH, AIR, GLUE and HEAT bars"> <img src="manual/fat.png" width="240" alt="The FAT page: FAT 96 (+22 dB), COLOR 33, and its saturation curve"></p>

- **SEL + FX** turns off the delay, the compressor, the drive, BIT, BIGGER and FAT at once. Press it again to bring them back.

The signal flows from the voices (each with its filter, drive and pan) into the delay send; the stereo bus with the
delay's return goes through RUMBLE and PUMP, BIT, BIGGER, FAT, the master drive and the compressor to the output. Both sides get the same
treatment; the compressor and the limiter follow the louder side.

### RUMBLE and PUMP (FX, the last page)

From DLY, turn **SELECT** one click left. This page makes a techno low end out of **V1's hits**, whatever V1 sounds
like. With V1 muted it does nothing.

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| RUM | RUMBLE (0 = off) | LENGTH | TONE | PUMP (0 = off) |

- **RUMBLE** rolls the kick on the three 16ths after it, in time with the tempo, through a small dark reverb, a filter
  and a drive. Each new kick ducks it, so the kick stays clean.
- **LENGTH** is the reverb: short, separate rolls at 0, one long rumble at 127.
- **TONE** goes from about 150 Hz (mostly felt) to about 1.2 kHz with more drive (a growl).
- **PUMP** is a sidechain: each kick pushes the other voices, the bass and the delay down, and they swell back over
  most of a beat.
- The page draws one beat: the kick, the three rolls, and PUMP's curve.
- **SEL + FX** turns both off too. RANDOM ALL and the kits leave them alone; user kits keep them.

### BIT (FX, pages 6–11)

A digital destroyer on the master bus, after the delay's return and before the drive. It's an original effect,
inspired by bit-level distortion tools such as the Reaktor ensemble Bit Designer.

<p align="center"><img src="manual/bit-bits.png" width="240" alt="The BIT page: the 8 bits as boxes, ACTIVE and INVERT, the white keys toggle them"> <img src="manual/bit-stutter.png" width="240" alt="The STUT page: HOLD ON, SIZE C3, SPEED x1.0"></p>

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| BIT | ACTIVE (8 bits) | INVERT (8 bits) | SHIFT (rotate, <7 … >7) | MIX (0 = off) |
| X | SWAP (the two nibbles) | ERROR (only what the bits changed) | SPREAD (low bits delayed) | RATE (sample rate, −12 = an octave down) |
| CLIP | THRESH | CLIPPD (the clipped signal's level, −2 … +2) | ++ (the cut-off part's level, −2 … +2) | RES (the filters) |
| FILT | PRE HP | PRE LP | POST LP | POST HP |
| STUT | HOLD (loops the last note-length of sound) | SIZE (a note, C1 … C7) | SPEED (negative: backwards) | |
| MOD | LFO> (a target) | DEPTH (+/−) | ENV> (the input's envelope, a target) | DEPTH (+/−) |

- **On the BIT page, the white keys are the bits:** keys 1–8 turn ACTIVE bits 7…0 on and off, and keys 9–16 turn
  INVERT bits 7…0 on and off. The bits are drawn above the keys.
- **The signal path:** stutter → pre filters → rate → bits → threshold → post filters → dry / wet. The dry signal is
  taken after the stutter.
- A rotated or inverted bit can turn near-silence into loud noise. That's the effect, but the output's DC is taken out.
- **SEL + FX** turns BIT off too (MIX and HOLD), and RANDOM ALL includes it (but never turns HOLD on).
- Projects saved before BIT existed still load, with BIT off.


---

## 5. The sequencer

There are five tracks, one per voice and one for the bass, with 16 steps each. There are **16 patterns** in 4 banks (A1 … D4).

<p align="center"><img src="manual/seq-feel.png" width="240" alt="The TELEMETRY view on SEQ > FEEL: a scope and meters per track, SHUFFLE, GROOVE, ROTATE"> <img src="manual/step-lock.png" width="240" alt="A held step: V3 STEP 5 L, its locked TUNE in amber"></p>

**SEQ pages** (per track, unless noted):

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| LOOP | START (first step) | LENGTH 1–16 | CLOCK | DIR (FWD, REV, PING, RND) |
| FEEL | SHUFFLE 0–15 | GROOVE (OFF, A, B, C, RND) | ROTATE | |
| TEMPO (all tracks) | BPM (20–420) | CHAIN | GLIDE | MASTER (OFF, 1–64) |

- **CLOCK** sets each track's speed: /8 /4 /3 /2 x3/4 x1 x3/2 x2 x3 x4 x8. The x3/4 and x3/2 settings are the
  triplet clocks. Different lengths and clocks per track give polyrhythms.
- **GROOVE** applies an accent map to the track's levels.
- **CHAIN** plays patterns A1 up to the pattern you pick, one bar each, in order.
- **GLIDE** makes knob changes and locked values slide instead of jumping.
- **ROTATE** shifts the track's steps later (right) or earlier (left), one step a click, within the track's loop.
  Everything on a step moves with it: accent, ratchet, condition, velocity and locks.
- **MASTER** is the master length, 1 to 64 16th steps. Every track restarts from its first step when it runs out,
  whatever its own length and clock, and pattern changes happen there. OFF: one bar (16 steps), as before.

**Editing a step** (hold the white key):

- On SEQ: K1 sets **RATCHET** (x1–x5 hits in the step). K2 sets the **CONDITION**: odds 1/2 1/3 1/4 1/8 2/3 3/4
  4/5 7/8, or chances of 10 / 25 / 50 / 90 %. With ODDS set to INVERSE (GLO > OPTIONS), odds count
  from the other end: 1/4 plays on the 4th pass instead of the 1st, and 3/4 leaves out the 1st pass instead of the 4th. On the bass, K3 sets **SLIDE**: the note glides into the next step's
  note without starting again (an S on the grid).
- On the bass's SOUND page, K1 sets the step's **NOTE**. When stopped, you hear it as you turn.
- On SOUND or OUT: the knobs **lock** that step's values. The step gets an amber corner, and its locked values
  show in amber.
- Press **another step** while holding: the first step is copied onto it, with its hit, accent, ratchet, condition
  and locks.
- Press **REC** while holding: the step's locks, ratchet, condition and velocity are cleared.

**Patterns:** hold a pattern key and press another to copy the whole pattern. Pattern changes wait for the end of
the bar (or of MASTER). Hold **SEL** and press a pattern key while playing to change at once.

---

## 6. Recording

Press **REC** to start recording. If the sequencer is stopped, it starts too.

- **Knob moves** on SOUND or OUT are recorded into the steps as they pass, as locks.
- **The voice keys** (and incoming MIDI notes) record hits on the nearest step of their track. A MIDI note on the
  bass records its note too. A hit played late in a
  step goes on the next one.
- **Hold REC and turn a knob** to clear that knob's recordings on the track.
- **SEL + REC** clears all the track's locks in this pattern. Press it again within 2 s to clear the whole track:
  steps, accents, ratchets, conditions and velocities too.
- With **VELO** set to REC (GLO > OPTIONS), MIDI notes record their velocity into the step, and the step plays at
  that level. Steps entered by hand have no velocity and play at the normal level. An accent always plays at full level.

---

## 7. Tempo and sync

- Set the **BPM** on SEQ > TEMPO or on GLO, from 20 to 420.
- **ARP** taps the tempo. It uses the average of your last taps, and starts a new count after 3 s.
- **SEL + OCT− / OCT+** held nudges the tempo 4 % slower or faster, for lining up with another player.
- **SEL + PLAY** restarts every track from its first step without stopping.
- With **SYNC** set to MIDI, the incoming MIDI clock and start / stop are followed.
- With **CLOCK** set to ALWAYS (GLO > OPTIONS), the MIDI clock goes out while stopped too (OUT must send the clock).

<p align="center"><img src="manual/seq-tempo.png" width="240" alt="SEQ > TEMPO: BPM 137, CHAIN OFF, GLIDE 0, MASTER 36"></p>

---

## 8. Kits and projects

- The kits and factory presets set the four drum voices. The bass keeps its sound; it has its own 8 (see section 3).
- There are **16 factory presets**. The first 8 are kits (four voices and the delay): STORM, DUST, IRON, RUBBER, GLASS,
  DEEP, BROKEN and DRONE. The next 8 are full presets that also set the delay, compressor, drive and LFO: TOXIC, RUST,
  SIGNAL, MOTOR, HOLLOW, ACID, VOID and FURNACE. **SEL + HOME** loads the next one; the pattern stays. **SEL + GLO**
  swaps back to the voices you had before. All 16 are also on GLO's KIT page.
- **RANDOM ALL (SEL + ARP)** randomises everything at once: every voice (algorithm, mode, filter, all eight knobs, an
  LFO target), the bass and a new bass line, the delay, compressor, drive and LFO, each track's shuffle, groove, length, clock and direction, and a
  new pattern in the pattern you're editing. The ranges keep it drum-like. VOLUME and the tempo stay. **SEL + GLO**
  right after swaps back to what you had; press it again to get the random one back.
- There are **8 user kits**. On GLO's KIT page, K1 picks a kit. **SAVE** stores the four voices, the bass, their LFO depths and
  the master section as the user kit you picked. **SEL + SAVE** loads the kit you picked.
- There are **8 project slots**. Pick one with **PRESETS**, then **SAVE** (stopped) or **SEL + SAVE** to load. An
  empty slot starts with its own kit and four demo patterns.
- Son of Perk's storage is its own. It doesn't touch another firmware's projects.

<p align="center"><img src="manual/kit.png" width="240" alt="Kit GLASS just loaded, its name at the top"> <img src="manual/glo-global.png" width="240" alt="GLO > GLOBAL: BPM, CHAN, OUT, SYNC"></p>

**GLO pages** (SELECT moves between them):

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| GLOBAL | BPM | CHAN (OMNI, 1–16) | OUT (OFF, NOTES, CLOCK, BOTH) | SYNC (INT / MIDI) |
| KITS | KIT (the 16 factory presets, then the 8 user kits) | | | |
| OPTIONS | ODDS (NORMAL / INVERSE) | MUTE (TRIGS / SOUND) | VELO (OFF / REC) | CLOCK (PLAYING / ALWAYS) |
| MIDI | MODE (SINGLE / MULTI) | CC IN (ON / OFF) | THRU (OFF / ON) | CC OUT (OFF / ON) |
| SYSTEM | RESET (NO / YES) | OUTPUT (NORMAL / +6 dB) | | |

- **MUTE**: TRIGS (as before) stops a muted track's new hits, and what is already sounding rings on. SOUND also
  silences the voice at once, drones and tails too, with a short fade.
- **Factory reset**: on SYSTEM, stop, set RESET to YES and press **SAVE**. All 8 project slots, the 8 user kits and
  the settings go back to the factory state, and the demo project loads. It can't be undone. The screen says
  FACTORY RESET when it's done. Another firmware's data is not touched.
- **OUTPUT +6 dB** drives the FM-1's output chip to its full range instead of half, 6 dB louder. Try it with your
  headphones or amp: if it sounds harsh or distorted, go back to NORMAL. USB audio is not affected.
- The settings on GLOBAL, OPTIONS, MIDI and SYSTEM (OUTPUT) are kept by themselves a few seconds after you change
  them (when stopped).

---

## 9. MIDI

There are two modes, set on GLO > MIDI > MODE.

<p align="center"><img src="manual/glo-midi.png" width="240" alt="GLO > MIDI: MODE MULTI, CC IN ON, THRU OFF, CC OUT OFF"></p>

**SINGLE** (as before): one channel for the drums, set by GLO > CHAN (OMNI: any channel in, channel 10 out). The
bass sends on the next channel (OMNI: channel 1).

| | |
| --- | --- |
| Notes in | 36–39 play V1–V4. GM notes 35, 40, 42, 44 and 46 also play them. Velocity sets the level. Notes 48 and up play the bass, two octaves down (C3 plays C1); velocity 120 and up is an accent. |
| CC in | 16–23: V1's eight knobs (TUNE … LEVEL). 24–31: V2. 32–39: V3. 40–47: V4. 48–55: the bass. 56–70: ALGO, MODE and VCF of V1, V2, V3, V4 and the bass, three each (56 V1's ALGO, 57 its MODE, 58 its VCF, 59 V2's ALGO …). |

**MULTI**: each track has its own channel. V1 is on CHAN (OMNI: channel 1), V2 on the next, up to the bass on the
fifth.

| | |
| --- | --- |
| Notes in | Any note plays the track. On a drum voice the note sets its pitch: the TUNE knob covers four octaves from the voice's lowest note, a semitone at a time. On the bass, the note itself. With a step held, the note goes into that step (a TUNE lock). With REC on, it records the note too. |
| CC in | On each track's channel: 16–23 its eight knobs, 56 ALGO, 57 MODE, 58 VCF. |

In both modes:

| | |
| --- | --- |
| CC IN (GLO > MIDI) | OFF ignores every incoming CC. |
| CC OUT (GLO > MIDI) | ON sends a CC whenever a knob or switch changes, by hand, from a kit or from RANDOM ALL, with the same numbers as CC in. |
| THRU (GLO > MIDI) | ON sends everything that comes in on to the MIDI out. The clock is not passed on when OUT sends Son of Perk's own. |
| Clock in | Followed when SYNC is MIDI. |
| Out (GLO > OUT) | OFF; NOTES (every hit, drums as notes 36–39, the bass as its own notes, held until the next one); CLOCK (clock and start / stop); BOTH. |
| CLOCK (GLO > OPTIONS) | ALWAYS sends the clock while stopped too. |

---

## 10. The screen

The screen shows one of three views, depending on the section. The step grid is in the same place in all three.
Voice and GLO pages show the page and where it is at the top (SOUND 1/4, the bass MOD 8/9, OPTIONS 3/5); FX and SEQ
show a row of tabs with the page lit.

- **Panel** (voice pages and GLO): four drawn knobs for the page, the voice's other four knobs as bars, the
  track's loop settings, and level meters for each voice and the output.
- **Telemetry** (SEQ): a channel for each voice, with a live scope, a level meter and its decay, cutoff, drive and
  send. Below are the page's four values, the page tabs, the current step and bar, and the CPU load.
- **Signal path** (FX): the voices, their filters, the send, the delay, the drive, the compressor (with its gain
  reduction), the output and the LFO. The box for the page you're editing is lit in amber, and the voices light up
  as they play.

How to read the grid:

| Mark | Meaning |
| --- | --- |
| Orange | A step |
| Red | An accent |
| White | The step playing now |
| Amber | The held step |
| Notches | A ratchet |
| Dot | A condition |
| S | A slide (bass) |
| Amber corner | Locked values |
| Dark | Outside the loop |
| M / S at the right | Muted / soloed track |

---

## 11. What the FM-1 can't do

The FM-1 has a stereo output and no analog jacks. So there are no separate voice outputs, no send / return jacks,
no analog trigger or clock jacks, and no SD card. The four voices and the bass are mixed to the stereo output, each
with its PAN.

---

## 12. Install and credits

Son of Perk installs from the installer page attached to each release
(github.com/ShadyBaklawa/son-of-perk/releases): open it in Chrome or Edge, connect the FM-1 by USB and press Install.
The FM-1 Firmware Hub listing is on its way. Its identity is FM-1_847.

It is built on Dinghy (zvenson), which is built on Felucca (Leo Kuroshita) and SLOOP (isod89). The source is at
github.com/ShadyBaklawa/son-of-perk under GPL-3.0.

Son of Perk is an independent work inspired by the workflow of the Erica Synths Perkons HD-01. It is not affiliated
with or endorsed by Erica Synths, and it uses none of their code, samples or artwork.

---

## 13. Quick reference

Every held combination on one page.

| Hold | Then | Does |
| --- | --- | --- |
| SEL | PLAY | Restart every track from its first step, still playing |
| SEL | REC | Clear the track's locks; again within 2 s: the whole track |
| SEL | HOME | Next kit or preset (with BS selected: the bass's next sound) |
| SEL | GLO | Swap back to the voices before the last kit |
| SEL | EDIT | The page before |
| SEL | FX | Every effect off; again: back on |
| SEL | ARP | RANDOM ALL |
| SEL | SAVE | Load the project in the slot (stopped) |
| SEL | a knob, on a voice page | The same change on all four drum voices |
| SEL | a pattern key, playing | Change pattern at once, not at the end of the bar |
| SEL | OCT− / OCT+ | Nudge the tempo 4 % slower / faster |
| A step key | a knob | Lock that knob on the step (SOUND, OUT); RATCHET, CONDITION, SLIDE (SEQ); NOTE (bass) |
| A step key | another step key | Copy the step onto it |
| A step key | REC | Clear the step's locks, ratchet, condition and velocity |
| A pattern key | another pattern key | Copy the pattern |
| REC | a knob | Clear that knob's recordings on the track |
| OCT− | power on | USB rescue (section 14) |

---

## 14. If something goes wrong

| What you see | What to do |
| --- | --- |
| It plays, but too quietly | Turn VOLUME up (FX > MST): 64 is x1, the top about x4. For headphones or a quiet line input, GLO > SYSTEM > OUTPUT +6 dB |
| No sound at all | Check ENV (mute) and the LFO button (solo) on the selected track, and SEL + FX (every effect off). Make sure GLO > SYNC isn't MIDI waiting for a clock |
| A saved project didn't come back | SAVE only saves while stopped. Pick the slot with PRESETS first, then SAVE; SEL + SAVE loads it |
| The FM-1 doesn't start Son of Perk | Switch off. Hold **OCT−** and switch on: the screen says **USB RESCUE**, with the audio off. Connect USB and open the installer page again. After two failed starts in a row it goes there by itself |
| You want M-VAVE's firmware back | Install M-VAVE's V15 from their installer, or press *Back to official V15* on the FM-1 Firmware Hub. Son of Perk's projects stay in their own area and don't touch the stock firmware's |
| You want another community firmware | Go back to V15 first, then install the other firmware from its own page |

