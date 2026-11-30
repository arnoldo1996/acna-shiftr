# 03 — DSP Modules

Twelve module types. Each is a self-contained `Effect` implementation (see 01 §4.1) with a fixed
parameter set, a published mod-destination list, and the same contract:

- stereo in/out, zero reported latency;
- `mix = 0` is a **bit-exact** pass-through of that layer's input (crossfade, not silence);
- parameters smoothed where stepping would be audible;
- no allocation in `prepare`-adjacent calls except inside `prepare`, `reset`, and `setParams`.

Global conventions:

| Convention | Rule |
|------------|------|
| Gain staging | Modules are internally headroom-safe to +12 dBFS input; no output clipping below +6 dBFS |
| Smoothing | Continuous params: 20 ms one-pole unless stated; discrete/bool: 5 ms crossfade or immediate with ramp |
| Oversampling | Only Distortion (4× IIR). All other modules run native rate |
| Stereo | All modules process L/R independently unless stated; stereo-linked params by default |
| Denormals | Flush-to-zero at block entry; explicit `+1e-20` in recursive states |
| Randomness | All stochastic modules (Particle, Noise shapes) seeded per layer for determinism |

---

## 1. Volume

Amplitude shaping and ducking.

**Chain:** `in → gain (shaped) → pan → mix`

| Stage | Detail |
|-------|--------|
| Gain law | `duck`: `g = 1 - d·v`; `gate`: hard threshold at `floor`; `expand`: `g = 1 + d·v`; `trim`: static `g` |
| Depth | 0–60 dB of attenuation at full modulation |
| Smoothing | 0.5–100 ms, default 10 ms. Prevents clicks from stepped sequence values |
| Pan follow | Optional `pan = (v·2−1)·panFollow` at equal-power law |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `mode` | Duck / Gate / Expand / Trim | Duck | enum |
| `depth` | 0–60 | 24 | dB |
| `floor` | −60–0 | −60 | dB |
| `curve` | Lin / Exp / S / Log | Exp | enum |
| `smooth` | 0.5–100 | 10 | ms |
| `panFollow` | 0–100 | 0 | % |

**Destinations:** `depth`, `floor`, `panFollow`, `mix`.

**Edge cases:** at `depth = 60` and `v = 1` output must be −inf (silence), not −60 dB. Gate mode must
not chatter: 3 dB hysteresis on the threshold.

---

## 2. Filter

Musical filter with optional drive.

**Chain:** `in → [optional drive → 4×OS → filter → down] → mix`

| Aspect | Detail |
|--------|--------|
| Core | TPT state-variable filter (Zavalishin), unconditionally stable at any cutoff |
| Slopes | 12 dB (1× SVF), 24 dB (2× cascaded), 48 dB (4× cascaded) |
| Types | LP, HP, BP, Notch, Peak |
| Cutoff | 20 Hz – 20 kHz, log-skewed; internally clamped to `0.45·fs` |
| Resonance | 0–100 % → Q 0.5 … 24, with self-oscillation guard at Q > 20 (soft clip on state) |
| Drive | 0–24 dB pre-filter, `tanh` with 2× oversampling, auto-compensated post-gain |
| Keytrack | −100…+100 %, tracks last MIDI note (note 60 = centre) |

TPT update:

```
g  = tan(π·fc/fs)
k  = 1/Q
a1 = 1/(1 + g·(g + k));  a2 = g·a1;  a3 = g·a2
v3 = x - ic2
v1 = a1·ic1 + a2·v3
v2 = ic2 + a2·ic1 + a3·v3
ic1 = 2v1 - ic1;  ic2 = 2v2 - ic2
LP = v2;  BP = v1;  HP = x - k·v1 - v2;  Notch = x - k·v1;  Peak = LP - HP
```

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `type` | LP / HP / BP / Notch / Peak | LP | enum |
| `slope` | 12 / 24 / 48 | 24 | dB/oct |
| `cutoff` | 20–20000 | 1000 | Hz |
| `res` | 0–100 | 20 | % |
| `drive` | 0–24 | 0 | dB |
| `keytrack` | −100–100 | 0 | % |

