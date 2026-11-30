# 02 — Modulation Engine

The core of the product. Three parts: the **shape** (what a curve is), the **lane** (how it plays
over time), and the **matrix** (where it goes).

## 1. Value domains

| Domain | Range | Notes |
|--------|-------|-------|
| Normalised lane value | `0 … 1` unipolar, `-1 … 1` bipolar | Set per lane |
| Shape node value | `0 … 1` | Bipolar shapes store an offset; treat as signed internally |
| Modulation contribution | `-1 … +1` × depth | Depth is signed, so a slot can invert without a second control |
| Destination value | parameter's own range | Resolved as `base + Σ (contribution × range)` |

Destinations are always resolved **in normalised parameter space** so one routing rule works for
`cutoff (Hz, log)` and `mix (%, linear)` alike. Log-scaled parameters apply their skew after
resolution, preserving musical behaviour.

## 2. Lane model

Eight lanes. A lane is a self-contained generator:

| Field | Range | Default | Notes |
|-------|-------|---------|-------|
| enabled | bool | L1 on, rest off | — |
| steps | 1–32 | 16 | Sequence length |
| grid | 1/1 … 1/32 incl. dotted & triplet | 1/16 | Duration of one step |
| rate | 0.25×–4× | 1× | Multiplies grid; 3/4 gives 4-against-3 polyrhythm |
| swing | 0–100 % | 0 | Pair-wise warp (§5) |
| direction | Fwd / Rev / PingPong / Random | Fwd | Random uses a seeded PRNG, reproducible |
| retrigger | Transport / Note / Sidechain / Manual / Free | Transport | §6 |
| smoothing | 0–200 ms | 5 ms | One-pole on lane output; 0 = stepped |
| polarity | Uni / Bi | Uni | Bi maps `[0,1] → [-1,1]` |
| phase | 0–360° | 0 | Lane start offset, enables stereo lane divergence |
| seed | u32 | 0 | Used by Random direction + probability |

Per-step data (state only, not automatable):

| Field | Range | Default |
|-------|-------|---------|
| shape index | 0–63 | 0 (default ramp/lane shape) |
| enabled | bool | true |
| level | 0–1 | 1.0 |
| probability | 0–100 % | 100 % |
| ratchet | 1–8 | 1 |
| nudge | −50…+50 % of step | 0 |

Default lane→layer mapping is `lane n → layer n` (a convenient default), but routing is free-form
(Q6 pending confirmation).

## 3. Shape model

### 3.1 Representation

```cpp
struct Node {
    float x;              // 0..1, strictly increasing
    float y;              // 0..1
    SegmentType type;     // shape of the segment that STARTS at this node
    float tension;        // -1..1, meaning depends on type
    uint8_t flags;        // snapped / selected
};

struct Shape {
    Node  nodes[64];
    int   count;
    bool  bipolar;
    char  name[32];
    uint32_t revision;    // bumped on every edit, drives LUT rebuild
};
```

Node 0 is pinned to `x = 0`; the last node is pinned to `x = 1`. Minimum 2 nodes, maximum 64.

### 3.2 Segment types

| Type | Formula (normalised `t` across segment) | Tension meaning |
|------|------------------------------------------|-----------------|
| `Linear` | `y0 + (y1-y0)·t` | ignored |
| `Hold` | `y0` for `t<1`, then `y1` | ignored |
| `Curve` | `y0 + (y1-y0)·t^(e)`, `e = 2^(3·tension)` | >0 slow start, <0 fast start |
| `SCurve` | smoothstep, `3t²-2t³` warped by tension | sharpness |
| `Expo` | `y0 + (y1-y0)·(1 - 2^(-k·t))/(1 - 2^(-k))` | knee position |
| `Bezier` | cubic Bézier with two derived handles at `±tension·0.33` | handle length |
| `Noise` | seeded smoothed noise between `y0` and `y1` | roughness |

All types are pure functions of `t ∈ [0,1]` with `f(0)=y0`, `f(1)=y1` — required so the LUT is
continuous at node boundaries.

### 3.3 Evaluation strategy

Two paths, one source of truth:

- **Message/UI thread:** exact analytic evaluation, used for drawing and hit-testing at any zoom.
- **Audio thread:** `ShapeLUT` — 1024 `float` samples rendered from the exact evaluator, linearly
  interpolated. Max interpolation error measured at < 1e-4 of full scale, inaudible for modulation.

`ShapeLUT` is **double-buffered**:

