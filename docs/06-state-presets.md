# 06 — State & Presets

Presets are a first-class feature, not a serialisation afterthought. SHIFTR ships 18 authored
factory patches and is designed around three tiers, with navigation as a priority.

## 1. Three tiers

| Tier | Scope | Extension | Contains |
|------|-------|-----------|----------|
| **Plugin preset** | Whole plugin | `.shiftr` | Everything: lanes, shapes, layers, routing, sidechain, globals |
| **Shape preset** | One curve | `.shpshape` | A single shape's nodes, segment types, tension, name |
| **FX preset** | One module instance | `.shpfx` | Module type + its 80 parameters + that layer's mod slot depths |

Shape and FX presets are *library assets*: they can be applied without loading a whole plugin state.
Applying a shape preset overwrites the currently selected shape bank slot (with undo).

## 2. State schema

State is a `juce::ValueTree` serialised as **XML** (`.shiftr` is XML: human-readable and diffable).
Binary blobs (none at 1.0) would be base64.

```json
{
  "format": "acna.shiftr",
  "version": 1,
  "meta": { "name": "Night Drive", "author": "ACNA", "category": "Classic", "created": "2026-11-20T10:00:00Z" },
  "global": { "mix": 100, "output": 0, "tempoSource": "host", "bpm": 120, "quality": "normal" },
  "sidechain": { "source": "external", "hpFreq": 20, "hpSlope": 24, "trigger": "peak", "threshold": -30 },
  "lanes": [
    {
      "index": 1,
      "enabled": true,
      "steps": 16,
      "grid": "1/16",
      "rate": 1.0,
      "swing": 0,
      "direction": "fwd",
      "retrigger": "transport",
      "smoothMs": 5,
      "polarity": "uni",
      "phase": 0,
      "stepsData": [
        { "shape": 0, "on": true, "level": 1.0, "prob": 100, "ratchet": 1, "nudge": 0 }
      ]
    }
  ],
  "shapes": [
    {
      "index": 0,
      "name": "Ramp",
      "bipolar": false,
      "nodes": [
        { "x": 0.0, "y": 0.0, "type": "linear", "tension": 0.0 },
        { "x": 1.0, "y": 1.0, "type": "linear", "tension": 0.0 }
      ]
    }
  ],
  "layers": [
    {
      "index": 1,
      "type": "filter",
      "enabled": true,
      "mix": 100,
      "gain": 0,
      "pan": 0,
      "width": 100,
      "params": { "flt_type": 0, "flt_cutoff": 1000, "flt_res": 20 },
      "modSlots": [
        { "i": 1, "source": "lane1", "dest": "cutoff", "depth": 0.75, "offset": 0, "curve": "linear", "smoothMs": 5, "enabled": true }
      ]
    }
  ],
  "ui": { "editorMode": "shape", "selectedLayer": 1, "zoom": 1.0, "scroll": 0, "snapX": "1/16", "snapY": 0.1 }
}
```

### 2.1 Rules

- Unknown keys are **preserved on load** (forward compatibility with newer minor versions).
- Missing keys take documented defaults and log a warning; a missing *required* key fails the load
  and leaves the current state untouched (never half-apply a preset).
- Numeric IDs are stable; strings are used only for enums so that a human can read the file.
- Arrays are sparse-tolerant: a preset with only lane 3 enabled may omit lanes 1–2.

## 3. Versioning and migration

```cpp
struct Migration { int from, to; std::function<void(ValueTree&)> apply; };
```

- `version` is a single integer, bumped on any schema change.
- Migrations run in sequence `v → v+1 → … → current` on load.
- Every migration has a unit test with a checked-in fixture of the old format.
- Writing always emits the current version.
- A future-version file loads read-only: the user is told, and saving is blocked (no silent
  downgrade corruption).

## 4. Factory presets

| Aspect | Spec |
|--------|------|
| Count | ≥ 120 at 1.0 |
| Storage | Embedded `BinaryData`, JSON, compressed at build time |
| Categories | FX, Classic, Chaotic, Light, Creative, Filter, House Hats, The Nightmare, Light Sizzle, Labs, Shuffler |
| Index | Precomputed at build into `factory_index.json` (name, category, tags, hash) |
| Loading | Must complete in < 10 ms (measure: decode + apply, no disk read) |
| Audition | Hovering a preset optionally previews (1.1); clicking loads |

Category semantics:

| Category | Intent |
|----------|--------|
| Classic | Immediately usable rhythmic movement |
| FX | Signature, extreme, sound-design oriented |
| Filter | Filter-forward |
| Creative / Labs | Experimental, unusual routing |
| Chaotic | High-probability randomness, glitch |
| Light | Subtle, mix-ready |
| House Hats | Rhythmic gating tuned for hat buses |
| Shuffler | Swing/polyrhythm showcases |

