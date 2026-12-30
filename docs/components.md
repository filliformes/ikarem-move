# Every visible part, and where it is

Verdicts: **yes** = computed, with the function in `src/engine/ikarem.c`. **lumped** = inside a named constant. **none** = no effect, with the number. Read off photos: a part
hidden under a sticker or a caption may be missing. Values are given only where the marking is legible.

## Upper board (audio)

| Parts | Job | Verdict |
|---|---|---|
| IC9, 10, 13, 14 and IC15, 16, 19, 20: MN3005 | delay lines, left and right | **yes** `bbd_tick`, `bbd_run` |
| 8 trims beside them (R126, R128... ) with their dividers | input bias of each chip | **lumped** in BBD Bias, one offset for all eight; 0 = trimmed |
| R125, R127, R132, R133... (16 trims), TP1 to TP12 | balance of the two outputs, and gain back to unity | balance: **none**, see clock leak. Gain: **yes** `MAKEUP`, a quiet repeat at the level of the dry |
| IC11, 12, 17, 18: RC4558, one section per chip | make-up between chips | gain **yes**; bandwidth **none**, 4 MHz against 4.6 kHz |
| 22 ohm and capacitors at each chip | supply filter | **none**, no audio crosses them |
| coupling capacitors C101, C102... | DC blocks | **lumped** in `HP_HZ` with all the others |
| T3 to T10, R58 to R81, C54 to C69 | 8-pole low-pass | **yes** `stage`, 4 passes; corner and Q [measured] |
| T11 to T20, R82 to R111, C70 to C89 | 10-pole low-pass | **yes** `stage`, 5 passes; corner and Q [measured] |
| the followers' own distortion | | **none**: about 0.05 % [estimate], against 1 % from the chain |
| T1, T2, R38, R45 to R50, C35, C37 | one more follower per side | **lumped**, unity [unsure] |
| IC1, IC6: SA571D | compressor and expander | **yes** `compress`, `expand`: gain law, bias current, 2nd harmonic, noise |
| C124, C26 (IC6), C91, C3 (IC1) | detector capacitors, pins 1 and 16 to ground | **yes** `COMP_TAU`; value not marked; 47 ms [measured], loose |
| C94, C164, C7 + C8, C126 + C127 | large, probably signal coupling into the gain cells | **lumped** in `HP_HZ` |
| R43 (7.5k), by pin 5 | if to ground, it biases the output at 1.8 x (1 + 20/6) = 7.8 V, half of a 15 V supply | **lumped** in `RAIL`; supports 15 V |
| R34 (2.0k, unsure), R39 (10k), by pins 12 and 10 | not traced | **open**: in the signal path they would move the unity level |
| SA571 slew rate 0.5 V/us | | **none**: full 3 V swing up to 26 kHz |
| IC3, IC7: RC4558; C17, C39, C87, C130 (film) | loop mixer | **yes**, sum in `ik_render` |
| 2 diodes per side, R1 to R5 and R31 to R35, R12, R42 (51k?) | limiter | **yes** `diodes`, 1.0 V [derived], after the compressor [measured] |
| IC2, IC5: DG411, film capacitors, 1M resistors | feedback routes, hold, mute; the right mute also serves Ping-Pong and Series, where the right line gets no dry [measured] | **yes** `t_fbl`, `t_lr`, `t_rl`, `t_in`; 5 ms fades instead of clicks. 25 ohm on-resistance [general knowledge]: **none** into 10k and more |
| R26, R54 | trims of the hold gain | **yes** Osc Trim, one for both |
| IC22, IC24 or so: MIC4128 | two-phase clock | **yes** `set_clock`; edges **none** |
| clock leak at the outputs | balance trim leaves some mV at 6.8 kHz and up | **none**: the 5 stages after the chips take 45 dB off at 6.8 kHz, then the expander |

## Lower board (jacks, controls)

| Parts | Job | Verdict |
|---|---|---|
| 7 x RC4558: IC1, 4, 5, 7, 8, 16, 17 | buffers, mix, output; IC16 and 17, with large capacitors, are the two tilt EQs | tilt **yes** `tilt`; mix **yes** `t_dry`, `t_wet`; the rest unity, noise in `OP_NOISE`, `DRY_NOISE` |
| Pots: Feedback L and R, Mix, Tone | analog | **yes**; tapers [unsure] except Mix |
| Pots Time, Mod; 4 switches; STM32L151CC | clock, LFO, tap, MIDI | **yes** `control`; ranges of rate and depth [choice] |
| Relays K1, K2 | bypass without trails | **yes** Trails Off, faded in 5 ms |
| 6N138, MIDI jacks, DIP switches, expression jack | control | replaced by the Move's knobs and clock |
| Boost supply (L1, 220 uF 16 V) | about 15 V for the MN3005 | **lumped** in `RAIL` [unsure] |
| LEDs, power filters | | **none** |

## In the manual, not in the module

Tap tempo (use Tempo = Clock), expression pedal, MIDI CC map, the slow "Feedback Ramp" of CC 85.
