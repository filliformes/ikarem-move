# Ikarem

A stereo bucket-brigade delay for [Ableton Move](https://www.ableton.com/move/), as an audio effect for
[Schwung](https://github.com/charlesvestal/schwung).

Ikarem is a circuit model of an analog delay pedal with eight bucket-brigade chips, four per side. Its structure was read from photos of
the board, its chips from their data sheets, and its filter, routing, modulation and limiter were measured on recordings of a real unit.

- **80 to 1200 ms**, darker as the time gets longer, because the chips' clock slows down
- Compander and diode limiter **inside the feedback loop**: soft attacks, and repeats that can run away without blowing up
- **Parallel, Ping-Pong and Series** paths, with 1/4, dotted 1/8 and 1/8 divisions for each side
- Modulation of the chips' clock: sine, square or random, both sides together, opposed or independent
- Free times, or locked to the Move's tempo
- **Randomize** for a new sound on every turn, without runaway feedback

## Install

From Schwung Manager once it is listed there, or with the archive of the
[latest release](https://github.com/filliformes/ikarem-move/releases/latest). Requires Schwung 1.9.0 or later. It uses about 2 to 4 % of
the Move's audio time.

## Controls

**Ikarem**: Time (a quarter note, 160 to 1200 ms), Feedback L and R, Mod, Mod Rate, Tone (tilt), Path, Mix (dry and repeats are level at 70 %).

**Sides**: Sides (Sync: the right follows the left; Split: it has its own settings), Time R, Div L, Div R, Mod R, Rate R, Mod Phase, Input.

**Play**: Shape, Shape R, Tempo (Free or Clock), Oscillate (Hold: runaway feedback), Bypass, Trails, Volume, Randomize.

**Trims**, what a technician would set inside: Drive, Osc Trim, BBD Bias, Filter, Noise, Tone In (inside the loop, or after it).

Good to know:

- In Ping-Pong and Series the right side is fed by **Feedback L**.
- With Tone near its ends, the repeats run away at a lower Feedback. Tone In = Output avoids it.
- Oscillate needs a little sound left in the delay to start.
- Randomize keeps Volume, Bypass, Trails, Oscillate, Osc Trim, Input and Tempo. There is no undo: save what you like first.

## How it was made

`docs/meraki-research.md` lists every fact with its source and how sure it is, `docs/recordings.md` what the recordings showed, and
`docs/components.md` where each part of the board is in the code. No schematic is published, so this is an equivalent circuit, not a copy.
Ikarem is independent work, not affiliated with or endorsed by the maker of the original pedal, and contains none of its code, samples or documents.

Clocked delay lines after L. Gabrielli, S. D'Angelo and S. Squartini, *Antialiasing in BBD Chips Using BLEP* (DAFx25); echo with compander
after C. Raffel and J. O. Smith, *Practical Modeling of Bucket-Brigade Device Circuits* (DAFx-10).

## Build

    python -I scripts/gen_ui.py   # after a change to the parameter table
    tests/run.sh                  # needs Docker
    scripts/build.sh              # dist/ikarem-module.tar.gz
    scripts/install.sh            # to move.local

MIT, Filliformes.