**Destinations:** `cutoff` (semitones), `res`, `drive`, `mix`.

**Edge cases:** swept resonance at Q > 15 must not blow up at 192 kHz; coefficient recomputation is
per-sample only when modulated, otherwise once per 32-sample sub-block (cutoff changes < 0.01 % are
inaudible). Cascaded stages share one coefficient set. Drive engages the oversampler; at `drive = 0`
the oversampler is bypassed entirely to save CPU.

---

## 3. Distortion / Crush

Saturation and destructive processing.

**Chain:** `in → pre-gain → [4× IIR OS] → shaper → tone → [bit/rate crush] → DC block → mix`

| Mode | Transfer | Character |
|------|----------|-----------|
| Soft | `tanh(x·d)` | Warm, symmetric |
| Tube | asymmetric `x>0 ? tanh : tanh(x·0.7)` + DC block | Even harmonics |
| Fuzz | hard clip with 0.7 gain bias | Aggressive |
| Fold | triangle wavefold, 1–4 folds by drive | Metallic |
| Rectify | `abs(x)` blended with `x` by bias | Octave-up buzz |
| Crush | bit-depth + sample-rate reduction only | Digital |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `mode` | as above | Soft | enum |
| `drive` | 0–48 | 12 | dB |
| `bias` | −1–1 | 0 | — |
| `tone` | 0–100 | 50 | % (tilt: LP↔HP at 800 Hz) |
| `bits` | 1–16 | 16 | bit |
| `downsample` | 1–64 | 1 | × |
| `outTrim` | −24–0 | 0 | dB |

**Destinations:** `drive`, `bias`, `tone`, `bits`, `mix`.

**Aliasing:** mandatory 4× oversampling for all modes except `Crush`; measured alias suppression
≥ 40 dB at 1 kHz input, `drive = 36 dB`. Use ADAA (first-order) on `Soft`/`Fuzz` where it costs less
than oversampling — benchmark gate: ADAA wins if it beats OS by > 15 % CPU at equal THD.

**Edge cases:** `bits = 16` and `downsample = 1` must be a true bypass of the crush stage. Bit
reduction uses mid-tread quantisation with TPDF dither at −96 dBFS to avoid idle tones.

---

## 4. Phaser

**Chain:** `in → N× first-order allpass (modulated) → feedback → mix`

```
AP:  y = -a·x + xPrev + a·yPrev,   a = (1 - tan(π·fc/fs)) / (1 + tan(π·fc/fs))
```

- `N` stages in series; all share a modulation offset with per-stage frequency spread for a wider notch pattern.
- Feedback taken post-cascade, scaled by `fb/100`, with a one-sample safety clip.
- Internal LFO when `rate > 0`, otherwise purely modulation-driven.

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `stages` | 2 / 4 / 6 / 8 / 12 | 6 | — |
| `center` | 100–8000 | 700 | Hz |
| `depth` | 0–100 | 60 | % (octaves swept: depth/100 × 4 oct) |
| `feedback` | −95–95 | 40 | % |
| `rate` | 0.01–20 | 0.2 | Hz |
| `spread` | 0–180 | 0 | ° (L/R LFO offset) |

**Destinations:** `center`, `depth`, `feedback`, `rate`, `mix`.

**Edge cases:** feedback ≥ 90 % with a resonant source must not exceed ±2.0 internally; soft-clip at
the feedback node. Stage count changes crossfade over 10 ms.

---

## 5. Flanger

**Chain:** `in → mod delay (0.05–20 ms) → feedback → mix`

