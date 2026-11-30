# 10 — Roadmap

Sequenced so that **the modulation engine is proven before any effect depends on it**, and so that
every milestone ends with something a user could actually play.

Estimates assume one experienced DSP/plugin developer full-time. They are engineering estimates, not
commitments.

---

## M0 — Skeleton (1–2 weeks)

**Goal:** a loadable, validating, silent plugin with the build and test infrastructure in place.

| Deliverable | Detail |
|-------------|--------|
| CMake project | JUCE 8 pinned, VST3/AU/Standalone targets, `shiftr_dsp` static lib |
| Empty processor | Stereo/mono buses, sidechain aux declared, 0 latency |
| Parameter codegen | `tools/paramgen` reading `design/parameters.yaml` |
| CI | Build + unit tests + pluginval + allocation audit |
| Bench harness | Pink-noise render, per-scenario timing report |
| Logging / crash handler | Opt-in, ring-buffered |

**Exit criteria:** `pluginval` level 10 passes on an empty plugin; paramgen round-trips with zero
diff; CI green on Windows + macOS.

---

## M1 — Modulation core (4–6 weeks)

**Goal:** the sequencer and shape engine are correct, tested and audible without any effects.

| Deliverable | Detail |
|-------------|--------|
| Shape model + editor math | Node operations, all 7 segment types, snapping |
| ShapeLUT + double buffering | RCU retire list, allocation-free swap |
| Sequencer | Grid, rate, swing, direction, ratchet, probability, phase offset |
| Timing engine | Host PPQ lock, loop detection, free-run fallback, sample-accurate boundaries |
| 8 lanes | Retrigger modes (except sidechain), smoothing, polarity |
| Debug module | A "Gain (test)" layer used only to hear lane output |
| Test suite | AT-T01…T14, AT-S01…S09 |

**Exit criteria:** every timing test passes at 192 kHz with ±1 sample accuracy; allocation audit
clean during live shape editing.

---

## M2 — First four modules + layer host (4–5 weeks)

**Goal:** a usable multi-effects shaper — the minimum that already beats a volume shaper.

| Deliverable | Detail |
|-------------|--------|
| Layer host | Serial chain of 8, per-layer mix, reorder, type switching |
| Mod matrix | 8 slots per layer, all destination resolution rules, depth automation |
| Volume, Filter, Distortion, Pan | Full parameter sets, oversampling where specified |
| Module panel UI | Knobs, modulated-value arcs, slot table |
| Layer rail UI | Selection, reorder, enable, picker |

Recommended order within the milestone: **Volume → Filter → Distortion → Pan**. Volume and Filter
prove the modulation path end-to-end; Distortion proves the oversampling/latency story; Pan is cheap.

**Exit criteria:** AT-D01…D09 pass for the four modules; AT-D19/D20 pass; a factory-style preset can
be built and recalled.

---

## M3 — Full layer set + preset system (5–7 weeks)

**Goal:** feature-complete processing and the creative workflow.

| Deliverable | Detail |
|-------------|--------|
| Phaser, Flanger, Chorus, Delay, Reverb, Resonator | As specified in 03 |
| Shape editor UI | Full interaction set, playhead, ghost curves, zoom |
| Sequencer UI | Step strip, per-step shapes, level/probability/ratchet |
| Preset system | Three tiers, browser, favourites, atomic writes, migrations |
| Undo | 100-level snapshots, gesture coalescing |
| 120+ factory presets | Authored against the real UI, not placeholder files |

**Exit criteria:** AT-P01…P13, AT-U01…U09, AT-D10…D16 pass; 120 presets load in < 10 ms each.

---

## M4 — Sidechain (2–3 weeks)

| Deliverable | Detail |
|-------------|--------|
| Analyzer | HP, 3-band split, envelopes, gain staging |
| Trigger detector | Peak, transient, gate, follow + hysteresis/refractory |
| Lane retrigger | Sidechain mode wired to trigger events |
| Self mode | Automatic fallback when no aux bus |
| UI strip | Source, listen, bands, trigger, meter |

**Exit criteria:** AT-C01…C09 pass; sidechain routing verified in Cubase, Live and Studio One.

---

## M5 - Feature completion + 1.0 hardening (3-4 weeks)

| Deliverable | Detail |
|-------------|--------|
| Particle, Pitch | P1 modules delivered to spec |
| Follow mode | Final semantics after Q1 is answered against the demo |
| Default preset | Save/clear, instantiation order |
| Polish | Shortcuts, accessibility, DPI, empty states, error messages |
| Performance | Hit all AT-X budgets on the reference machine |
| Documentation | User manual, preset guide, quick-start |

**Exit criteria:** **every** test in 09 passes on both platforms; pluginval 10; auval; 1.0 release
candidate.

---

## M6 — 1.x differentiators (post-release, 4–6 weeks each)

Ordered by value-to-risk:

| Order | Feature | Why this order |
|-------|---------|----------------|
| 1 | **Generative modulation** (X3) | Highest creative payoff; the lane model already supports probability, so this is mostly UI + Euclidean/evolving logic |
| 2 | **Multi-lane routing UX** (X1) | The matrix already supports it; this is exposing it well (drag-to-route, LFO-style modulators) |
| 3 | **Advanced curves** (X4) | Extends an existing closed enum; low risk |
| 4 | **Stereo manipulation** (X5) | Requires per-channel lane phase plumbing, already in the lane contract |
| 5 | **Multiband** (X2) | Largest DSP lift: triples the chain, needs a Linkwitz-Riley splitter and UI budget |
| 6 | LFOs, envelope generators, macro mapping as first-class sources | Turns the matrix into a general modulation platform |

---

## Risk register

| Risk | Impact | Likelihood | Mitigation |
|------|--------|-----------|------------|
| Follow mode semantics wrong (Q1) | Medium | High | Ship it feature-flagged and labelled experimental; finalise against the demo before 1.0 |
| Parameter count (~882) strains a host | Medium | Low–Medium | pluginval sweep test in CI; the layout is static so counts never change at runtime |
| Shape editing causes audio gaps | High | Low | Proven in M1 with the allocation audit and AT-S05/S06 before any effect exists |
| Swing/timing drifts at extreme sample rates | High | Low | Double-precision phase + AT-T01 across four sample rates |
| Reverb/Delay CPU blows the budget | Medium | Medium | Per-module budgets in 03; benchmark gate per milestone |
| Eight heavy layers overload weak CPUs | Medium | Medium | `g_quality` Eco mode, per-layer CPU meter, documented guidance |
| Preset schema churn after release | High | Medium | Version + migration chain from day one; fixtures per version |
| Host-specific sidechain differences | Medium | Medium | Test matrix across 4 hosts; aux bus is standard VST3 |
| Scope creep from 1.x features into 1.0 | High | High | This document: X-items are explicitly post-1.0 |

---

## What "done" means at each step

Every milestone ends with a **demoable artefact**:

| Milestone | Artefact |
|-----------|----------|
| M0 | Empty plugin validating in a host |
| M1 | Lane output audible through a gain layer, with a working sequencer and curve editor |
| M2 | Four-module shaper with routing; a real preset |
| M3 | Full eight-layer product with 120 presets and a preset browser |
| M4 | Kick-triggered movement from an external track |
| M5 | Shipping 1.0 |
| M6 | A modulation platform, not a single plugin |
