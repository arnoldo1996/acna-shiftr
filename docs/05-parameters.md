# 05 — Parameters

## 1. Principles

1. **Stable IDs forever.** Once shipped, an ID is never renamed or reused. Renaming breaks saved
   automation in every host.
2. **IDs are human-readable and ≤ 24 chars** (AU safety margin).
3. **Everything the user would automate is a real `AudioProcessorParameter`.** Exceptions are listed
   explicitly in §8.
4. **Enum values are stable integers**, with a `getText()` mapping for host displays. Never reorder
   an existing enum; append only.
5. **All ranges are declared once** in `design/parameters.yaml` and code-generated into
   `ParamIDs.h` + `ParamLayout.cpp`. Hand-written ranges are a defect.

## 2. ID grammar

```
<scope>_<target>_<param>

scope   : g | sc | ml<n> | l<n> | slot<n>_<i>
n       : 1..8
param   : camelCase
```

| Example | Meaning |
|---------|---------|
| `g_mix` | Global master mix |
| `g_bpm` | Manual BPM |
| `sc_hpFreq` | Sidechain high-pass frequency |
| `ml3_steps` | Lane 3 step count |
| `l5_flt_cutoff` | Layer 5, Filter module, cutoff |
| `slot2_4_depth` | Layer 2, mod slot 4, depth |

Module parameter prefixes:

| Module | Prefix |
|--------|--------|
| Volume | `vol` |
| Filter | `flt` |
| Distortion | `dst` |
| Phaser | `phs` |
| Flanger | `flg` |
| Chorus | `cho` |
| Delay | `dly` |
| Reverb | `rev` |
| Resonator | `res` |
| Particle | `prt` |
| Pitch | `ptc` |
| Pan | `pan` |

## 3. Global parameters (15)

| ID | Name | Type | Range | Default | Unit | Automatable |
|----|------|------|-------|---------|------|-------------|
| `g_mix` | Master Mix | float | 0–100 | 100 | % | yes |
| `g_output` | Output | float | −24–+24 | 0 | dB | yes |
| `g_bypass` | Bypass | bool | — | off | — | yes |
| `g_tempoSource` | Tempo Source | enum | Host, Manual | Host | — | no |
| `g_bpm` | BPM | float | 20–300 | 120 | BPM | yes |
| `g_timeSigNum` | Time Sig Num | int | 1–16 | 4 | — | no |
| `g_timeSigDen` | Time Sig Den | enum | 1,2,4,8,16 | 4 | — | no |
| `g_quality` | Quality | enum | Eco, Normal, High | Normal | — | no |
| `g_shapeMode` | Editor Mode | enum | Shape, Follow | Shape | — | no |
| `g_snapX` | Snap X | enum | Off,1/64,1/32,1/16,1/8,1/4,1/2 | 1/16 | — | no |
| `g_snapY` | Snap Y | enum | Off,0.05,0.1,0.25 | 0.1 | — | no |
| `g_macro1` | Macro 1 | float | 0–1 | 0 | — | yes |
| `g_macro2` | Macro 2 | float | 0–1 | 0 | — | yes |
| `g_macro3` | Macro 3 | float | 0–1 | 0 | — | yes |
| `g_macro4` | Macro 4 | float | 0–1 | 0 | — | yes |

## 4. Sidechain parameters (19)