## 5. Preset browser UX

```
┌ PRESETS ────────────────────────────────────────┐
│ [search…]                    [▾ Category]  [★]  │
│ ───────────────────────────────────────────────  │
│ ★ Favourites                                     │
│   Glass Motion            Classic                │
│   Hatch Swing             House Hats             │
│ ▸ Classic                                        │
│   Night Drive             Classic      ← loaded  │
│   Slow Bloom              Light                  │
│ ▸ User                                           │
│   My Riser 01             User                   │
│ ───────────────────────────────────────────────  │
│ [New] [Open] [Save] [Save As] [Save as Default]   │
│ [Import Shape…] [Import FX…]                      │
└──────────────────────────────────────────────────┘
```

Requirements:

- Search matches name, category and tags, case-insensitive.
- Favourites persist in the user config dir, not in plugin state.
- Arrow-key navigation + Enter to load; Esc closes.
- Loading a preset is undoable (one undo step).
- "Save as Default" writes `~/.config/ACNA/SHIFTR/default.shiftr` (platform-appropriate), used when
  the plugin is instantiated with no host state.

## 6. File locations

| OS | Path |
|----|------|
| Windows | `%APPDATA%\ACNA\SHIFTR\` |
| macOS | `~/Library/Application Support/ACNA/SHIFTR/` |

```
SHIFTR/
  Presets/            user plugin presets (.shiftr), mirrored folder structure
  Shapes/             .shpshape
  FX/                 .shpfx
  Favourites.json
  default.shiftr
  logs/               crash + validation logs (opt-in only)
```

User preset saving is **atomic**: write to `name.shiftr.tmp`, fsync, rename. Never truncate an
existing preset before the new file is complete.

## 7. Shape presets

- Saved from the shape editor's context menu: *Save Shape…*.
- Store: name, nodes, segment types, tension, bipolar flag, plus optional tags.
- Import validates: 2–64 nodes, strictly increasing `x`, `0 ≤ x,y ≤ 1`. Invalid files are rejected
  with a specific message, never partially applied.
- A shape preset applied to a slot used by multiple steps updates all users (they share the slot).
- Shape presets are also exposed in the shape editor's dropdown, so drawing can start from a template
  (Ramp, S-Curve, Stutter, Exponential Decay, Gate, Triplet Bounce, Randomised).

## 8. FX presets

- Saved per layer from the module panel header: *Save FX Preset…*.
- Store: module type, all 80 module params, plus the 8 mod-slot **depths** and destinations for that
  layer (so a "Filter Sweep" preset recalls its routing too).
- Applying an FX preset of a different module type to a layer changes that layer's type, with a
  20 ms crossfade and one undo step.
- FX presets are type-tagged: a Filter preset only appears in the Filter layer's list.

## 9. Undo

| Property | Spec |
|----------|------|
| Model | Full-state snapshots (JSON tree copy), not command inversion |
| Depth | 100 steps |
| Granularity | Drag gestures coalesce into one step (from mouse-down to mouse-up) |
| Scope | Shape edits, step edits, routing, parameter changes, preset loads, layer reorder |
| Excluded | Sidechain listen toggle, UI zoom/scroll, meters |
| Shortcut | Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z (redo) |

Snapshot memory: a full state is ~120 KB JSON; 100 snapshots ≈ 12 MB worst case. Acceptable; a
compact binary snapshot is a 1.1 optimisation if profiling shows UI lag.

## 10. Session recall

| Requirement | Detail |
|-------------|--------|
| `getStateInformation` | Serialise current state; must be < 2 ms |
| `setStateInformation` | Parse + apply; must be < 20 ms for a full 8-layer state |
| Host state vs preset | Identical schema; presets are just named state files |
| Version mismatch | Migrate, or refuse read-only (never crash) |
| Corruption | Validate before apply; on failure keep current state and report once |
| Unloaded plugin | State must round-trip byte-identically through save→load→save (modulo key ordering, which is normalised) |

## 11. Default preset

- "Save as Default" stores the current state as the instantiation default.
- On instantiation: host state > default.shiftr > built-in init state.
- "Reset to Default" in the preset menu; undoable.
- A "Clear Default" command exists (discoverable in the same menu) — otherwise users are trapped by
  a default they no longer want.

## 12. Test obligations

- **Round trip:** every factory preset saves and reloads to an identical audio render (sample-exact,
  same seed).
- **Migration:** each historical fixture loads and renders without error.
- **Atomic save:** simulated write failure leaves the previous preset intact.
- **Concurrency:** saving a preset while audio runs causes no dropouts (render test with a
  1-second save storm).
- **Default preset:** a fresh instance in a host with no state reflects `default.shiftr`.
