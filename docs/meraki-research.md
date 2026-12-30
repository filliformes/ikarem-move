# Walrus Audio Meraki: what is known, and the model built on it

No schematic is published (searched 2026-12-29). This is therefore an **equivalent circuit**: structure read off board photos and the
manual, chip behaviour taken from data sheets, and a short list of values that nobody has published. The filter, the modulation law, the routing and
the limiter were then corrected on recordings of a real pedal: **`docs/recordings.md` wins over this page**.

Tags: [read] seen on the board, in the manual or in a data sheet. [derived] computed from those. [unsure] not known, value used is given.
[choice] a design decision of ours.

## Signal path, one side

```
in -> buffer -> mixer -> SA571 compressor -> diode limiter -> 8-pole low-pass -> 4 x MN3005 (one clock) -> 10-pole low-pass
        ^                                                                                                      |
        |                                                                                             SA571 expander
        +---- path switches <- feedback pot (or hold trim) <--- tilt EQ <--------------------------------------+
                                                                   +--> mix pot -> out
```

| Fact | Value | Source | Tag |
|---|---|---|---|
| Delay chips | 8 x Xvive MN3005, 4 per side, 4096 stages each | post, slides 4 and 6; manual p. 1 | [read] |
| Clock | delay = 4 x 2048 / f. 1200 ms = 6.83 kHz, 80 ms = 102.4 kHz | MN3005 sheet p. 25 (20.48 to 204.8 ms at 100 to 10 kHz) | [derived] |
| Below the sheet's 10 kHz | from 820 ms up the chips run slower than specified: that is where the sound gets darkest | same | [derived] |
| Shortest time | 80 ms only with 1/8, so a quarter note stops at 160 ms, where the clock meets the chip's 100 kHz limit | manual p. 2 "Use 1/8th division for the shortest delay time" | [derived] |
| Clock source | STM32L151 (32 MHz) timer into two MIC4128 drivers, one per side. Period = whole counts: 5.5 cents steps at 80 ms, 0.4 at 1200 | slides 10, 14 | [read] + [derived] |
| No analog drift | the clock is a crystal/MCU timer: wobble comes only from the Mod LFO | same | [derived] |
| Compander | 2 x SA571D. Slide 8 draws mixer, compressor, filter, BBD, filter, expander, mixer: **the compander is inside the feedback loop** | slides 8, 9 | [read] |
| Unity level | 0 dBm = 0.775 V rms; gain = V avg / 0.7 V | SA571 sheet p. 3, 6 | [read] |
| Follower time | 10k x C_RECT; 47 ms (4.7 uF) | law: AND8159 p. 4; value: recordings | [read] / [measured], loose |
| Filters | see below: 8 poles before, 10 after, fixed corner | part numbers, one trace | [derived] |
| Corner frequency | **nine equal stages at 4.56 kHz, Q 0.587** | recordings | [measured] |
| Routing | 2 x DG411 = 8 switches = 4 feedback routes (LL, LR, RL, RR) + 2 hold + 2 input mutes for trails | slides 9, 10; manual p. 3, 4 | [derived] |
| So the filters are not switched | no switch is left for them | same | [derived] |
| Loop limiter | two diodes and two dividers (R31 = 27k, R32 = R35 = 1.5k legible, R33 starts with 27) at the mixer op-amp of each side | slides 4, 9 | [read] |
| Its threshold and place | **1.0 V peak**: 7.5 V x 1.5/28.5 = 0.39 V of bias plus a diode. After the compressor | board; place: recordings | [derived] / [measured] |
| Tone | tilt EQ "in the delay lines", pivot 440 Hz | manual p. 2; recordings | [read] / [measured]; in the loop [unsure], +-6 dB at least |
| Mix | 50/50 near 2 o'clock = 0.70 of travel | manual p. 1 | [read]; curve m^1.94 [derived] |
| Bandwidth | 60 Hz to 20 kHz | manual p. 7 | [read]; 60 Hz applied to the repeats, dry left flat [choice]. If it describes the dry path, the dry is 3 dB too strong at 60 Hz |
| Noise | wet -86 dBu, dry -94 dBu | manual p. 7 | [read] |
| Trims | 24 = bias + balance + gain for each of 8 chips; 2 more for the hold gain | slide 7, manual p. 5 | [derived] |

### How the filter order was read

Capacitors have no markings and most resistor codes are blurred, but the **numbering** is regular, on both sides of the board:

| Block | Transistors | Resistors | Capacitors | Reading |
|---|---|---|---|---|
| before, left | T3 to T6 (4) | R58 to R69 (12) | C54 to C61 (8) | 4 stages of 2 series R + 2 C + 1 emitter R = 4 two-pole followers |
| before, right | T7 to T10 | R70 to R81 | C62 to C69 | same |
| after, left | T11 to T15 (5) | R82 to R96 (15) | C70 to C79 (10) | 5 two-pole followers |
| after, right | T16 to T20 | R97 to R111 | C80 to C89 | same |

Two resistors, two capacitors and an emitter resistor per transistor is a Sallen-Key follower. The 5-stage groups are numbered next to the
expander's parts (C90 up, R112 to R114), and test point TP6, the last chip's make-up stage, appears to run along the board edge to R97: hence "after". T1 and T2 are one more follower per side, taken as a buffer.