| ID | Name | Type | Range | Default | Automatable |
|----|------|------|-------|---------|-------------|
| `sc_source` | Source | enum | External, Self | External | no |
| `sc_inputGain` | Input Gain | float | −24–+24 dB | 0 | yes |
| `sc_hpFreq` | HP Freq | float | 20–500 Hz | 20 | yes |
| `sc_hpSlope` | HP Slope | enum | 12,24,48 | 24 | yes |
| `sc_band` | Band Select | enum | Broad, Low, Mid, High | Broad | yes |
| `sc_lowOn` | Low Band | bool | — | off | yes |
| `sc_lowGain` | Low Gain | float | −24–+24 dB | 0 | yes |
| `sc_midOn` | Mid Band | bool | — | off | yes |
| `sc_midGain` | Mid Gain | float | −24–+24 dB | 0 | yes |
| `sc_highOn` | High Band | bool | — | off | yes |
| `sc_highGain` | High Gain | float | −24–+24 dB | 0 | yes |
| `sc_trigger` | Trigger Mode | enum | Peak, Transient, Gate, Follow | Peak | yes |
| `sc_sensitivity` | Sensitivity | float | −24–+24 dB | 0 | yes |
| `sc_threshold` | Threshold | float | −60–0 dBFS | −30 | yes |
| `sc_attack` | Attack | float | 0.1–100 ms | 1 | yes |
| `sc_release` | Release | float | 1–2000 ms | 120 | yes |
| `sc_hysteresis` | Hysteresis | float | 0–6 dB | 3 | yes |
| `sc_refractory` | Refractory | float | 20–500 ms | 40 | yes |
| `sc_listen` | Listen | bool | — | off | no (transient) |

Listed count includes the listen toggle; §9 budget accounts for the total.

## 5. Lane parameters — 11 per lane × 8 lanes

| ID pattern | Name | Type | Range | Default | Automatable |
|------------|------|------|-------|---------|-------------|
| `ml{n}_enabled` | Lane On | bool | — | L1 on | yes |
| `ml{n}_steps` | Steps | int | 1–32 | 16 | yes |
| `ml{n}_grid` | Grid | enum | see §5.1 | 1/16 | yes |
| `ml{n}_rate` | Rate | float | 0.25–4 | 1 | yes |
| `ml{n}_swing` | Swing | float | 0–100 | 0 | yes |
| `ml{n}_direction` | Direction | enum | Fwd,Rev,PingPong,Random | Fwd | yes |
| `ml{n}_retrigger` | Retrigger | enum | Transport,Note,Sidechain,Manual,Free | Transport | yes |
| `ml{n}_smooth` | Smoothing | float | 0–200 ms | 5 | yes |
| `ml{n}_polarity` | Polarity | enum | Uni,Bi | Uni | yes |
| `ml{n}_phase` | Phase | float | 0–360° | 0 | yes |
| `ml{n}_level` | Lane Level | float | 0–100 % | 100 | yes |

### 5.1 Grid values

```
0:1/1  1:1/2  2:1/4  3:1/8  4:1/16  5:1/32
6:1/4.  7:1/8.  8:1/16.        (dotted)
9:1/4T 10:1/8T 11:1/16T
12:1/32T
```

### 5.2 Per-step state (not parameters)

`shapeIndex`, `enabled`, `level`, `probability`, `ratchet`, `nudge` — 32 entries per lane, stored in
the state tree and edited in the sequencer UI. They are deliberately **not** automatable: automating
32×6 values per lane would flood every host's parameter list, and step editing is a compositional act,
not a performance gesture. Performance control comes from `depth`, macros and lane level.

## 6. Layer parameters

### 6.1 Common — 7 per layer × 8

| ID pattern | Name | Type | Range | Default | Automatable |
|------------|------|------|-------|---------|-------------|
| `l{n}_type` | Module | enum | Empty,Volume,Filter,Distortion,Phaser,Flanger,Chorus,Delay,Reverb,Resonator,Particle,Pitch,Pan | Empty | **no** |
| `l{n}_enabled` | Layer On | bool | — | on | yes |
| `l{n}_mix` | Mix | float | 0–100 | 100 | yes |
| `l{n}_gain` | Gain | float | −24–+12 dB | 0 | yes |
| `l{n}_pan` | Pan | float | −100–100 | 0 | yes |
| `l{n}_width` | Width | float | 0–200 % | 100 | yes |
| `l{n}_phaseInvert` | Phase Invert | bool | — | off | yes |

`l{n}_type` is **not automatable by design**: changing module type must instantiate/heap-fail-safe
switch DSP state, which cannot happen inside a sample-accurate automation ramp. Enforced in the
layout with `isAutomatable = false`.

