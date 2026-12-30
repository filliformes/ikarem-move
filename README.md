# Ikarem

A stereo bucket-brigade delay for Ableton Move, as a [Schwung](https://github.com/charlesvestal/schwung) audio FX.
It is a circuit model of an 8-chip stereo analog delay: compander, filters and four bucket-brigade chips per side.

## Controls

| Page | Knobs |
|---|---|
| Ikarem | Time, Feedbk L, Feedbk R, Mod, Mod Rate, Tone, Path, Mix |
| Sides | Sides, Time R, Div L, Div R, Mod R, Rate R, Mod Phase, Input |
| Play | Shape, Shape R, Tempo, Oscillate, Bypass, Trails, Volume, Randomize |
| Trims | Drive dB, Osc Trim, BBD Bias, Filter Hz, Noise, Tone In |

The help on the device explains each one. Requires Schwung 1.9.0 or later.

## Build

    python -I scripts/gen_ui.py   # after a change to the parameter table
    tests/run.sh                  # needs Docker
    scripts/build.sh              # dist/ikarem-module.tar.gz
    scripts/install.sh            # to move.local

MIT, Filliformes.