| Aspect | Detail |
|--------|--------|
| Delay modulation | LFO or lane; triangle/sine blend for vintage character |
| Interpolation | 4-point Hermite on the delay line; minimum 1-sample delay to keep feedback causal |
| Feedback | ±95 %, with 20 Hz high-pass inside the loop to prevent DC lock-up |
| Spread | L/R LFO phase offset, 0–180° |
| Through-zero | Optional: crossfades L/R and inverts one side to pass through zero delay |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `delay` | 0.05–20 | 2 | ms |
| `depth` | 0–100 | 50 | % |
| `feedback` | −95–95 | 45 | % |
| `rate` | 0.01–10 | 0.1 | Hz |
| `spread` | 0–180 | 90 | ° |
| `throughZero` | bool | off | — |

**Destinations:** `delay`, `depth`, `feedback`, `rate`, `mix`.

**Edge cases:** sweeping `delay` to 0.05 ms with 90 % feedback produces a strong comb; internal
limiter (soft knee at 0.98) prevents runaway. Delay-line length max 40 ms per channel, allocated in
`prepare`.

---

## 6. Chorus

**Chain:** `in → 1–4 modulated taps (different LFO phases) → width → mix`

| Aspect | Detail |
|--------|--------|
| Base delay | 5–40 ms, taps spread around the base |
| Voices | 1–4; each voice has its own LFO phase `2π·v/V` |
| Modulation | Triangle LFO, depth 0–100 % of ±3 ms |
| Width | M/S scaling of the wet signal, 0–200 % |
| Interpolation | Hermite; each tap is independent |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `voices` | 1–4 | 3 | — |
| `delay` | 5–40 | 18 | ms |
| `depth` | 0–100 | 35 | % |
| `rate` | 0.01–8 | 0.35 | Hz |
| `spread` | 0–180 | 120 | ° |
| `width` | 0–200 | 100 | % |

**Destinations:** `delay`, `depth`, `rate`, `width`, `mix`.

**Edge cases:** mono-in must still produce a stable image (voices panned by LFO phase, not hard L/R).
`width = 0` collapses wet to mono, which must not cancel.

---

## 7. Delay

**Chain:** `in → pre-delay tone → delay line (L/R) → damping in loop → stereo routing → mix`

| Aspect | Detail |
|--------|--------|
| Max time | 2 s per channel, allocated once |
| Sync | Host tempo division or free ms |
| Feedback | 0–95 %, with LP damping (500 Hz–20 kHz) and HP (20–1000 Hz) **inside** the loop |
| Ping-pong | 0–100 % cross-feed between channels |
| Diffusion | 0–100 %, 4 Schroeder allpasses in the loop for smear |
| Modulation | 0–100 % depth, 0.05–2 Hz, ±3 ms — de-flanges static repeats |
| Time changes | Crossfaded read head (30 ms) to avoid pitch artefacts on division change |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `sync` | bool | on | — |
| `division` | 1/32 … 1/1 (incl. dotted/triplet) | 1/8 | enum |
| `time` | 1–2000 | 350 | ms (free mode) |
| `feedback` | 0–95 | 35 | % |
| `pingpong` | 0–100 | 0 | % |
| `lowCut` | 20–1000 | 80 | Hz |
| `highCut` | 500–20000 | 8000 | Hz |
| `diffusion` | 0–100 | 0 | % |
| `modDepth` | 0–100 | 15 | % |
| `modRate` | 0.05–2 | 0.11 | Hz |

**Destinations:** `time`, `feedback`, `pingpong`, `lowCut`, `highCut`, `mix`.

**Edge cases:** `feedback = 95 %` must decay over ≥ 20 s without self-oscillating past 0 dBFS.
Division change while feedback is high must not click (crossfade both read heads).

---

## 8. Reverb

**Chain:** `in → predelay → diffusion allpasses → FDN8 → damping → width → mix`