```
edit on message thread → render into inactive buffer → atomic index flip → audio reads new buffer
```

The retired buffer returns to a free list and is cleared on the message thread. No allocation and no
lock on the audio path. LUT render cost: ~40 µs for 64 shapes × 1024 points, message thread only.

### 3.4 Shape bank

- 64 slots.
- Steps reference slots by index → "per-step shapes" and "shape presets" share one mechanism.
- **Copy-on-write:** editing a shape used by 5 steps edits one object; explicitly "duplicate" to fork.
- Slot 0 is reserved as the lane's *default* shape and is what a fresh lane draws.
- Preset persistence stores the whole bank plus a name table.

### 3.5 Snapping

| Setting | Behaviour |
|---------|-----------|
| Snap grid | 1/64, 1/32, 1/16, 1/8, 1/4, 1/2 of shape width, or Off |
| Snap Y | Off / 0.05 / 0.1 / 0.25 |
| Magnet | Nodes within 6 px of a grid line snap on drag |

Snapping applies to authored node positions only; playback always uses the resulting shape.

## 4. Sequencer / timing

### 4.1 Musical position

```
ppqAtBlockStart  : from host (or free-run accumulator)
bpm              : from host (or manual)
samplesPerQuarter = 60 / bpm * sampleRate
```

Per sample `i`, musical position advances by `bpm / (60 · fs)`. The engine keeps a **double-precision
phase accumulator** and re-locks to host PPQ at every block start:

```
if (hostValid) phase = hostPPQ  + correction * 0.02   // gentle, avoids clicks on loop jumps
else           phase += n / samplesPerQuarter
```

Loop jumps (host PPQ goes backwards) force an immediate re-lock plus a retrigger if the lane's
retrigger mode is `Transport`.

### 4.2 Step derivation

```
stepDurPPQ = gridPPQ / rate
raw        = phase / stepDurPPQ + phaseOffsetSteps
warped     = swingWarp(raw)                  // §5
step       = floor(warped) mod steps
u          = frac(warped)                    // 0..1 within step
```

`direction` transforms `step`:

| Mode | Transform |
|------|-----------|
| Fwd | `step` |
| Rev | `(steps-1) - step` |
| PingPong | `triangular(step, steps)` |
| Random | `perm[cycle][step]` from seeded shuffle per cycle |

### 4.3 Ratchets

A step with `ratchet = r` divides its span into `r` equal sub-hits; the shape is evaluated within
each sub-hit (`u_sub = frac(u · r)`), and `level` scales each hit. Implemented inside step evaluation,
no extra state.

### 4.4 Probability

At each step boundary, a seeded PRNG draw decides whether the step fires. If it does not fire, the
lane **holds** the previous value (default) or outputs the step's `level × shape floor`, per
`probabilityMode`. Reproducible across renders with the same seed.

### 4.5 Step boundaries and sample accuracy

Step boundaries are computed analytically per sample from the phase, not from a block-level "did we
cross a boundary" test. Consequence: a step transition lands on the **exact sample** where the phase
crosses the boundary, for any block size, including blocks that straddle two boundaries.

## 5. Swing

Swing warps time within each **pair** of steps so the second step arrives late.

```
s        = swing / 100                         // 0..1
ratio    = 0.5 + s * (2/3 - 1/2)               // 0.5 straight → 0.6667 triplet
pairIdx  = floor(raw / 2)
inPair   = raw - 2*pairIdx                     // 0..2
if inPair < 2*ratio:
    warped = 2*pairIdx + inPair * (0.5 / ratio)      // map to 0..1
else:
    warped = 2*pairIdx + 1 + (inPair - 2*ratio) * (0.5 / (1 - ratio))
```

Properties:

- `swing = 0` → identity (straight).
- `swing = 100` → 66.67 % / 33.33 % (triplet shuffle).
- Continuous and monotonic across the pair boundary, so shapes never jump.
- Applied **before** step index derivation, so ratchets and per-step shapes swing with the grid.
- Swing interacts with odd sequence lengths by design (pairs wrap at the sequence loop; the last
  odd step keeps straight timing).

## 6. Retrigger

| Mode | Reset trigger | Notes |
|------|---------------|-------|
| Transport | Host play start, loop jump backwards, or PPQ jump > 1 beat | Default |
| Note | First MIDI note-on after ≥ 100 ms of silence (configurable mono/any) | Lane-local note channel filter |
| Sidechain | Detected transient above threshold (see 04 §5) | External audio drives the sequence |
| Manual | UI "retrigger" button or MIDI CC | Performance control |
| Free | Never; phase runs continuously | Ignores transport |

