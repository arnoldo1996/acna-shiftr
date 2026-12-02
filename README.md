# ACNA SHIFTR

**Motion is a parameter.**

A VST3 motion-shaping multi-effects processor: draw a curve, sequence it across up to 32
positions, and route that movement into eight simultaneous effect layers.

`v0.4.0` · VST3 + Standalone · Windows x64 · built with JUCE 8 / C++20

![ACNA SHIFTR Motion Console](docs/images/main.png)

---

## The Motion Console

SHIFTR 0.4 introduces a new interface built around a horizontal **lane deck**, a wide motion
canvas, a compact sequence strip, and a parameter-strip inspector. The visual language is Brand
System V1: obsidian and carbon surfaces, restrained copper, warm-silver rules, chamfered console
plates, diamond curve nodes and segmented meters. No third-party UI assets are used.

| Region | What it does |
|---|---|
| **Lane deck** | Eight serial layers across the top. Click a card to edit it; the diamond toggles bypass. |
| **Motion canvas** | The selected step's curve. Diamond nodes, dotted grid, gradient fill and a live playhead. |
| **Sequence strip** | Up to 32 column-style steps, each with its own level, curve, probability and ratchet. |
| **Module inspector** | Two-column parameter strips and an eight-slot modulation matrix for the selected lane. |
| **Sidechain rail** | Source, listen, detector filter, trigger mode and a segmented level meter. |
| **Patch drawer** | A right-side library drawer with search, categories, user patches and save/delete. |

---

## What it is

Three surfaces, deliberately separate:

| | |
|---|---|
| **SHAPE** | A node-based curve editor. Drag nodes, pick segment types, snap to grid. 64 reusable curves. |
| **SEQUENCE** | Up to 32 steps with their own shape, level, probability and ratchet — plus grid, rate, swing, direction and phase. |
| **TRANSFORM** | Eight serial effect layers. Any lane can drive any parameter through a modulation matrix. |

The sequencer never "drives volume". It emits a normalised control signal that any parameter can
consume — which is why one lane can duck a volume layer, sweep a filter and open a reverb at once,
each with independent depth and polarity.

---

## Screenshots

**Patch drawer** — 18 factory patches across 8 categories, plus user `.shiftr` presets, search
and category filtering.

![Patch library](docs/images/library.png)

**Colour options** — Brand System V1 Light, Dark and Technical environments plus six accent
families (Copper, Teal, Lime, Violet, Ice, Rose), and a per-lane colour override. Switch
environments with Ctrl+Shift+T; accents apply live to curves, steps, strips and meters.

---

## Features

**Modulation**
- 8 independent lanes, each with its own sequencer and shape references
- 1–32 steps, 13 grid divisions (straight, dotted, triplet), 0.25×–4× rate
- Swing, forward/reverse/ping-pong/random direction, ratchets, per-step probability
- Node editor with 7 segment types: linear, hold, curve, S-curve, exponential, Bézier, noise
- 1024-point double-buffered curve LUT — no allocation or lock on the audio thread
- Multi-select steps to edit their envelopes together; a single step always gets its own curve

**Effects** — 8 serial layers, any combination of:

| | | |
|---|---|---|
| Volume | Filter (LP/HP/BP/notch/peak, 12/24/48 dB, keytrack) | Distortion / Crush (4× oversampled) |
| Phaser | Flanger (incl. through-zero) | Chorus |
| Delay (tempo-sync, ping-pong, diffusion) | Reverb (FDN8, room/plate/hall) | Resonator (tuned chord bank) |
| Particle (32-grain granular) | Pitch (±24 st) | Pan |

**Routing & control**
- 882 parameters, stable IDs, formatted units, automatable where it makes sense
- 8 mod slots per layer, 18 sources: lanes, sidechain bands, velocity, mod wheel, 4 macros
- Sidechain: external or self, high-pass, 3-band split, peak/transient/gate/follow detection
- Sample-accurate MIDI and sidechain retriggering
- 0 samples reported latency; `mix = 0` is a bit-exact bypass

**Workflow**
- Patch drawer with 18 factory patches and user presets (`.shiftr`)
- Undo/redo with gesture coalescing
- Six accent palettes + per-lane colours
- New 0.4 console layout with larger curve canvas and a horizontal lane deck

---

## Install

Run the installer:

```
dist\ACNA_SHIFTR_0.4.0_Setup.exe
```

