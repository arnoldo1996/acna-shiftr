# 04 — Sidechain Engine

The sidechain is an **analysis** path only. It never reaches the main output. Its job is to produce
(a) envelope signals for the mod matrix and (b) trigger events for lane retriggering.

## 1. Input

| Property | Spec |
|----------|------|
| Bus | VST3 aux input, stereo, optional (`kAux`) |
| Fallback | If absent/unconnected: analyzer is fed the **main input** (self-trigger mode) |
| Channel count | Mono sidechain is duplicated to stereo; stereo is analysed as `max(|L|,|R|)` after per-band filtering |
| Latency | 0 (no lookahead at 1.0; see §7) |

The fallback is explicit, user-visible ("Sidechain: External / Self"), and defaults to External with
an automatic switch to Self when no aux channels are supplied. It must never silently change the
main-path sound — only the modulation it produces.

## 2. Analysis chain

```
aux in ─▶ input gain ─▶ DC block ─▶ HP filter ─▶ 3-band split ─▶ per-band envelope ─▶ trigger detect
                                        │              │                 │
                                        └── broadband ─┴─── envelopes ───┴──▶ matrix sources 8..11
```

| Stage | Detail |
|-------|--------|
| Input gain | −24…+24 dB, so quiet sources can reach the detector |
| DC block | 10 Hz one-pole |
| HP filter | 20–500 Hz, 12/24/48 dB, TPT SVF (reuses the Filter module's core) |
| Band split | Linkwitz-Riley 4th-order at 200 Hz and 3 kHz, giving low / mid / high |
| Envelope | Peak detector with independent attack/release, per band and broadband |
| Detection | Peak, transient, gate, or follower (§5) |

## 3. Envelope follower

Peak detector with a one-pole release and linear attack:

```
env = |x| > env ? env + (|x| - env)·attackCoef : env·releaseCoef
attackCoef  = 1 - exp(-1/(fa·attackMs·0.001))
releaseCoef = exp(-1/(fs·releaseMs·0.001))
```

| Param | Range | Default |
|-------|-------|---------|
| attack | 0.1–100 ms | 1 ms |
| release | 1–2000 ms | 120 ms |
| band enable (low/mid/high) | bool | off |
| band gain | −24…+24 dB | 0 |

Envelopes are normalised: `envNorm = clamp(env · gain / ceiling, 0, 1)`, where `ceiling` is derived
from the sensitivity control so that a −6 dBFS source peaks near 0.9 at default sensitivity.

## 4. Sensitivity and threshold

| Param | Range | Default | Behaviour |
|-------|-------|---------|-----------|
| sensitivity | −24…+24 dB | 0 dB | Scales the detector's input; higher = more responsive |
| threshold | −60…0 dBFS | −30 dBFS | Detection threshold for peak/transient/gate modes |
| band select | Low / Mid / High / Broadband | Broadband | Which envelope the trigger and matrix source use |

Sensitivity and threshold are deliberately separate: sensitivity changes *how loud the detector hears*
the source; threshold changes *what counts as an event*. This matches the "sensitivity" control the
screenshots expose without collapsing the two concepts.

## 5. Trigger / detection modes

| Mode | Definition | Status |
|------|------------|--------|
| Peak | Rising edge past `threshold` arms; fires when the envelope exceeds the threshold again after falling below `threshold − hysteresis` | VIS (verified on screen) |
| Transient | Fires on spectral-flux onset: fast envelope − slow envelope > threshold, with a 30 ms refractory period | INF (provisional) |
| Gate | Output is 1 while the envelope is above threshold, 0 otherwise | INF (provisional) |
| Follow | No discrete events; the envelope is used continuously as a modulation source | INF (provisional) |

Q2 (unverified full trigger list) is confined to this table — adding a mode is a local change.

Common trigger behaviour:

- Hysteresis: 3 dB (configurable −6…0 dB), prevents double-triggering.
- Refractory period: 20–500 ms (default 40 ms), prevents retrigger chatter on sustained bass.
- Every fire emits a sample-accurate trigger event consumed by lanes in retrigger mode `Sidechain`.

## 6. Matrix integration

| Source ID | Signal |
|-----------|--------|
| 8 | Broadband envelope (post HP, pre band split) |
| 9 | Low band envelope (< 200 Hz) |
| 10 | Mid band envelope (200 Hz – 3 kHz) |
| 11 | High band envelope (> 3 kHz) |

These are available to **any** layer's mod slots, not just Volume. That is the difference between a
ducking plugin and SHIFTR: a kick can drive filter cutoff, reverb size and pan simultaneously, each
with its own depth and polarity.

## 7. Latency and lookahead

1.0 ships with **no lookahead**: the trigger is detected on the current sample, so a modulation
response can only be as fast as the attack. Reported latency stays 0.

Optional 1.1 feature: 0–10 ms lookahead with matching reported latency and PDC compensation. If
added, it becomes a session-visible parameter and the host must be notified via
`setLatencySamples`.

## 8. Listen / monitor

A "Listen" toggle routes the **filtered, gained sidechain signal** to the main output in place of the
wet signal, at −12 dB, for setup. Requirements:

- Only active while held or latched; always restored on click-off.
- Bypasses the layer chain entirely (no effects, no master mix).
- Cannot be saved in a preset as active (state stores it as off).
- UI shows a persistent "SC LISTEN" badge while engaged.

## 9. UI strip layout

```
┌ SIDECHAIN ──────────────────────────────────────────────┐
│ Source: [External ▾]   Listen [○]   Sensitivity [-24..+24] │
│ HP:  [20 Hz ─────●────] [12|24|48 ▾]   Band: [Broad ▾]    │
│ LOW  [●] [-24..+24]   MID [○]   HIGH [○]                  │
│ Trigger: [Peak ▾]  Thr [-60..0]  Hyst [3 dB]  Refr [40 ms]│
│ ┌ level meter ────────────────────────────────────────┐   │
│ │ ██████████░░░░░░░  -18.2 dBFS                       │   │
│ └─────────────────────────────────────────────────────┘   │
└──────────────────────────────────────────────────────────┘
```

## 10. Performance

| Operation | Cost |
|-----------|------|
| HP + band split | ~14 biquad ops/sample, stereo |
| 4 envelope followers | 4 abs + 4 compare/mul per sample |
| Trigger detection | ~10 ops/sample |
| Total | < 0.4 % CPU at 48 kHz on the reference machine |

All state is fixed-size; the analyzer allocates nothing after `prepare`.

## 11. Test obligations

- **Absence test:** with no aux bus connected, main-path output is identical to the External case
  with a silent sidechain.
- **Trigger accuracy:** a 1 kHz burst at 0 dBFS triggers within ±1 sample of threshold crossing.
- **Hysteresis test:** a signal oscillating ±1 dB around threshold produces exactly one trigger.
- **Band isolation:** a 60 Hz sine drives source 9 only (source 10/11 < −40 dBc).
- **Listen safety:** engaging Listen never alters stored state.
