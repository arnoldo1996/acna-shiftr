# ACNA SHIFTR — User Manual

**Motion is a parameter.**
Version 0.4.0 · VST3 + Standalone · Windows x64

---

> **New in 0.4:** the Motion Console interface — horizontal lane deck, lime/aqua palette,
> chamfered console plates, diamond curve nodes, column sequencer and a right-side patch drawer.
> The engine and feature set are unchanged.

## 1. Install

Run `ACNA_SHIFTR_0.4.0_Setup.exe`, or unpack `ACNA_SHIFTR_0.4.0_Windows_x64.zip` for a portable
install.

| What | Where |
|------|-------|
| VST3 plugin | `C:\Program Files\Common Files\VST3\ACNA SHIFTR.vst3` |
| Standalone | `C:\Program Files\ACNA Audio\ACNA SHIFTR\` |
| Start menu shortcuts | ACNA AUDIO → ACNA SHIFTR |

The installer needs administrator rights because the VST3 folder is shared.

If your DAW does not see the plugin, rescan your VST3 folders. If you use a custom VST3
folder, copy `ACNA SHIFTR.vst3` there instead.

---

## 2. First sound

1. Open **ACNA SHIFTR** in a track (effect slot, not an instrument slot).
2. Pick a preset: click the preset name in the top bar to open the library, then double-click one.
3. Play audio through the track.

Every factory preset is built from the same three parts: a curve, a sequence, and one or more
effect layers. Nothing is hidden behind a macro.

---

## 3. The interface

SHIFTR 0.4 uses the **Motion Console** layout:

| Region | What it does |
|--------|--------------|
| **Lane deck** | Eight serial layers across the top. Click a card to edit it; the diamond toggles bypass. |
| **Motion canvas** | The selected step's curve, with diamond nodes, a dotted grid and a live playhead. |
| **Sequence strip** | Column-style steps with level fills and per-step curve previews. |
| **Module inspector** | Two-column parameter strips and the eight-slot modulation matrix. |
| **Sidechain rail** | Source, listen, detector controls, trigger and a segmented meter. |
| **Patch drawer** | A right-side library drawer for search, categories and user patches. |

```
+----------------------------------------------------------------------------+
| TOP BAR   ACNA / SHIFTR   PATCH  < name >     TEMPO  SYNC  OUTPUT  MIX      |
+----------------------------------------------------------------------------+
| LANE DECK   [01 Vol] [02 Filt] [03 Pan] [04] [05] [06] [07] [08]           |
+-----------------------------------------------+----------------------------+
| MOTION CANVAS                                 | MODULE INSPECTOR           |
| chips, dotted grid, gradient curve            | 01 PARAMETERS              |
| diamond nodes, aqua playhead                  | two-column strips          |
|                                               | 02 MODULATION              |
+-----------------------------------------------+ eight slots                |
| SEQUENCE STRIP   column steps 1-32            |                            |
+-----------------------------------------------+----------------------------+
| SIDECHAIN   source  listen  HP/THR/SENS  trigger  detector meter           |
+----------------------------------------------------------------------------+
```

- **Lanes** are processed in serial order left to right. Clicking a card also selects its matching
  modulation lane.
- The **motion canvas** always shows the focused step of the selected lane. The header chips report
  the lane, step, node count and whether the curve is shared or private.
- The **sequence strip** shows the selected lane's steps. Click a column to edit its curve.
- The **module inspector** is scroll-free at the default size; its parameter strips show label,
  value, bar and modulation range together.

## 4. Editing curves

| Action | Result |
|--------|--------|
| Click empty canvas | Add a node |
| Drag a node | Move it |
| Double-click a node | Delete it |
| Right-click a node | Segment type (linear, hold, curve, S-curve, exponential, Bézier, noise) |
| Right-click canvas | Reset shape, make unique, apply to selected steps |
| Scroll | Zoom horizontally |
| Swatch button | Accent + lane colours |

**Segment types** shape the line that *starts* at a node. `Hold` jumps at the next node; `Curve`
uses its tension to bend; `Noise` adds seeded variation.

**Make unique** copies the current curve into a free shape slot and points only this step at it, so
editing it no longer changes other steps.

---

## 5. Sequencing

| Action | Result |
|--------|--------|
| Click a step | Select it (single) |
| Shift+click | Select a range |
| Ctrl/Cmd+click | Add or remove a step |
| Drag vertically | Set the level of **all selected steps** |
| Right-click | Enable, level, probability, ratchet, shape, copy/paste, clear |

**Collective editing:** select several steps, then edit the curve — the selection forks to a private
curve that only those steps share, so one gesture reshapes the whole selection.

**Individual editing:** editing a single step automatically gives that step its own copy of the
curve. Other steps are never affected, even if they started on the same shape. The header shows
`PRIVATE` or `SHARED` so you always know which curve you are touching.

**Probability** decides, per step, whether it fires. **Ratchet** divides a step into 2–8 sub-hits.
**Swing** delays every second step (0 % straight, 100 % triplet feel).

---

## 6. Layers and modules

Each of the 8 layers holds one module. Pick it from the menu in the module panel.

| Module | Good for |
|--------|----------|
| Volume | Ducking, gating, tremolo |
| Filter | Rhythmic sweeps, keytracked movement |
| Distortion | Saturation, crush, fold |
| Phaser / Flanger / Chorus | Movement and width |
| Delay / Reverb | Space, dub throws, blooms |
| Resonator | Tuned, bell-like emphasis |
| Particle | Granular texture and glitch |
| Pitch | Rhythmic transposition |
| Pan | Stereo placement |

`Mix` blends the processed signal with the layer's input. At 0 % the layer is a bit-exact bypass.

---

## 7. Modulation matrix

Each layer has 8 slots. A slot routes a **source** to a **destination**:

- Sources: lanes 1–8, sidechain (broadband/low/mid/high), velocity, mod wheel, macros 1–4.
- Destination: any parameter of the current module.
- Depth: bipolar, automatable, and shown live on the parameter strip as an aqua range line.

The default patch routes lane 1 → volume depth, lane 2 → filter cutoff, lane 3 → pan.

---

## 8. Sidechain

- **Source**: `External` uses the plugin's sidechain input; `Self` analyses the main input.
- **HP / bands**: filter and split the detector so only the part of the signal you care about
  triggers movement.
- **Trigger**: Peak, Transient, Gate or Follow.
- **Sensitivity / Threshold**: sensitivity changes how loud the detector hears the source;
  threshold decides what counts as an event.
- **Listen**: monitors the filtered sidechain. Never saved as on.

Lanes set to `Sidechain` retrigger on detected events, sample-accurately.

---

## 9. Presets

- **Factory**: 18 patches across 8 categories.
- **User**: saved as `.shiftr` in `Documents\ACNA Audio\SHIFTR\Presets`.
- **Library**: click the preset name; search, filter by category, double-click to load.
- **Save**: type a name in the library footer and press SAVE.
- **Delete**: select a user preset and press DELETE.

Presets store the entire processing state, including curves, steps, routing and the colour palette.

---

## 10. Shortcuts

| Shortcut | Action |
|----------|--------|
| Ctrl/Cmd+Z | Undo |
| Ctrl/Cmd+Shift+Z | Redo |
| Esc | Close the preset library |
| Shift+click / Ctrl+click | Multi-select steps |

---

## 11. Troubleshooting

| Problem | Fix |
|---------|-----|
| DAW does not list SHIFTR | Rescan VST3s; check `C:\Program Files\Common Files\VST3` |
| No movement | Check the lane is on, the step level is above 0, and the mod slot is enabled with depth |
| Nothing audible | Layer mix, layer enabled, master mix and output gain |
| Sidechain does nothing | Select `External` and route a source in your host, or use `Self` |
| Clicks when switching presets | Expected on extreme parameter jumps; reduce master mix during the switch |

---

## 12. Uninstall

Windows Settings → Apps → **ACNA SHIFTR** → Uninstall, or the Start menu shortcut. This removes the
VST3, the standalone and the shortcuts. User presets in `Documents\ACNA Audio\SHIFTR` are kept.
