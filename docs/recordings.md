# What six recordings of a real Meraki showed (2026-12-30)

Source: Bonedo's test, https://www.bonedo.de/artikel/walrus-audio-meraki-stereo-delay-test/ : six WAV files, 16 bits, 44.1 kHz, stereo. A guitar amp simulator sits **before** the pedal; both pedal
outputs go straight to an interface. Knob positions are not given, only the path mode. The files stay in `reference/` (ignored by git, never to be published). Scripts: `tools/recordings/` (they expect
to run from `build/rec/`; `simL.c` and `cmpL.py` compared trial copies of the engine).

**Why it works.** The dry sound is the same on both sides, so left minus right holds repeats only. File 04 is better still: 14 muted stabs with silence after them, the right repeat 246 ms later, the left one 490 ms later.

| Question | Before | Measured | How sure |
|---|---|---|---|
| Chips: loss that grows with delay | data sheet law, 4 chips | same source at 246 and 490 ms: difference predicted within **0.16 dB** from 1 to 3.4 kHz | high |
| Filter | Butterworth 8 + 10 poles at 3.0 kHz: 3.9 dB off | **nine equal two-pole stages, 4.56 kHz, Q 0.587**: 0.2 dB on file 04, 0.4 on file 06 (274 ms, other Tone) | high |
| Tone pivot | 700 Hz | 440 to 520 Hz. File 04 has the knob about 6 dB towards treble, file 06 near flat | medium |
| Modulation depth | a percentage of the clock | **a fixed number of timer counts**: with one knob, +-3.8 on the 1/8 side and 3.2 to 3.8 on the 1/4 side. Files: 3.8, 5.4, 14.5, 17 counts | high |
| Modulation rate | knob at 0.46 Hz by default | 2.56 to 2.64 Hz in the four files that can be tracked, a sine. Taken as the pedal's rate when nobody touches it | medium |
| Ping-Pong and Series | dry into both lines | **dry into the left line only**. First repeat: gain 0.42, 0.52, 0.29 on the left, 0.00, -0.07, 0.00 on the right (files 06, 02, 05). In Parallel both sides get it | high |
| Limiter place | before the compressor | **after it**: the attack of a repeat is softer than the dry one. Error 1.8 to 1.1 dB (right), 1.3 to 0.9 (left, held out), with the 1.0 V read off the board | medium |
| Compander time | 10 ms | 33 to 100 ms fit alike; 47 ms used (4.7 uF) | low |

After these changes the engine is within **0.34 dB rms** (0.61 at worst) of file 04 from 0.6 to 3.4 kHz, both sides (`tests/probe.c`, section 12).

## Refused

- **A compressor ten times faster than the expander** fits the attacks slightly better (0.8 dB), but gives 12 % distortion on a low E and stops the loop from running away, against the manual.
- Coherence between dry and repeat as a distortion measure: the modulation lowers it too, so it decides nothing.

## Added by the audit of the same day

- **Level.** In file 06 the repeats keep their level when the playing gets louder (-0.3 dB from -19 to -15 dBFS); the engine lost 1.4 dB with full scale at 2 V, 0.9 at 1 V. One file, so weak.
- **Mirror tone of the chips** (clock minus f, 6 to 7 kHz at long times): file 01 holds more energy there than the engine (-45 against -55 dB, re 0.8 to 2 kHz), so the engine is not too loud. Whether that energy is the mirror
  tone, a stereo reverb before the pedal, or both, cannot be told.
- **Tone inside or after the loop**: tried on files 02 and 06, drowned by the music repeating itself.

## Not settled by these files

Ends of the Tone and Mod knobs, range of the rate, noise (the amp simulator is louder), whether Ping-Pong takes a stereo source as a mono sum (used here) or only its left side, distortion of loud repeats.
Files 01 and 03 (long, overlapping chords) gave delay times only.