## Consequences worth hearing

- **Treble loss counts double on a single steady tone.** After the BBD, the expander turns x dB into 2x. On music it does not: the expander follows the whole sound.
- **Long times are darker.** At 2 kHz, re 400 Hz, one repeat loses 7 dB at 80 ms and 11 at 1200 (music, Tone flat); at 3 kHz 17 and 25.
- **The chips' own noise is not what the manual measures.** The expander closes it to about -125 dBu at idle; the published -86 dBu is the
  SA571's 20 uV plus 33 uV of op-amps. The BBD noise breathes with the signal instead.
- **The attack passes before the compressor reacts** (47 ms); the diodes clip that overshoot, so repeats have a softer attack than the dry sound.
- **Loud repeats are bent by the diodes, not by the chips**: 0.7 % at 0.2 V rms, 2.9 at 0.5, 6 at 0.775, 14 at 1.4 (one repeat, 400 Hz), and their attacks are rounded.

## MN3005 (tools/mn3005_fit.py)

| Law | Used | Check |
|---|---|---|
| Treble | sinc(f/fc) and, per chip, exp(-a(1-cos(2 pi f/fc))), a = 0.067 / 0.159 / 0.080 at 10 / 40 / 100 kHz | 0.08 to 0.28 dB rms against the Gi-fi curves; sinc alone misses by 0.75 to 1.5 |
| Four chips in a row | one sinc (they share the clock), four charge losses | [derived] |
| Distortion | y = x + 0.005 x^2, order-16 knee at 2.6 V | the DC curve saturates at 3.03 V out, so 2.5 to 2.65 V at the input; with that fixed, the THD curve fits within 8 % rms |
| Noise | 0.385 mV rms per sample and chip | 75 dB typical, A-weighted, at 100 kHz |

The curves were read by eye from a scan. The sheet's table allows more distortion (1 % typical, 2.5 % maximum) than its curve (0.27 %): BBD Bias covers the rest.

## Choices, to be replaced when a real unit can be measured

| Constant (`src/engine/ikarem.c`) | Value | How to measure it |
|---|---|---|
| `TILT_G`, Tone In | 2, loop | two sweeps, Tone at both ends, then the second repeat |
| `FB_MAX`, Osc Trim | 1.18; 1.18 to 1.89 (never under the knob at full) | growth in dB per repeat |
| `MOD_MAX`, `RATE_LO`, `RATE_HI` | 30 timer counts, 0.1 to 8 Hz | pitch of a steady tone with the knobs at their ends |
| series send, left into right | after the Feedback L pot, because ping-pong and series share one switch [derived] | click into the left input, two positions of Feedback L |
| `FS_V` | full scale = 1 V peak: loud playing (-6 dBFS peaks) loses 0.7 dB in the repeats, attacks meet the limiter. From file 06, weakly; Drive moves it | none: a digital choice |

`sweep_measure.py` (analog skill) does the sweeps through an audio interface.

- **Feedback starts to build up at 0.8 with Tone at noon, 0.43 with Tone at 0 and 0.57 with Tone at 1**, because Tone is taken to be inside the loop [unsure]. Tone In = Output keeps one range.
- **In Ping-Pong and Series the right side lives from Feedback L.** In Series the two loops in a row make the right side swell above the dry from about 0.6.

## Method

BBD: cubic sampling at each clock tick, held output with a 4-point BLEP (Gabrielli, D'Angelo, Squartini, DAFx25), so the chip's aliases stay and the simulation's go. The four
chips are four real lines of 2048 cells. Compressor: the feedback loop is solved exactly each sample (a square root), as the detector listens to the
output. Nothing is iterated. 44.1 kHz, no oversampling: everything after a nonlinearity passes the low-pass.

Not on the pedal: Randomize; Volume, -12 to +12 dB on the whole output, and a bend above 0.9 of full scale instead of clipping (the dry alone is left exact).

Known limit: with Hold pressed in **total** silence the loop stays at its noise floor, because hiss above the filters closes the compressor. A remnant at -80 dBFS starts it, one at -100 does not.

## Independent reading (2026-12-30)

A second reader worked from the photos and data sheets before opening the code. Corrected after it: limiter threshold (was 3.9 V), series send (was a fixed gain of 1), chip window
(3.0 V compared an output with an input), names of the detector capacitors, DC left by the gain cell. Found right: delay and clock, charge loss, sampler and BLEP, compander law, distortion of the chip, filter
order, mix law, noise conversions.

## Sources

- Board photos: Scaling Pedals, https://www.instagram.com/scalingpedals/p/DQSX_zcEjc1/ (18 slides, batch 6, "Meraki Rev 1.0"). Not copied here.
- `Red_Meraki_Digital_Manual.pdf` (Walrus Audio): not to be redistributed.
- MN3005: Panasonic, https://www.experimentalistsanonymous.com/diy/Datasheets/MN3005.pdf
- SA571: https://www.onsemi.com/download/data-sheet/pdf/sa571-d.pdf ; AND8159: https://onsemi.com/pub/Collateral/AND8159-D.PDF
- Echo with BBD and compander: Raffel and Smith, DAFx-10. BLEP: DAFx25 paper 29.
