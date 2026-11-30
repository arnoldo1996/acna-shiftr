# 00 — Scope & Principles

## 1. Purpose

Define exactly what SHIFTR 1.0 must do, what it must not do, and how confident we are in each
requirement. Every later document inherits its vocabulary from here.

## 2. Verification status legend

The requirements below are ACNA design decisions. Each one carries a confidence label describing how
it is validated in this codebase:

| Label | Meaning |
|-------|---------|
| **DOC** | Documented in the SHIFTR user manual or specifications |
| **VIS** | Visible and verified in the current interface |
| **INF** | Inferred from the workflow; behaviour still being confirmed |
| **ACNA** | An ACNA addition or original design decision |

Requirements marked **INF** are reviewed against the current build before release. Requirements
marked **ACNA** are original differentiators and are described as such.

## 3. Product requirements

| Feature | SHIFTR requirement | Conf. | Priority |
|---------|--------------------|-------|----------|
| Custom shape editor | Node-based curve editing, freehand draw, per-node curve shape | VIS | P0 |
| Per-step shapes | Every step references an independent shape | DOC | P0 |
| 32-step sequencer | 1–32 steps, adjustable length and grid resolution | VIS | P0 |
| Shape interpolation | Linear, stepped, curved, S-curve between nodes | INF | P0 |
| Snap / grid | Adjustable snap and grid resolution | VIS | P0 |
| Tempo sync | Host tempo + musical divisions, manual BPM fallback | DOC | P0 |
| Swing | 0–100 %, pair-based time warp | VIS | P0 |
| Retrigger | Transport, MIDI note, sidechain transient, manual, free-run | VIS | P0 |
| Layer system | 8 simultaneous layers, independent state | VIS | P0 |
| Volume module | Amplitude shaping / ducking | VIS | P0 |
| Filter module | LP/HP/BP/Notch/Peak, 12/24/48 dB | VIS | P0 |
| Distortion | Drive, saturation, crush | VIS | P0 |
| Phaser | Modulated allpass cascade | VIS | P0 |
| Flanger | Modulated short delay, feedback | VIS | P0 |
| Chorus | Multi-voice modulated delay | VIS | P0 |
| Delay | Tempo-syncable stereo delay | VIS | P0 |
| Reverb | Algorithmic spatial processor | VIS | P0 |
| Resonator | Tuned resonant bank | VIS | P0 |
| Particle | Granular / particle processor | VIS | P1 |
| Pitch modulation | Rhythmic pitch shifting | DOC | P1 |
| Panning | Stereo position modulation | INF | P1 |
| External sidechain | VST3 aux input | VIS | P0 |
| Sidechain filtering | HP filter + frequency + slope | VIS | P0 |
| Trigger sensitivity | Threshold / sensitivity control | VIS | P0 |
| MIDI automation | All user-facing params automatable | DOC | P0 |
| Master mix | Global wet/dry | VIS | P0 |
| Preset browser | Factory + user presets | DOC | P0 |
| Shape presets | Save/recall a single curve | DOC | P0 |
| FX presets | Save/recall a single module's settings | DOC | P0 |
| Default preset | User-chosen startup state | INF | P1 |

## 4. ACNA differentiators

Deferred to 1.x by design; the architecture must not block them.

| ID | Feature | Architectural enabler |
|----|---------|----------------------|
| X1 | Multi-lane modulation (one source → many params, independent depth/polarity/offset) | Mod matrix with N slots and per-slot transforms (02 §8) |
| X2 | Multiband processing (low/mid/high split, independent chains) | Layer host is a chain, not a single module (01 §4) |
| X3 | Generative modulation (probability, Euclidean rhythms, evolving sequences) | Step probability + direction + seed already in the lane model (02 §6) |
| X4 | Advanced curve mathematics (Bézier, exp/log, quantise, asymmetry) | Node segment types are a closed enum, extensible (02 §3) |
| X5 | Stereo manipulation (L/R divergence, M/S, autopan) | Per-channel lane phase + stereo-aware modules (02 §9) |
| X6 | Flexible routing (one lane → many layers, many lanes → one layer) | Lane IDs are global; matrix is sparse and arbitrary (02 §8) |

## 5. Non-goals for 1.0

- No built-in synth, sampler or instrument behaviour — SHIFTR is an effect only.
- No audio recording, no file drag-in of samples except for preset import.
- No network features. No telemetry without explicit opt-in.
- No reverb convolution / IR loading at 1.0 (algorithmic only).
- No AAX DSP (native AAX only).
- No VST2.
- No MIDI-out or MIDI generation.
- No cloud preset sync.

## 6. Glossary

| Term | Definition |
|------|------------|
| **Shape** | A normalised curve `f(u) → [0,1]` (or `[-1,1]`), `u ∈ [0,1]`, defined by ordered nodes and segment types. Stored in the shape bank. |
| **Step / position** | One rhythmic slot of a lane's sequence. 1–32 per lane. |
| **Lane** | A modulation generator: sequencer + shape assignment + playback settings. Emits one control signal. 8 lanes. |
| **Layer** | One audio-processing slot with a module type, parameter set and 8 mod slots. 8 layers, processed in series. |
| **Mod slot** | A routing entry: `source lane → destination parameter`, with depth, offset, polarity, curve and smoothing. |
| **Grid** | The musical note value of one step (e.g. 1/16). |
| **Rate** | A multiplier applied to the grid (0.25×–4×), enabling polyrhythms. |
| **Swing** | Pair-wise time warp that delays every second step, 50 % = straight, 66.7 % = triplet feel. |
| **Retrigger** | The event that resets a lane's sequence position to step 1. |
| **Wet/dry** | Per-layer mix; `mix = 0` must be a bit-exact bypass of that layer. |
| **LUT** | Lookup table. 1024-point sampled shape representation used on the audio thread. |
| **PPQ** | Quarter notes elapsed, the host's musical time unit. |
| **PDC** | Plugin delay compensation. SHIFTR reports 0. |

## 7. Assumptions and constraints

1. Audio block size is not guaranteed; the engine must handle 1–2048 samples and variable blocks.
2. Sample rates 44.1, 48, 88.2, 96, 176.4, 192 kHz are all first-class.
3. Host may call `prepareToPlay` repeatedly; all state must survive it.
4. Host transport may be absent (some hosts report no PPQ) → lane falls back to free-run at the
   last known BPM.
5. Mono-in/stereo-out, stereo-in/stereo-out and stereo-in/mono-out must all work without crashing.
6. The sidechain bus may be absent or silent; absence must not change main-path sound.
7. Any state written by 1.0 must load in every later 1.x build.