Retrigger semantics: phase resets to `phaseOffset`, step becomes 0, and the lane output ramps to the
new value over `smoothing` ms (no click). A retrigger does **not** reset effect internal state
(delay tails, reverb) — those have their own bypass/reset policy.

## 7. Playback mode: Shape vs Follow

Both Shape and Follow modes are specified; Follow remains experimental.

- **Shape** (verified): the sequencer walks the assigned shapes; lane output is shape value × step
  level.
- **Follow** (provisional, feature-flagged): the lane output is a continuous function of the
  sidechain envelope rather than the step clock. Two candidate implementations are specified; the
  one matching the demo becomes the default and the other is removed.
  - `F1 — Amplitude follow`: shape is evaluated at a position derived from the current sidechain
    envelope (`u = clamp(env)`), so louder input sweeps further along the curve.
  - `F2 — Envelope follower mode`: shape is used as a transfer curve mapping sidechain envelope to
    output; the sequencer is bypassed entirely.

Implementation must keep both behind `LaneMode::Follow` so neither affects `Shape` audio.

## 8. Routing matrix

### 8.1 Slot model

Each layer owns 8 mod slots. A slot is:

```cpp
struct ModSlot {
    int16_t source;        // lane 0..7, or built-in source ids (see below)
    int16_t destination;   // index into the layer's modulatable destination list
    std::atomic<float> depth;   // -1..1, automatable
    float   offset;        // -1..1, state only
    bool    bipolar;       // state only
    CurveId curve;         // linear / exp
    float   smoothMs;      // per-slot extra smoothing
    bool    enabled;
};
```

- `depth` is the only automatable field → one parameter per slot (64 parameters total).
- `source`, `destination`, `curve`, `enabled` live in state and are edited via the UI (they are not
  meaningful automation targets).
- Multiple slots may target the same destination; contributions **sum** and are clamped to the
  parameter's legal range.

### 8.2 Sources

| ID | Source | Notes |
|----|--------|-------|
| 0–7 | Lanes 1–8 | Full sequencer lanes |
| 8 | Sidechain envelope (broadband) | Post-filter, pre-trigger |
| 9 | Sidechain low band | < 200 Hz |
| 10 | Sidechain mid band | 200 Hz – 3 kHz |
| 11 | Sidechain high band | > 3 kHz |
| 12 | MIDI velocity | Last note-on, with 1 s decay |
| 13 | MIDI mod wheel | CC 1 |
| 14–17 | Macros 1–4 | User-facing 0–1 controls (ACNA) |
| 18+ | Reserved for LFOs (1.1) | — |

### 8.3 Destination sets

Every module publishes a fixed destination list; the first entry is always `mix`. Modulation is
**normalised**: a slot with `depth = 1` sweeps the destination across its full range from the base
value in the direction of travel. For a parameter whose base is mid-range, `depth = 1` reaches the
nearest bound; `depth = -1` reaches the other. This is predictable and prevents clipping at bounds.

Per-destination resolution rules (used by modules):

| Destination | Resolution |
|-------------|------------|
| `cutoff` | additive in **semitones** (±72 st full depth), applied in log domain |
| `resonance` | additive, clamped to module Q range |
| `drive`, `mix`, `width` | additive in normalised space |
| `delayTime` | multiplicative in log space (musically even sweeps) |
| `pitch` | additive in semitones, smoothed to avoid zipper |
| `pan` | additive, constant-power law applied after |

### 8.4 Resolution cost

Per sample per layer: `Σ enabled slots` (≤ 8) of `mul + add`. At 192 kHz × 8 layers × 8 slots this is
~12 M FLOP/s — negligible next to module DSP. No branches on `enabled` inside the inner loop:
disabled slots have `depth = 0`, which costs the same as a multiply.

## 9. Stereo lane behaviour

- Lane output is mono by default (one value per sample, shared L/R).
- `phase` offsets can be applied per channel (`stereoPhase`), producing L/R divergence for autopan
  and stereo-width lanes.
- Modules may declare `stereoAware`, in which case they receive one lane value per channel. This is
  how X5 (stereo manipulation) lands without changing the matrix.

## 10. Testing hooks

- `Sequencer::debugPhase()` exposes internal phase and step for tests.
- A headless `renderLane(lane, ppqStart, n)` API produces deterministic control buffers used by the
  timing test suite (AT-T01…AT-T09).