### 6.2 Module parameters — 80 per layer × 8

Full ranges live in [03 — DSP Modules](03-dsp-modules.md). Every module's full parameter set exists
on every layer regardless of the selected type, so that:

- switching module type preserves that module's last settings;
- automation stays valid when a user switches away and back;
- no host-visible parameter is ever added or removed after construction.

| Module | Count | Parameter suffixes |
|--------|-------|--------------------|
| Volume | 6 | mode, depth, floor, curve, smooth, panFollow |
| Filter | 6 | type, slope, cutoff, res, drive, keytrack |
| Distortion | 7 | mode, drive, bias, tone, bits, downsample, outTrim |
| Phaser | 6 | stages, center, depth, feedback, rate, spread |
| Flanger | 6 | delay, depth, feedback, rate, spread, throughZero |
| Chorus | 6 | voices, delay, depth, rate, spread, width |
| Delay | 10 | sync, division, time, feedback, pingpong, lowCut, highCut, diffusion, modDepth, modRate |
| Reverb | 10 | algorithm, size, decay, predelay, damping, diffusion, lowCut, highCut, width, modulation |
| Resonator | 8 | root, chord, voices, decay, brightness, inharmonic, spread, keytrack |
| Particle | 8 | size, density, pitch, spray, pitchJitter, reverse, window, feedback |
| Pitch | 3 | semitones, window, formant |
| Pan | 4 | position, depth, law, invert |

### 6.3 Mod slots — 1 parameter per slot × 64

| ID pattern | Name | Type | Range | Default | Automatable |
|------------|------|------|-------|---------|-------------|
| `slot{n}_{i}_depth` | Mod Depth | float | −100–100 % | 0 | yes |

Slot `source`, `destination`, `curve` and `enabled` are **state only** (§8).

## 7. Parameter count budget

| Group | Count |
|-------|-------|
| Global | 15 |
| Sidechain | 19 |
| Lanes | 88 |
| Layer common | 56 |
| Module params | 640 |
| Mod slot depths | 64 |
| **Total** | **882** |

Budget ceiling: **900**. Exceeding it requires an explicit architecture review. At 1.0, `pluginval`
must complete a full parameter sweep within 10 minutes per format.

## 8. Non-parameter state

These are edited and saved but not exposed as host parameters:

| Item | Reason |
|------|--------|
| Mod slot source / destination / curve / enabled | Structural wiring, not a performance gesture |
| Per-step shape index, level, probability, ratchet, nudge, enable | Compositional data (32 × 6 × 8) |
| Shape bank (64 curves, 64 nodes each) | Curve data, not scalar automation |
| Layer order | Structural |
| UI state: zoom, scroll, selected layer, editor mode | Session convenience only |
| Preset name / author / category | Metadata |

## 9. Automation behaviour

| Concern | Rule |
|---------|------|
| Value smoothing | Every automatable continuous param is smoothed per block (≥ 20 ms) unless the module already smooths it; never steps at block boundaries |
| Discrete params | Crossfade over 5 ms when the change would click (e.g. filter slope); otherwise immediate |
| Depth changes | Smoothed 50 ms — depth is the most likely automation target and must never zipper |
| Gesture reporting | `beginChangeGesture` / `endChangeGesture` on every UI knob drag; required for Ableton/Logic writing |
| Host bypass | `AudioProcessor::getBypassParameter()` wired to `g_bypass`, with tail-off of 10 ms |
| Tail | Reported tail length = max delay time of active layers (up to 2000 ms + reverb decay) |
| Latency | 0 samples, always |

## 10. Code generation contract

`design/parameters.yaml` is the single source of truth. `tools/paramgen` emits:

```
source/core/ParamIDs.h        constexpr juce::String / ParameterID constants
source/core/ParamLayout.cpp   createParameterLayout()
source/core/ParamMeta.h       ranges, defaults, units, mod destination tables
source/ui/ParamNames.h        display strings, grouping, panel order
```

CI rule: regenerating must produce zero diff. A hand-edited generated file fails the build.
