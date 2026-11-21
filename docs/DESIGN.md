# Scene Station — design

A software emulation of the **Pioneer DJ RMX-1000 Remix Station** DJ effects unit, as a VST3
(AU on macOS) insert effect and a Standalone app. "RTX-1000" was read as the RMX-1000: Pioneer never
sold an RTX-1000, and the RMX-1000 is the Pioneer "1000" unit that maps onto a plugin. The plugin
uses its own name and artwork; it reproduces the unit's feature set and workflow, not its branding.

## Signal flow

```
input ─┬─(INPUT source on)──► X-PAD ROLL ─► ISOLATE FX ─► SCENE FX ─► RELEASE FX ─┬─► OUTPUT LEVEL ─► out
       └─(INPUT source off)───────────────────────────────────────── dry ────────┤
X-PAD drums ─┬─(X-PAD source on)──► into the FX chain                            │
             └─(X-PAD source off)─────────────────────────────── direct ─────────┘
```

NOISE in Scene FX always applies, whatever the FX SOURCE buttons say (as on the unit).

## Sections (matching the panel)

| Section | Controls | Notes |
|---|---|---|
| Levels | INPUT LEVEL, OUTPUT LEVEL, in/out meters, CONNECTION (−10 dB send/return or +4 dB master) | CONNECTION trims the input by the 14 dB difference |
| BPM | AUTO / TAP, TAP, NUDGE − / +, QUANTIZE, BPM display | Host tempo wins when the host sends one; AUTO detects 70–180 BPM from the input; TAP averages your taps |
| FX SOURCE | INPUT, X-PAD | Which signals the effects process |
| SCENE FX | 10 effect buttons, big SCENE FX knob, SUB PARAMETER 1 and 2 | BPF ECHO, ECHO, NOISE, SPIRAL UP, REVERB UP (build-up) and HPF ECHO, LPF ECHO, CRUSH ECHO, SPIRAL DOWN, REVERB DOWN (break-down). Knob fully left = dry. Per-effect knob and sub-parameter jobs follow the manual's table |
| ISOLATE FX | ISOLATOR, CUT/ADD, TRANS/ROLL, GATE/DRIVE, LOW / MID / HI (centre = off) | 3-band split (crossovers 250 Hz and 3 kHz). Left of centre = the first effect (kill, cut, trans, gate), right = the second (boost, add-echo, roll, drive) |
| X-PAD FX | KICK, SNARE, CLAP, HI HAT, ROLL, X-PAD strip (1/8, 1/4, 1/2, 1/1, 2/1), HOLD (MUTE), OVERDUB (DELETE), PITCH, X-PAD LEVEL, BANK (load your own WAV per sound) | Drum buttons play a one-shot at once; touching the strip repeats the selected sound (or rolls the input) at the strip's beat value; OVERDUB records a 4-beat loop of pad hits |
| RELEASE FX | VINYL BRAKE / ECHO / BACK SPIN selector, lever | Pulling the lever kills the dry signal and plays the release effect; returning it fades the track back in and switches off Scene, Isolate and X-PAD effects |

## MIDI

Notes and CCs follow the unit's published MIDI map (CC 0–10 for the knobs and lever, notes 0–32 for
the buttons) on a selectable channel, so an RMX-style controller mapping carries over. Every control
is also a host-automatable parameter.

## Code layout

- `Source/engine/` — JUCE-free DSP library: `Dsp.h` (filters, delay, crossover, pitch shifter,
  reverb), `Tempo.*` (clock, tap, auto BPM), `SceneFx.*`, `IsolateFx.*`, `XPad.*` (synthesised drum
  kit, repeats, roll, overdub), `ReleaseFx.*`, `Engine.*` (routing), `Presets.*`.
- `Source/plugin/` — JUCE wrapper: processor (parameters, MIDI map, state), editor (panel UI),
  themes (each changes how the panel is drawn).
- `tests/EngineTests.cpp` — engine tests run by CTest in CI.
- `tools/Snapshots.cpp` — renders every theme to PNG for the docs.

## Not knowable from public sources

Exact echo times per preset, filter Q, reverb decay and crossover points are not published, so they
are tuned by ear to the unit's described behaviour. The factory drum sounds are synthesised here, not
copied; load your own WAVs with BANK.