| Aspect | Detail |
|--------|--------|
| Core | 8-line feedback delay network, normalised 8×8 Hadamard matrix |
| Line lengths | Prime-ish set scaled by `size`, 8–90 ms, mutually prime to avoid flutter |
| Damping | Per-line one-pole LP, 0–100 % mapped to 200 Hz–18 kHz absorption |
| Decay | 0.2–20 s RT60, computed from `size` + `decay` (feedback gain per line solved from RT60) |
| Diffusion | 4 input allpasses + 4 output allpasses, 0–100 % |
| Modulation | Slow random-walk on line lengths (±0.3 ms) to prevent metallic ringing |
| Presets | `Room` / `Plate` / `Hall` / `FDN` differ in allpass counts, matrix and initial tap pattern |
| Stereo | L/R fed from different FDN taps; `width` 0–200 % |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `algorithm` | FDN / Room / Plate / Hall | Hall | enum |
| `size` | 0–100 | 55 | % |
| `decay` | 0.2–20 | 2.5 | s |
| `predelay` | 0–200 | 20 | ms |
| `damping` | 0–100 | 45 | % |
| `diffusion` | 0–100 | 60 | % |
| `lowCut` | 20–1000 | 100 | Hz |
| `highCut` | 1000–20000 | 12000 | Hz |
| `width` | 0–200 | 100 | % |
| `modulation` | 0–100 | 30 | % |

**Destinations:** `size`, `decay`, `damping`, `diffusion`, `lowCut`, `highCut`, `mix`.

**Edge cases:** `size` and `decay` changes must be smoothed over ≥ 100 ms (recompute feedback gains
per block, never per sample). Reset on `retrigger` is **not** automatic — tails belong to the user.

---

## 9. Resonator

**Chain:** `in → 1–8 tuned bandpass resonators (parallel) → sum → mix`

| Aspect | Detail |
|--------|--------|
| Core | Per-voice TPT bandpass with high Q (20–400), excited by input |
| Tuning | MIDI note 0–127 root, chord/scale expansion, per-voice ratio |
| Decay control | Q mapped from decay time: `Q ≈ π·f·T` clamped to 400 |
| Inharmonicity | Spreads voice frequencies by up to ±15 % |
| Stereo | Voices panned across the image by index |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `root` | 0–127 | 48 (C3) | note |
| `chord` | Single / Fifth / Octave / Power / Minor7 / Major7 / Custom | Fifth | enum |
| `voices` | 1–8 | 4 | — |
| `decay` | 10–2000 | 400 | ms |
| `brightness` | 0–100 | 60 | % (input pre-emphasis into the bank) |
| `inharmonic` | 0–100 | 0 | % |
| `spread` | 0–100 | 50 | % |
| `keytrack` | −100–100 | 100 | % |

**Destinations:** `root` (semitones), `decay`, `brightness`, `inharmonic`, `mix`.

**Edge cases:** high Q + high input level must be bounded — apply soft clip before the bank.
Retuning while ringing must glide (5 ms portamento) rather than click.

---

## 10. Particle (P1)

Granular / particle processor. Algorithm family unverified (Q4); the spec below is the v1
implementation, chosen because it satisfies "granular or particle-based" with predictable cost.

**Chain:** `in → circular buffer → grain scheduler → grain pool (≤ 32) → windowed sum → feedback → mix`

| Aspect | Detail |
|--------|--------|
| Buffer | 2 s stereo ring |
| Grain | Position, length, rate (pitch), pan, envelope phase |
| Window | Hann (default), Tukey (sharp), Expo (percussive) |
| Density | 1–100 grains/s; deterministic Poisson scheduling from a seeded PRNG |
| Spray | Position jitter ±`spray` % of buffer |
| Pitch jitter | ±`pitchJitter` semitones |
| Reverse | Probability a grain plays backwards |
| Feedback | 0–90 %, written back into the buffer with a limiter |
| Cost | Constant: ≤ 32 grains, each 2 reads + 1 mul |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `size` | 5–500 | 80 | ms |
| `density` | 1–100 | 25 | grains/s |
| `pitch` | −24–+24 | 0 | st |
| `spray` | 0–100 | 20 | % |
| `pitchJitter` | 0–100 | 10 | % |
| `reverse` | 0–100 | 0 | % |
| `window` | Hann / Tukey / Expo | Hann | enum |
| `feedback` | 0–90 | 0 | % |

