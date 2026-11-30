# 09 — Acceptance Tests

Every test has an ID, a method and a **measurable** pass criterion. A test that cannot fail
automatically is marked `[manual]` and requires a recorded session (host, OS, steps, result) attached
to the release ticket.

Test harness: `tests/unit` (Catch2, headless DSP), `tests/host` (pluginval + render fixtures),
`bench/` (performance), `golden/` (approved renders and screenshots).

---

## A. General / lifecycle (AT-G)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-G01 | Instantiate empty | All formats, 5 hosts | Editor opens, no crash, silence in → silence out |
| AT-G02 | Repeated prepare | `prepareToPlay` 100× with alternating SR/block | No crash, no leak, output stable |
| AT-G03 | Zero-length block | `processBlock` with 0 samples | Safe no-op, no state change |
| AT-G04 | Tiny block | block size 1 at 44.1/48/96/192 kHz, 60 s | Output identical to 512-sample render (bit-exact) |
| AT-G05 | Buffer aliasing | in-place processing | Output identical to non-aliased |
| AT-G06 | Editor open/close ×100 | ASan build | Zero leaks, zero crashes |
| AT-G07 | Parameter sweep | pluginval level 10 | Completes, no crash, no NaNs |
| AT-G08 | Bypass | `g_bypass` toggled during play | ≤ 10 ms crossfade, no click (spectral discontinuity < −80 dBFS) |
| AT-G09 | NaN input | Inject NaN/Inf for 1 block | Recovers within 1 block; no persistent NaN |
| AT-G10 | Extreme params | All params at min and max simultaneously, 10 s | Finite output, ≤ +12 dBFS after output gain |

## B. Timing & sequencer (AT-T)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-T01 | Step boundary accuracy | 1/16 grid at 120 BPM, impulse shape, 44.1/48/96/192 kHz | Every step onset within ±1 sample of the analytic PPQ position over 10 min |
| AT-T02 | Block-size independence | Same render at block 1, 17, 64, 512 | Bit-identical lane output |
| AT-T03 | Host loop jump | PPQ jumps backwards | Phase re-locks in ≤ 2 blocks, no click, retrigger occurs |
| AT-T04 | Tempo change | 120 → 174 BPM while running | No discontinuity > 1 sample; step phase continuous |
| AT-T05 | Swing 0 % | Render vs straight grid | Bit-identical |
| AT-T06 | Swing 100 % | Measure step onsets | Second step of each pair at 66.67 % ± 0.1 % of pair duration |
| AT-T07 | Rate polyrhythm | Rate 0.75, 16 steps | Pattern repeats every 21.33 steps; sequence length honoured |
| AT-T08 | Direction modes | Fwd/Rev/PingPong/Random | Step order matches spec exactly; Random reproducible with the same seed |
| AT-T09 | Retrigger: note | MIDI note-on during run | Phase resets within 1 sample of the event |
| AT-T10 | Retrigger: transport | Play/stop/play | Resets on play start; free-run mode does not reset |
| AT-T11 | Probability | prob 50 %, 1000 steps, fixed seed | Fires within 500 ± 25 times; identical across two renders |
| AT-T12 | Ratchet | Ratchet 3 on a step | Exactly 3 sub-hits, evenly spaced ± 1 sample |
| AT-T13 | Odd length | 7 steps at 1/16 | Loop length = 7 steps exactly; no extra step |
| AT-T14 | Phase offset | Phase 180° | Lane output inverted in time by half a step (± 1 sample) |

## C. Shape engine (AT-S)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-S01 | LUT accuracy | 64 random shapes, 1000 points each vs analytic eval | Max error < 1e-4 |
| AT-S02 | Node continuity | All segment types, adjacent segments | `f(1) == next.f(0)` within 1e-6 |
| AT-S03 | Monotonic X enforcement | Attempt to drag a node past its neighbour | X clamped, order preserved, no crash |
| AT-S04 | Node limits | 2 and 64 nodes | Renders correctly; 65th rejected |
| AT-S05 | Live edit while playing | Drag a node at 60 Hz for 10 s | No dropout, no click > −80 dBFS, new curve audible within 1 block |
| AT-S06 | LUT swap safety | 10 000 edits under ASan + audio render | Zero use-after-free, zero allocations on audio thread |
| AT-S07 | Shape preset round trip | Save/load 64 shapes | Node values identical to 1e-6 |
| AT-S08 | Copy-on-write | Two steps sharing a shape; edit one | Both change (shared) until explicit duplicate |
| AT-S09 | Snapping | Snap 1/16 and Y 0.1 | Node lands on exact grid values |

