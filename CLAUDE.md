# Ikarem (Schwung audio_fx, id `ikarem`)

## Layout
- `src/engine/ikarem.{c,h}`: host-independent engine, in volts. The `IK_PARAMS` table in the header is the only source of parameter keys, ranges, defaults and enum names.
- `src/dsp/ikarem.c`: thin Schwung adapter (audio_fx_api_v2). `ui_tables.h` is generated.
- `scripts/gen_ui.py`: writes `module.json`, `src/module.json`, `src/dsp/ui_tables.h`; pages are defined there.
- `src/help.json`: on-device help, lines of 20 characters at most.
- `tests/`: `adapter.c` + `check_ui.py` (adapter), `probe.c` and `fuzz.c` (engine), run by `run.sh`; `device_bench.c` loads and times the built .so on the Move, outside the audio; `render.c` makes listening examples; `audit.c` prints one table per knob (levels, ranges, thresholds): run it after ANY change of filter, limiter, routing or gain, since those shift the others; `bench.c` times the engine on the PC.
- `docs/recordings.md` (measured on a real unit, wins), `docs/meraki-research.md` and `docs/components.md` hold the facts. `reference/` is private audio: never commit it.

## Rules
- Keys are append-only once released. Never edit generated files by hand.
- No malloc, lock, file or log in process_block, set_param, get_param.
- `randomize` (Play, K8) is a button: two options and `access: "write"`, so every Schwung screen fires it; fires on `Go!` or `1` only, never saved. `randomize()` in `src/dsp/ikarem.c` rolls every parameter except Volume, Bypass, Trails, Oscillate, Osc Trim, Input, Tempo. **Its feedback ceiling comes from `tests/audit.c` table 4 (runaway point against Tone): redo it if the loop changes.** `tests/random.c` rolls 320 sounds and fails if a new parameter is neither kept nor rolled.
- `osc` is momentary: it is not saved in the state.
- No brand or product name of the original pedal in module.json or help.json.
- Option names are saved in users' sounds: a renamed one needs its old name accepted (see `IK_BYPASS` in `set_value`).
- After a change of pages, labels or options, run Schwung's own `tools/param-pages/preview.mjs` (screens) and `validate_contract.mjs` on `src/module.json`, for the oldest and newest host.
- Audio FX binary is `ikarem.so`. Never install by copying over a loaded .so.

## Build and tests
`python -I scripts/gen_ui.py --check`, `tests/run.sh`, `scripts/build.sh`, `scripts/install.sh`.

## Status (2026-12-30)
v0.3.1 (v0.2.0 plus Randomize and clearer labels, same engine) installed on the Move (Schwung 1.9.4) on 2026-12-30; it is also the public release. Load there: 2.3 to 3.6 % of a block, max 5.4 %. The previous 0.1.0 is kept in dist/ikarem-0.1.0. **v0.2.0 approved by ear by Vincent on 2026-12-30 ("sounds great"): this sound is the reference. Any later change that moves it needs a before/after and Vincent's go.**
