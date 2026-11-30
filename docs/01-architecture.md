# 01 — Architecture

## 1. Principles

1. **Modulation and DSP are separate subsystems.** Adding a module must never touch sequencer code.
2. **Everything is a fixed-size pool.** Layers, lanes, shapes, grains, nodes: all bounded at compile
   time or at `prepareToPlay`, never grown on the audio thread.
3. **The audio thread owns the sound; the message thread owns the truth.** UI edits are published
   through lock-free handoffs, never applied while a buffer is being rendered.
4. **One sample path, one cost.** No data-dependent branching that changes algorithmic cost per
   sample (shape evaluation, grain spawning and modulation are all constant-time).

## 2. Signal flow

```
                       ┌──────────────────────────────────────────────────┐
 DAW audio  ──────────▶│  INPUT STAGE                                     │
 (main bus)            │  channel map · mono/stereo adapt · DC block      │
                       └───────────────┬──────────────────────────────────┘
                                       │
   ┌───────────────────────────────────┼───────────────────────────────────┐
   │                                   ▼                                   │
   │                    ┌──────────────────────────────┐                   │
   │                    │  LAYER CHAIN (serial)        │                   │
   │                    │  L1 → L2 → … → L8            │                   │
   │                    │  each: module DSP + mix      │                   │
   │                    └──────────────┬───────────────┘                   │
   │                                   │                                   │
   │                                   ▼                                   │
   │                    ┌──────────────────────────────┐                   │
   │                    │  OUTPUT STAGE                │                   │
   │                    │  master mix · gain · meter   │                   │
   │                    └──────────────┬───────────────┘                   │
   │                                   ▼                                   │
   │                              DAW output                               │
   │                                                                       │
   │  ┌───────────────┐   ┌────────────────┐   ┌────────────────────────┐  │
   └─▶│ SIDECHAIN     │──▶│ TIMING ENGINE  │──▶│ MODULATION ENGINE      │──┘
      │ aux input     │   │ host PPQ, MIDI │   │ 8 lanes · shape bank   │
      │ HP · 3 bands  │   │ retrigger      │   │ LUT eval · smoothing   │
      │ envelopes     │   │ swing          │   │ routing matrix         │
      └───────────────┘   └────────────────┘   └────────────────────────┘
```

The modulation engine runs **ahead of** the layer chain within each process block: it renders one
control value per sample into small per-slot buffers, then the layer chain consumes them. This keeps
modulation sample-accurate without interleaving control logic into DSP inner loops.

Sequence per `processBlock`:

1. Drain MIDI, resolve transport (PPQ, BPM, playing state, loop jumps).
2. Compute the block's musical span; detect step boundaries and retrigger events.
3. For each active lane: evaluate shaped value per sample into `laneOut[lane][0..n)`.
4. For each layer in serial order: for each sample, resolve its destination values from the mod
   matrix (base parameter + Σ slot contributions), run module DSP, crossfade with dry by `mix`.
5. Apply master mix, gain, metering; write output.

## 3. Source layout

```
/
  CMakeLists.txt
  cmake/                       JUCE, pluginval, packaging helpers
  design/
    parameters.yaml            machine-readable parameter manifest (codegen source)
  docs/                        this specification
  source/
    core/
      PluginProcessor.{h,cpp}  AudioProcessor, buses, processBlock
      PluginEditor.{h,cpp}     top-level editor
      ParamIDs.h               generated constexpr IDs
      ParamLayout.cpp          generated AudioProcessorValueTreeState layout
      Transport.{h,cpp}        PPQ/BPM/playing resolution, loop detection
      MeterSource.{h,cpp}      atomic peak/RMS publication to UI
    mod/
      Shape.{h,cpp}            node model, evaluation (message thread)
      ShapeBank.{h,cpp}        pool of 64 shapes, COW, presets
      ShapeLUT.{h,cpp}         1024-point render + double-buffered publish
      Sequencer.{h,cpp}        step clock, swing warp, direction, probability
      ModLane.{h,cpp}          sequencer + shape refs + smoothing → output signal
      ModMatrix.{h,cpp}        slot table, per-sample destination resolution
      Smoother.h               one-pole / linear-ramp helpers
    dsp/
      LayerHost.{h,cpp}        chain of 8 layers, bypass, mix crossfade
      EffectLayer.{h,cpp}      type dispatch, per-layer state, 8 mod slots
      Effects.h                module interface
      modules/
        VolumeModule, FilterModule, DistortionModule, PhaserModule,
        FlangerModule, ChorusModule, DelayModule, ReverbModule,
        ResonatorModule, ParticleModule, PitchModule, PanModule
      common/
        SVF.h                  TPT state-variable filter
        Ladder.h               optional 4-pole ladder character
        DelayLine.h            fractional delay, Hermite interpolation
        Allpass.h              first-order + Schroeder allpass
        Oversampler.h          4× IIR halfband (distortion only)
        Grain.h                grain struct + Hann/Tukey windows
        FDN.h                  8-line feedback delay network
        PRNG.h                 xorshift32, per-layer seeded
        DCBlocker.h
    sc/
      SidechainAnalyzer.{h,cpp}   HP, 3-band split, per-band envelope
      TriggerDetector.{h,cpp}     peak / transient / gate detection
    state/
      StateManager.{h,cpp}     to/from ValueTree, versioning, migration
      PresetManager.{h,cpp}    user preset IO, factory index, three tiers
      UndoHistory.{h,cpp}      snapshot-based, 100 levels
    ui/
      LookAndFeel.{h,cpp}      palette, typography, common widgets
      TopBar, LayerRail, ShapeEditor, SequencerView,
      ModulePanel, ModMatrixView, SidechainPanel, PresetBrowser, Meters
  tests/
    unit/                      Catch2: DSP, shape math, timing, state
    host/                      pluginval scripts, render fixtures
```