## D. DSP modules (AT-D)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-D01 | Null test | `mix = 0` for each of 12 modules | Output identical to input (±1 LSB) |
| AT-D02 | Impulse response | Each module, 10 s tail | Finite, decaying, no NaN |
| AT-D03 | Stability sweep | All continuous params min↔max at 48/192 kHz | No NaN/Inf, ≤ +12 dBFS |
| AT-D04 | Cutoff tracking | Filter, cutoff 20 Hz–20 kHz | −3 dB point within 5 % of target (12 dB slope) |
| AT-D05 | Resonance peak | Filter Q sweep | Peak gain monotonic, no self-oscillation above Q 20 |
| AT-D06 | Alias suppression | Distortion, 1 kHz, drive 36 dB | Largest alias < −40 dBFS relative to fundamental |
| AT-D07 | Modulation zipper | 1 Hz full-range lane on each primary destination | No artefact > −80 dBFS relative to signal |
| AT-D08 | Gain drift | 10 min pink noise through each module | Output RMS drift < 0.1 dB |
| AT-D09 | Stereo integrity | Correlated input, all modules | No unintended channel swap or cancellation; `width = 0` collapses correctly |
| AT-D10 | Delay time accuracy | Delay 350 ms | Echo at 350 ms ± 1 sample |
| AT-D11 | Delay division change | Switch 1/8 → 1/4 at 90 % feedback | No click; crossfaded |
| AT-D12 | Reverb decay | RT60 measurement, decay 2.5 s | Measured 2.5 s ± 10 % |
| AT-D13 | Reverb tail | 20 s after input stops at decay 20 s | No NaN, no self-oscillation, decays below −90 dBFS |
| AT-D14 | Resonator tuning | Root C3, Fifth | Peaks within ±3 cents of 130.81 / 196.00 Hz |
| AT-D15 | Particle density | Density 25 grains/s, 10 s | 250 grains ± 5 %, output level stable ± 1 dB |
| AT-D16 | Particle determinism | Two renders, same seed | Bit-identical |
| AT-D17 | Pitch accuracy | +12 st on 440 Hz sine | Peak within ±5 cents |
| AT-D18 | Pan law | Position hard left, constant power | Right channel ≤ −60 dBFS, total power within 0.1 dB |
| AT-D19 | Layer order | Reorder two layers | Audible order changes within 1 block, no click |
| AT-D20 | Module switch | Change type during playback ×200 | No crash, ≤ 20 ms crossfade, no click |

## E. Sidechain (AT-C)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-C01 | Bus absence | No aux connected | Main output identical to silent external sidechain |
| AT-C02 | Trigger timing | 1 kHz burst crossing threshold | Trigger within ±1 sample |
| AT-C03 | Hysteresis | ±1 dB oscillation around threshold | Exactly one trigger per crossing pair |
| AT-C04 | Refractory | 10 triggers in 20 ms, refractory 40 ms | ≤ 1 trigger per 40 ms |
| AT-C05 | Band isolation | 60 Hz / 1 kHz / 8 kHz sines | Correct band source dominant; others < −40 dBc |
| AT-C06 | HP filter | 40 Hz cutoff on 30 Hz input | Envelope < −20 dB vs unfiltered |
| AT-C07 | Sensitivity | −24…+24 dB | Envelope scales monotonically, no clipping |
| AT-C08 | Listen safety | Toggle listen, save, reload | Never saved as on; audio restored |
| AT-C09 | Self mode | Switch External → Self | Main-path audio unchanged; modulation follows input |

