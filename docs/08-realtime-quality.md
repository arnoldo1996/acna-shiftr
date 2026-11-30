# 08 — Real-Time & Quality

## 1. The real-time contract

These are hard rules, enforced by tests and code review. A violation is a release blocker, not a
tuning issue.

| # | Rule |
|---|------|
| RT1 | No heap allocation (`new`, `malloc`, `std::vector::push_back`, `std::string` growth, `std::function` capture) on the audio thread |
| RT2 | No locks, no condition variables, no `std::mutex`, no `juce::CriticalSection` on the audio thread |
| RT3 | No file or network I/O on the audio thread |
| RT4 | No unbounded loops; every loop bound is a compile-time constant or a `prepare`-time value |
| RT5 | No exceptions escaping `processBlock` |
| RT6 | No `std::shared_ptr` copy on the audio thread (atomic loads of raw pointers only) |
| RT7 | No logging on the audio thread (a lock-free ring buffer to the UI thread is allowed) |
| RT8 | Denormals flushed per block; recursive states carry `+1e-20` |
| RT9 | No denormal-triggering `pow`/`exp` per sample; coefficient tables precomputed |
| RT10 | Deterministic: identical input + state + seed → identical output |

## 2. Threading model

```
Message thread            Audio thread              Background thread
─────────────            ────────────              ─────────────────
UI edits, undo            processBlock              preset IO (load/save)
shape editing             parameter snapshot        factory index scan
LUT render (inactive)  →  atomic pointer swap       crash logs
preset metadata           meter publication         oversampling IR load
```

### 2.1 Handoff primitives

| Data | Mechanism |
|------|-----------|
| Parameter values | `std::atomic<float>` per parameter, written by attachments; read once per block into a POD snapshot |
| Shape LUTs | Double-buffered `std::atomic<ShapeLUT*>`, RCU-style retire list drained on the message thread |
| Preset apply | Background thread builds a `StateSnapshot`; audio thread swaps an index atomically at a block boundary |
| Module type change | Message thread prepares the new module; audio thread crossfades over 20 ms; old module retired on the message thread |
| Meters | `std::atomic<float>` arrays, 30 Hz reads |
| MIDI | `juce::MidiBuffer` (non-allocating after `ensureSize` in `prepare`) |

### 2.2 Retire / reclaim

Objects replaced during playback (old LUT, old module) go into a lock-free SPSC queue. The message
thread drains it on a 50 ms timer and deletes. No object is freed on the audio thread, ever.

## 3. Buffer strategy

| Aspect | Spec |
|--------|------|
| Host block | Split internally into ≤ 64-sample sub-blocks before module processing |
| Why | Bounds coefficient updates and smoothing resolution independently of host block size |
| Modulation | Rendered **per sample** into lane buffers, independent of sub-block size |
| Latency | 0 samples reported |
| Max block | 2048 (host-configured larger values are processed in chunks) |
| Zero-length block | Must be a safe no-op |
| In-place | Must support `in == out` buffer aliasing |
| Non-interleaved | JUCE's default; interleaved never assumed |

## 4. CPU budget

Reference machine: 4-core 2.6 GHz laptop-class CPU, 48 kHz, 128-sample buffer.

| Scenario | Budget | Target |
|----------|--------|--------|
| Empty plugin (all layers Empty) | ≤ 0.5 % | 0.2 % |
| 1 Volume layer + 1 lane | ≤ 1.5 % | 0.8 % |
| 8 layers, all Volume/Filter/Pan | ≤ 6 % | 4 % |
| 8 layers incl. Reverb + Delay + Particle + Distortion | ≤ 18 % | 12 % |
| Worst case (all 8 layers heavy, 4× OS) | ≤ 30 % | 22 % |
| Sidechain active | +0.4 % | 0.3 % |
| UI open, playing, 60 fps | +1.5 % | 1.0 % |

Measurement method: `bench/` harness renders 60 s of pink noise through a fixed preset per scenario,
reports median and 95th-percentile block time. CI tracks regressions with a 10 % threshold.

### 4.1 Per-sample cost discipline

- Shape evaluation: one LUT lookup + lerp (~6 ops).
- Lane smoothing: one-pole (~3 ops).
- Mod slot resolution: 3 ops per enabled slot; disabled slots still cost 3 (no branch).
- Module DSP dominates and is budgeted per module in [03](03-dsp-modules.md).