**Destinations:** `size`, `density`, `pitch`, `spray`, `reverse`, `mix`.

**Edge cases:** when `density` changes, existing grains finish (no truncation). Output gain is
normalised by `sqrt(activeGrains)` to keep level stable. Passing silence must produce silence in
< 2 × grain length.

---

## 11. Pitch (P1)

Rhythmic pitch manipulation. Exact original controls unverified (Q3).

**Chain:** `in → dual-read-head shifter → formant tilt (optional) → mix`

| Aspect | Detail |
|--------|--------|
| Method | Two overlapping read heads with Hann crossfade (granular pitch shifter) |
| Window | 40 ms default (10–200 ms), 50 % overlap → constant gain |
| Range | ±24 semitones |
| Smoothing | `pitch` changes ramped over 20 ms to prevent chirps |
| Formant | Simple spectral tilt compensation (not true formant preservation) at 1.0 |
| Latency | 0 (window is centred by reading ahead within the grain) |

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `semitones` | −24–+24 | 0 | st |
| `window` | 10–200 | 40 | ms |
| `formant` | 0–100 | 0 | % |

**Destinations:** `semitones`, `window`, `mix`.

**Edge cases:** ±24 st at 40 ms window is intentionally artefacty (that is the effect). Must not
introduce DC or gain drift over 10 minutes.

---

## 12. Pan

**Chain:** `in → constant-power pan → mix`

| Param ID suffix | Range | Default | Unit |
|-----------------|-------|---------|------|
| `position` | −100–100 | 0 | % |
| `depth` | 0–100 | 100 | % |
| `law` | Linear / ConstantPower | ConstantPower | enum |
| `invert` | bool | off | — |

**Destinations:** `position`, `depth`, `mix`.

**Edge cases:** hard-pan modulation at audio rate must not produce clicks — position is smoothed at
5 ms minimum. Mono output sums to a defined level (no −3 dB surprise).

---

## 13. Module–destination summary

| Module | Destinations (beyond `mix`) |
|--------|------------------------------|
| Volume | depth, floor, panFollow |
| Filter | cutoff, res, drive |
| Distortion | drive, bias, tone, bits |
| Phaser | center, depth, feedback, rate |
| Flanger | delay, depth, feedback, rate |
| Chorus | delay, depth, rate, width |
| Delay | time, feedback, pingpong, lowCut, highCut |
| Reverb | size, decay, damping, diffusion, lowCut, highCut |
| Resonator | root, decay, brightness, inharmonic |
| Particle | size, density, pitch, spray, reverse |
| Pitch | semitones, window |
| Pan | position, depth |

Every module additionally accepts modulation on its own `gain`, `pan` and `mix` through the layer's
common destinations, so a lane can duck a delay's output without touching the Delay module's params.

---

## 14. Layer chain ordering

Layers are processed **in series in slot order** (1 → 8). The spec follows the screenshot's visual
order: left-to-right in the layer rail equals signal order. Users can reorder layers by drag; the
audio order updates immediately and crossfades over 20 ms to avoid clicks.

Recommended default chain for the "Motion" factory preset:

```
1 Volume → 2 Filter → 3 Distortion → 4 Chorus → 5 Phaser → 6 Delay → 7 Reverb → 8 Pan
```

---

## 15. Per-module test obligations

Every module must provide:

1. **Null test** — `mix = 0` output identical to input (bit-exact, ±1 LSB tolerance).
2. **Impulse response** — finite, decaying, no NaN over 10 s.
3. **Stability sweep** — all continuous params swept min→max at 48 kHz and 192 kHz, 10 s each,
   checking for NaN/Inf and output > +12 dBFS.
4. **Modulation zipper test** — a 1 Hz full-range lane on the primary destination produces no
   spectral artefact above −80 dBFS relative to signal (see AT-D07).
5. **Aliasing test** (Distortion only) — as in §3.