## F. State & presets (AT-P)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-P01 | Round trip | Save → load → save | Normalised trees identical |
| AT-P02 | Render identity | Load preset, render 10 s | Bit-identical across two loads |
| AT-P03 | All factory presets | Load each, render 2 s | No NaN, no crash, ≤ +12 dBFS |
| AT-P04 | Migration | Each historical fixture | Loads, renders, no warning beyond expected |
| AT-P05 | Corrupt file | Truncated/garbage JSON | Current state unchanged, single clear error |
| AT-P06 | Future version | `version: 99` | Refuses read-only, no crash |
| AT-P07 | Atomic save | Simulate disk failure mid-write | Previous preset intact |
| AT-P08 | Save storm | 20 saves in 1 s during playback | Zero dropouts, no audio-thread file IO |
| AT-P09 | Default preset | Fresh instance, no host state | Matches `default.shiftr` |
| AT-P10 | Undo | 100 mixed edits, undo all, redo all | State matches at each checkpoint |
| AT-P11 | Shape tier | Save/load `.shpshape` | Only the target shape slot changes |
| AT-P12 | FX tier | Save/load `.shpfx` | Only the target layer's module + depths change |
| AT-P13 | Host state | Host save/reopen session | Full recall in all 5 test hosts |

## G. UI (AT-U) — mostly `[manual]`

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-U01 | Layout integrity | Screenshots at 1024×640, 1280×800, 2560×1440 | No overlap, all controls reachable |
| AT-U02 | Repaint budget | Instrumented paint timing | Full repaint ≤ 4 ms, curve ≤ 2 ms |
| AT-U03 | Frame rate | 60 s playback, editor open | 60 fps sustained (≥ 58 avg) |
| AT-U04 | DPI change | Drag window between 100 % and 200 % monitors | Re-layout correct, no audio interruption |
| AT-U05 | Keyboard | Every shortcut in 07 §9 | All work, no conflicts with host |
| AT-U06 | Accessibility | Screen reader on macOS/Windows | All controls announce name + value |
| AT-U07 | Contrast | Token audit | Text ≥ 4.5:1, graphics ≥ 3:1 |
| AT-U08 | Draw latency | Pointer to curve update | ≤ 16 ms perceived |
| AT-U09 | 60 s UI stress | Random clicking/dragging while playing | No crash, no audio dropout, no leak |

## H. Performance (AT-X)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-X01 | Empty CPU | Benchmark harness | ≤ 0.5 % |
| AT-X02 | 8 light layers | Benchmark | ≤ 6 % |
| AT-X03 | 8 heavy layers | Benchmark | ≤ 18 % |
| AT-X04 | Worst case | 8 heavy + 4× OS + sidechain | ≤ 30 % |
| AT-X05 | Load time | Cold instantiate | ≤ 250 ms |
| AT-X06 | Preset load time | Full state apply | ≤ 20 ms |
| AT-X07 | Factory preset decode | Each preset | ≤ 10 ms |
| AT-X08 | Memory | After prepare at 48/192 kHz | ≤ 39 / 80 MB (±10 %) |
| AT-X09 | Allocation audit | 60 s render, allocation hook | Zero audio-thread allocations |
| AT-X10 | Determinism | Same render twice | Bit-identical |

## I. Host integration (AT-H)

| ID | Test | Method | Pass criterion |
|----|------|--------|----------------|
| AT-H01 | pluginval | Win + macOS, level 10 | Pass |
| AT-H02 | auval | macOS | Pass |
| AT-H03 | Automation write | Live, Cubase, Logic, Reaper | Curve recorded matches UI movement |
| AT-H04 | Automation read | Same hosts | Playback matches, no zipper |
| AT-H05 | PDC | Latency reported vs measured | 0 vs 0 |
| AT-H06 | Offline render | Cubase/Live/Logic | Matches realtime render |
| AT-H07 | Sidechain routing | Cubase/Live/Studio One | Aux input selectable and functional |
| AT-H08 | Transport absent | Host without PPQ | Free-run at manual BPM, no crash |
| AT-H09 | Rapid preset switching | Reaper, 100 switches in 10 s | No crash, no dropout, state consistent |
| AT-H10 | Session recall | All hosts | Full recall including shapes, routing, sidechain |
| AT-H11 | Unload | Remove plugin while playing | No crash, no dangling thread |

---

## Sign-off matrix

| Gate | Tests required |
|------|----------------|
| M1 (modulation core) | AT-T01…T14, AT-S01…S09, AT-G02, AT-G04, AT-X10 |
| M2 (first 4 modules) | AT-D01…D09 for those modules, AT-G09 |
| M3 (8 layers + presets) | AT-P01…P13, AT-D19, AT-D20, AT-G07 |
| M4 (sidechain) | AT-C01…C09 |
| M5 (feature complete) | All AT-D, AT-H01, AT-H02 |
| 1.0 release | **Every test**, all hosts, both platforms |

Any test marked `[manual]` must be re-run on the release candidate, not carried over from a beta.