## 4. Key types

### 4.1 `EffectLayer`

One layer = one module + mix + 8 mod slots.

```cpp
struct EffectLayer
{
    std::atomic<int>   type;          // ModuleType, -1 = empty
    std::atomic<bool>  enabled;
    std::atomic<float> mix, gainDb, pan;

    std::unique_ptr<Effect> effect;   // concrete module, created on prepare
    ModuleParams            params;   // audio-thread mirror of APVTS values
    ModSlot                 slots[kMaxModSlots]; // 8
    float                   slotValue[kMaxModSlots]; // resolved per sample
};
```

`Effect` is a tiny interface so the layer host never switches on type inside a sample loop:

```cpp
class Effect
{
public:
    virtual ~Effect() = default;
    virtual void prepare(double sr, int maxBlock) = 0;
    virtual void reset() = 0;
    virtual void setParams(const ModuleParams&) = 0;   // called per block
    virtual void process(float* L, float* R, int n, const ModIn&) = 0;
};
```

`ModIn` carries up to 3 resolved modulation amounts per destination so modules can request exactly
what they need (`cutoffSemis`, `resonance`, `mix`, …) without knowing about lanes.

### 4.2 `ModLane`

```cpp
struct ModLane
{
    std::atomic<bool>  enabled;
    Sequencer          seq;        // step clock + swing + direction
    std::atomic<int>   shapeRef[kMaxSteps]; // shape bank indices
    LaneParams         params;     // steps, grid, rate, swing, smoothing…
    float              out;        // current control value 0..1 (or -1..1)
};
```

### 4.3 Parameter mirroring

The audio thread never reads `AudioProcessorValueTreeState` directly (it is a `ValueTree` and is
not lock-free). Instead:

- A `juce::AudioProcessorParameter::Listener` / timer-free `ParameterAttachment` publishes each
  changed value into a `std::atomic<float>` inside a POD `Params` struct.
- `processBlock` reads atomics into a stack-local snapshot at block start, applies block-rate
  smoothing, and never touches the tree again.

Full table of what is automatable in [05](05-parameters.md).

## 5. Real-time contract

| Rule | Enforcement |
|------|-------------|
| No heap allocation in `processBlock` | Custom `operator new` trap in debug builds; CI test asserts zero allocations during a 60 s render |
| No mutex/lock on audio thread | `juce::SpinLock` forbidden in `source/dsp`; reviewed in CI by grep |
| No file I/O on audio thread | Preset IO runs on a background thread; audio thread only reads a prepared snapshot |
| No `std::function` allocation per sample | Fixed function pointers / virtual dispatch only |
| Bounded stack use | No VLAs, no large stack buffers (`maxBlock` ≤ 2048) |
| Denormals flushed | FTZ/DAZ set in `processBlock` entry, restored on exit |
| Deterministic | Same input + same state + same seed → identical output |

## 6. Bus / channel configuration

| Config | Main in | Main out | Sidechain |
|--------|---------|----------|-----------|
| Stereo | 2 | 2 | 2 (optional, `kAux`) |
| Mono | 1 | 1 | 1 |
| Mono→Stereo | 1 | 2 | 2 |
| Stereo→Mono | 2 | 1 | 2 |

Rules:

- If mono in / stereo out, the layer chain runs in mono and is widened by the output stage's
  stereo spread; stereo-only modules (Chorus width, Flanger spread) collapse gracefully.
- If the sidechain bus has no channels (host didn't connect it), `SidechainAnalyzer` outputs zero and
  the lane retrigger falls back to its configured non-sidechain mode.

## 7. Build

| Item | Value |
|------|-------|
| Toolchain | CMake ≥ 3.24, C++20 |
| Framework | JUCE 8.x (pinned submodule or `FetchContent` with tag) |
| Windows | MSVC 19.4x (VS 2022), `/fp:fast` off, `/arch:AVX2` optional target |
| macOS | Xcode 16, `-O2`, deployment target 11.0 |
| Formats | `VST3` (primary), `AU`, `AAX`, `Standalone` (dev) |
| C++ warnings | `/W4` + `/WX` on MSVC, `-Wall -Wextra -Werror` on clang |
| Sanitisers | ASan + UBSan job on Linux/macOS in CI |
| Plugin validation | `pluginval --strictness-level 10` on Win + macOS |
| Tests | Catch2 v3, `ctest`, plus a golden-render harness |

Target artefacts: `SHIFTR.vst3`, `SHIFTR.component`, `SHIFTR.aaxplugin`, `SHIFTR.exe`.

### 7.1 CMake target graph

```
shiftr_dsp        (static lib, no JUCE GUI, no juce_audio_processors)
shiftr_plugin     (shared code, JUCE module headers via juce_add_plugin)
shiftr_tests      (links shiftr_dsp + shiftr_plugin)
shiftr_standalone (dev only)
```

`shiftr_dsp` deliberately excludes GUI and `AudioProcessor` so DSP can be unit-tested headless and
reused by future ACNA products.

## 8. Extensibility hooks

- **New effect type**: implement `Effect`, register in `ModuleType` + factory table + parameter
  manifest. No sequencer or matrix change.
- **New lane playback mode**: extend `Sequencer::Mode` enum; the lane output contract stays
  `float` so the matrix is unaffected.
- **Multiband (X2)**: `LayerHost` becomes `Chain × 3` with a Linkwitz-Riley 4th-order splitter in
  front. Nothing below it changes.
- **New modulation source** (LFO, macro, envelope): implements the `ControlSource` interface
  (`prepare`, `tick(ppq, n) → float`), gets a source ID, appears in the matrix.