| What | Where |
|------|-------|
| VST3 | `C:\Program Files\Common Files\VST3\ACNA SHIFTR.vst3` |
| Standalone | `C:\Program Files\ACNA Audio\ACNA SHIFTR\` |
| Start menu | ACNA AUDIO → ACNA SHIFTR (app, manual, uninstall) |

The installer requests administrator rights because the VST3 folder is shared. It registers an
uninstaller in Windows Settings → Apps. User presets in `Documents\ACNA Audio\SHIFTR` are left alone on
uninstall.

Prefer a manual copy? Use `dist\ACNA_SHIFTR_0.4.0_Windows_x64.zip`, or copy
`dist\ACNA SHIFTR.vst3` into your VST3 folder.

---

## Build

Requires Visual Studio 2022 (C++ workload) and CMake. JUCE 8.0.6 is vendored in `JUCE/`.
NSIS is optional and only needed for the installer.

```powershell
.\build.ps1                 # VST3 + standalone into dist\
.\scripts\package.ps1       # build, test, ZIP, NSIS installer, checksums
.\scripts\package.ps1 -SkipBuild   # package the current Release build
```

Outputs:

| Artefact | Path |
|----------|------|
| Installer | `dist\ACNA_SHIFTR_0.4.0_Setup.exe` |
| Portable ZIP | `dist\ACNA_SHIFTR_0.4.0_Windows_x64.zip` |
| VST3 | `dist\ACNA SHIFTR.vst3` |
| Standalone | `dist\ACNA SHIFTR.exe` |
| Checksums | `dist\SHA256SUMS.txt` |

---

## Tests

```powershell
build\Release\SHIFTR_TESTS.exe
build\SHIFTR_PROCESSOR_TEST_artefacts\Release\SHIFTR_PROCESSOR_TEST.exe
```

| Suite | Covers |
|-------|--------|
| `SHIFTR_TESTS` | curve LUT accuracy, step-edge sample accuracy, swing ratio, null bypass, module stability across all 12 effects, granular determinism |
| `SHIFTR_PROCESSOR_TEST` | 882 parameters, zero latency, sidechain bus, ducking depth, bypass, state round-trip, all modules, preset save/load/delete |

Both suites pass on the current build.

---

## Using it

| Action | Binding |
|--------|---------|
| Open patch drawer | Click the patch name in the top bar |
| Undo / redo | `Ctrl/Cmd+Z`, `Ctrl/Cmd+Shift+Z` |
| Select lane | Click a card in the lane deck |
| Select step | Click a column in the sequence strip |
| Multi-select | `Shift+click` (range), `Ctrl/Cmd+click` (toggle) |
| Edit all selected levels | Drag vertically on any selected step |
| Step menu | Right-click a step |
| Curves | Click to add a node, drag to move, double-click to delete, right-click for segment type |
| Make a step's curve unique | Right-click the curve → *Make unique shape for this step* |
| Colours | Swatch button left of the shape selector |

Presets live in `Documents\ACNA Audio\SHIFTR\Presets`.

---

## Documentation

| # | Document |
|---|----------|
| 00 | [Scope & principles](docs/00-scope.md) — design principles, confidence labels, non-goals |
| 01 | [Architecture](docs/01-architecture.md) — module map, real-time contract, build |
| 02 | [Modulation engine](docs/02-modulation-engine.md) — shapes, lanes, timing, routing |
| 03 | [DSP modules](docs/03-dsp-modules.md) — algorithms, ranges, edge cases |
| 04 | [Sidechain](docs/04-sidechain.md) |
| 05 | [Parameters](docs/05-parameters.md) |
| 06 | [State & presets](docs/06-state-presets.md) |
| 07 | [UI specification](docs/07-ui.md) — Motion Console design system and layout |
| 08 | [Real-time & quality](docs/08-realtime-quality.md) |
| 09 | [Acceptance tests](docs/09-acceptance-tests.md) |
| 10 | [Roadmap](docs/10-roadmap.md) |
| 11 | [Implementation status](docs/11-implementation-status.md) — what is actually built |

User manual: [docs/MANUAL.md](docs/MANUAL.md).

Machine-readable parameter manifest: [`design/parameters.yaml`](design/parameters.yaml).

---

## Status

Working now: modulation engine, all 12 effects, sidechain, patch drawer, undo, colour options and
the 0.4 Motion Console interface.

Not yet: shape/FX preset tiers, 120 factory presets (18 authored), AU/AAX builds, pluginval in CI,
per-step nudge, and Follow mode. Full detail and known deviations in
[docs/11](docs/11-implementation-status.md).

---

## Design statement

SHIFTR is an ACNA original: a motion engine, a per-step envelope sequencer and an eight-layer effect
ecosystem. Its identity is the curve-to-control workflow, not a particular skin. The 0.4 Motion
Console establishes an ACNA visual language — pine ink, lime and aqua, chamfered plates, horizontal
lanes and parameter strips — so the product reads as its own instrument.