## 5. Memory budget

| Item | 48 kHz | 192 kHz |
|------|--------|---------|
| Delay lines (8 × 2 s stereo) | 6.1 MB | 24.6 MB |
| Particle buffers (8 × 2 s stereo) | 6.1 MB | 24.6 MB |
| Reverb networks (8) | 1.2 MB | 4.8 MB |
| Shape bank + LUTs | 0.3 MB | 0.3 MB |
| State, undo, UI | 25 MB | 25 MB |
| **Total** | **≈ 39 MB** | **≈ 80 MB** |

Hard ceiling: 128 MB. Exceeding it fails the memory test.

## 6. Numerical quality

| Concern | Rule |
|---------|------|
| Internal precision | `float` for audio; `double` for phase accumulators and filter coefficient math |
| Filter stability | TPT topology; no coefficient can make the filter unstable by construction |
| Headroom | +12 dBFS input tolerated without internal clipping; soft-clip at the layer output only above +6 dBFS |
| DC | Every module that can generate DC (distortion, asymmetric saturation) includes a DC blocker |
| Denormals | FTZ/DAZ set on entry, restored on exit (JUCE `ScopedNoDenormals`) |
| NaN guard | Per-block NaN/Inf scan in debug; in release, a cheap "if (out != out)" guard on layer output resets the layer (documented, logged once) |
| Silence | 0 in → 0 out for all modules except Particle feedback tails |

## 7. Sample-rate handling

- Every time constant (attack, release, smoothing, LFO) is expressed in ms or Hz and converted at
  `prepare`, never hard-coded in samples.
- Delay lines sized at the current sample rate, reallocated only in `prepare`.
- Oversampling factors fixed at 4× regardless of host rate; at 192 kHz the user can select
  `g_quality = Eco` to reduce distortion oversampling to 2× (documented trade-off).
- Filter cutoff clamped to `0.45 · fs` internally while displaying the requested value.

## 8. Host compatibility

Mandatory validation matrix for 1.0:

| Host | Platform | Checks |
|------|----------|--------|
| Ableton Live 11/12 | Win, macOS | Automation write/read, PDC, sidechain routing, preset recall |
| Cubase 13/14 | Win, macOS | VST3 sidechain, parameter gestures, offline render |
| FL Studio 21+ | Win | Parameter naming, sidechain, state recall |
| Logic Pro | macOS | AU validation (`auval`), latency, automation |
| Reaper | Win, macOS | Stress: rapid preset switching, tiny buffers |
| Studio One 6 | Win | Sidechain, render |
| Bitwig 5 | Win, macOS | Modulation host interplay, parameter count handling |

Additional requirements:

- `pluginval --strictness-level 10` passes on both platforms.
- `auval -v aufx Shp1 Acna` passes.
- No parameter count or naming issues (≤ 24 chars, stable IDs).
- Editor opens/closes 100× without leaks (ASan/leak detector).
- Buffer sizes 1, 16, 32, 64, 128, 512, 1024, 2048 all pass the render test.
- Host transport absent: no crash, free-run fallback.
- Host tempo change while playing: no click, phase re-locks smoothly.

## 9. Build & CI

```
CI pipeline
├─ configure (Win MSVC / macOS Xcode / Linux clang)
├─ build (Debug + Release)
├─ unit tests (ctest)
├─ sanitisers (ASan/UBSan on Linux)
├─ realtime audit (allocation trap render, 60 s)
├─ benchmark vs baseline (fail on >10 % regression)
├─ pluginval level 10
├─ auval (macOS)
└─ package artefacts
```

Static checks:

- `grep` ban: `new `, `malloc(`, `std::vector<Node>` growth, `mutex`, `fstream` inside `source/dsp`.
- Include hygiene: `source/dsp` must not include `juce_gui_*` or `juce_audio_processors`.

## 10. Crash / hang policy

- Any crash in a host is release-blocking, including on close.
- A hang for > 2 s in `processBlock` is release-blocking.
- Sensitive areas: module type switching under automation, preset load during playback, editor
  destruction while audio runs, sidechain bus appearing/disappearing.

## 11. Logging

- No logging on the audio thread.
- A ring buffer drains to a rotating log file (max 5 MB, 3 files) only when
  `--acna-debug` / an opt-in setting is enabled.
- Never log file paths from user home directories without opt-in.
