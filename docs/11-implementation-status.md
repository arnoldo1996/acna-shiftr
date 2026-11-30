# 11 — Implementation Status

Snapshot of what is actually built, tested and shipping.

Build: `SHIFTR 0.4.0`, VST3 + Standalone, Windows x64, Release.

---

## 1. Working end to end

| Area | State | Evidence |
|------|-------|----------|
| Plugin shell | VST3 + Standalone, 0 latency, stereo/mono buses + sidechain aux | processor test |
| Parameter system | **882** parameters, stable IDs, formatted units, module type non-automatable | processor test asserts the count |
| Shape engine | Node editor, 7 segment types, 1024-point double-buffered LUT | `SHIFTR_TESTS` |
| Shape bank | 64 shapes, shared by steps | manual |
| Sequencer | 8 lanes, 1–32 steps, 13 grid divisions, rate, swing, direction, ratchet, probability, phase, smoothing, polarity | timing tests ±0 samples; swing 66.67 % |
| Per-step editing | Drag for level; shift/cmd/ctrl-click to multi-select; menu applies level, probability, ratchet, shape to **all selected** steps | manual |
| Collective / individual envelopes | A single edited step automatically forks its own curve; multi-selected steps fork one curve they share | DSP test `testStepShapeIndependence` |
| Colour options | 6 accent palettes (Lime/Aqua/Mint/Violet/Ice/Rose) + per-lane colour override | screenshot |
| Lane selection | Clicking a lane-deck card selects its matching modulation lane for editing | manual |
| Modulation matrix | 8 slots/layer, 18 sources | ducking test |
| Effects | All 12 incl. FDN8 reverb, granular particle, TZ flanger, filter keytrack | stability test |
| Layer chain | 8 serial layers, `mix = 0` bit-exact bypass | null test |
| Sidechain | Aux or self, HP, 3 bands, Peak/Transient/Gate/Follow, sample-accurate trigger | manual |
| **Preset library** | **18 factory patches** across 8 categories + user `.shiftr` files, search, category filter, save/load/delete | processor test writes, reloads and deletes a real preset |
| **Undo / redo** | 50 snapshots, 650 ms gesture coalescing, Ctrl/Cmd+Z / Shift+Z | manual |
| MIDI retrigger | **Sample-accurate**, block split at each note-on / sidechain trigger | manual + code path |
| UI | Motion Console: horizontal lane deck, lime/aqua palette, chamfered plates, parameter strips, column sequencer + right-side patch drawer | screenshots |
| Master | Mix, output gain, metering, bypass | processor test |

## 2. Test suites

```
build\Release\SHIFTR_TESTS.exe                          (7 checks, all pass)
build\SHIFTR_PROCESSOR_TEST_artefacts\Release\
  SHIFTR_PROCESSOR_TEST.exe                             (19 checks, all pass)
```

Coverage includes: LUT accuracy, step-edge sample accuracy, swing ratio, null bypass,
module stability across all 12 types under extreme modulation, granular determinism,
parameter count, latency, aux bus, ducking depth (>20 dB), bypass, state round-trip,
and full user-preset save → reload → delete.

## 3. Not built yet

| Item | Notes |
|------|-------|
| Shape presets (`.shpshape`) and FX presets (`.shpfx`) | plugin-tier presets are live; the two asset tiers are not |
| 120 factory presets | 18 authored so far, all hand-tuned |
| AU / AAX | CMake targets only; needs macOS |
| pluginval / auval in CI | runs locally only |
| Per-step *nudge* | field exists in state, no control and no DSP use |
| Follow mode | not implemented; remains an experimental design question |
| Macro assignment UI | macros exist as mod sources; no mapping screen |
| Light theme / accessibility pass | not started |

## 4. Known deviations

1. **Pitch** shares one delay line for both channels — stereo granular phase is identical L/R.
2. **Reverb** is FDN8 with input injection, not the full tap matrix in 03 §8.
3. **State format is XML** (`ValueTree`), not JSON. Same schema semantics.
4. **Through-zero flanging** delays the dry path and flips polarity at the zero crossing — the
   standard technique, not a true negative-delay implementation.
5. **LUT resolution** smears a `Hold` step over one cell (~0.12 ms at 1/16 @ 120 BPM).
6. **Undo** is snapshot-based polling (650 ms settle), so a very fast double edit can coalesce into
   one step.
7. **Accent and lane colours live in plugin state**, so loading a preset also restores the palette it
   was saved with.

## 5. Shortcuts / paths

| Action | Binding |
|--------|---------|
| Undo / redo | Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z (also Ctrl+Y) |
| Open preset library | Click the preset name in the top bar |
| Close library | Esc |
| Select step | Click |
| Multi-select steps | Shift+click (range) or Ctrl/Cmd+click (toggle) |
| Edit level of all selected | Drag vertically on any selected step |
| Colour menu | Click the swatch left of the shape selector |
| Shape editing | Click to add, drag to move, double-click to delete, right-click for segment type / make unique |
| Step editing | Right-click a step for level, probability, ratchet, shape, clear |

Presets have the `.shiftr` extension and live in `%APPDATA%\ACNA\SHIFTR\Presets\`
(macOS: `~/Library/Application Support/ACNA/SHIFTR/Presets/`). Legacy `.shiptr` files still load.

QA hooks: `SHIFTR_OPEN_BROWSER=1` opens the library on launch; `SHIFTR_ACCENT=0..5` forces a palette;
`SHIFTR_SNAPSHOT=<path>` renders the editor to a PNG (used for the README screenshots).

## 6. Next

1. Shape + FX preset tiers (the last of the three-tier system).
2. 120 factory presets and a "save current as default" option.
3. pluginval level 10 + host matrix, then macOS AU/AAX builds.

## 7. Distribution

`.\build.ps1` produces three artefacts in `dist\`:

| Artefact | Purpose |
|----------|---------|
| `ACNA_SHIFTR_0.4.0_Setup.exe` | NSIS installer (VST3 + standalone + manual + uninstaller) |
| `ACNA_SHIFTR_0.4.0_Windows_x64.zip` | Portable package (app, VST3, docs) |
| `ACNA SHIFTR.vst3` | Plugin bundle for manual copy |
| `ACNA SHIFTR.exe` | Standalone build |

Installer script: `installer/installer.nsi`. Build the full package with
`powershell -File scripts\package.ps1`. The Inno Setup alternative remains at
`installer/SHIFTR.iss` for users who prefer it.
