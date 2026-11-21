# Scene Station

A software emulation of the **Pioneer DJ RMX-1000 Remix Station** DJ effects unit, as a VST3 insert
effect (AU on macOS) and a Standalone app. Built with JUCE 8 and CMake. Scene Station is an
independent emulation of the unit's feature set and workflow; it is not affiliated with or endorsed
by Pioneer DJ / AlphaTheta and uses none of their artwork or samples.

![Themes](docs/screenshots/themes.png)

## What's on the panel

- **SCENE FX**: ten build-up / break-down effects (BPF ECHO, ECHO, NOISE, SPIRAL UP, REVERB UP,
  HPF ECHO, LPF ECHO, CRUSH ECHO, SPIRAL DOWN, REVERB DOWN) on one big knob (fully left = dry) with
  SUB PARAMETER 1 and 2. What each control does changes per effect, and the labels follow it. Press a
  lit button again to switch it off; the selected effect flashes while the knob is at rest.
- **ISOLATE FX**: LOW / MID / HI knobs (centre = off) over a 3-band split, with ISOLATOR
  (kill / +6 dB boost), CUT/ADD (cut that keeps the kick, high-pass, low-pass / tempo echo per band),
  TRANS/ROLL (tempo gate / beat roll per band) and GATE/DRIVE.
- **X-PAD FX**: KICK, SNARE, CLAP, HI HAT play at once and select a sound; touch the X-PAD strip
  to repeat it at 1/8, 1/4, 1/2, 1/1 or 2/1 beats, or pick ROLL to loop the track. HOLD (MUTE),
  OVERDUB (a 4-beat loop of your pad hits, with mute and DELETE per sound), PITCH (±12 semitones),
  X-PAD LEVEL, and BANK to load your own WAV / AIFF per pad (up to 16 s).
- **RELEASE FX**: VINYL BRAKE, ECHO or BACK SPIN on a spring lever. Let go and the track fades back
  in and the SCENE, ISOLATE and X-PAD effects switch off, as on the unit.
- **BPM**: AUTO tempo detection from the input (70-180 BPM), TAP, NUDGE − / +, QUANTIZE, and HOST
  SYNC to follow the DAW's tempo and beat position.
- **FX SOURCE** (INPUT, X-PAD), INPUT / OUTPUT LEVEL with meters, and CONNECTION
  (SEND/RETURN −10 dB or MASTER +4 dB).
- **MIDI**: the unit's MIDI map on a selectable channel (CC 0-10 for knobs and the lever, notes 0-32
  for buttons), plus GM drum notes 36 / 38 / 39 / 42 to play the pads. Every control is automatable.
- 18 factory settings, 5 themes (Black Panel, White Panel, Platinum, Neon Club, Booth Daylight)
  that each draw the panel differently, and 75-150 % sizes. Theme and size are saved with the session.

See [docs/DESIGN.md](docs/DESIGN.md) for the signal flow and how each effect works.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release            # fetches JUCE 8.0.4
# or: cmake -B build -DJUCE_DIR=/path/to/JUCE
cmake --build build --config Release
ctest --test-dir build -C Release                     # engine tests
```

macOS builds are universal (Intel + Apple Silicon) for macOS 11 and later. The GitHub Actions
workflow builds a macOS `.pkg` and a Windows `Setup.exe` on every push to `main` and publishes them
as a Release.

Screenshots: `cmake -B build -DSCENESTATION_BUILD_SNAPSHOTS=ON`, build, then
`xvfb-run build/scenestation_snapshots_artefacts/Release/scenestation_snapshots docs/screenshots`.
