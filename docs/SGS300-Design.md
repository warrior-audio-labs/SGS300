# SGS 300 Design — Wavetable Complex Oscillator

Build-ready design for the wavetable voice, based on the Model 259e specification in the workspace guidelines (`Buchla Voices Design Spec.md`, Model 259e section) plus the owner decisions locked during co-design on 2026-12-11, including the owner's additions of a PPG-style wavetable set, a Modern wavetable set, and modulatable table selectors. Items labelled **clone decision** are deliberate inventions where the hardware sources are silent; implement as written.

## 1. Identity and packaging

- Module spoken name: **SGS 300**. Description field subtitle: "Wavetable Complex Oscillator — dual wavetable principal oscillator with modulation oscillator, in the Buchla 259e manner."
- Plugin slug: `SGS300`. Brand: Warrior Audio Labs. Test build file: `SGS300-mac-arm64.vcvplugin`.
- Package lives in `SGS Buchla-style Modules/SGS300/`. Monophonic voices; polyphonic cables use channel 1 only.

## 2. Panel

- Size: **28HP wide (420 px) × standard Rack height (380 px)**.
- Layout: two halves as SGS 301. Left half (x 0–210): Principal oscillator, then Timbre tables (selectors, Morph, Warp, Memory Skew). Right half (x 210–420): Modulation oscillator, then Internal Modulation and Sync. Outputs along the bottom.
- Grid: within each half, three columns at local x = 35, 105, 175 (right half adds 210) and six rows at y = 48, 100, 152, 204, 256, 308. Assign widgets row-major in tab order within each half:
  - Left half (18 widgets): Principal Frequency, Principal Fine Tune, Principal Pitch CV Input, Principal Audio FM Input, Principal Audio FM Amount, Principal Pitch CV Attenuverter, Green Table selector, Red Table selector, Green Table CV Input, Red Table CV Input, Morph Amount, Morph CV Input, Morph CV Attenuverter, Warp Amount, Warp CV Input, Warp CV Attenuverter, Memory Skew Green, Memory Skew Red.
  - Right half (16 widgets): Modulation Frequency, Modulation Fine Tune, Modulation Range, Modulation Waveshape, Modulation Pitch CV Input, Modulation Audio FM Input, Modulation Audio FM Amount, Modulation Pitch CV Attenuverter, Mod Pitch, Mod Warp, Mod Morph, Mod Index Amount, Mod Index CV Input, Mod Index CV Attenuverter, Sync Mode, Sync Trigger Input. (Two grid slots empty.)
- Outputs: Principal Output at (105, 352), Modulation Oscillator Output at (315, 352).
- Screws: standard four corners. SVG (`res/SGS300.svg`, 420×380): title "SGS 300", subtitle "Wavetable Complex Oscillator", section labels (Principal, Timbre Tables, Modulation, Internal Mod / Sync, Outputs) and small control labels including Green/Red selector labels. All text inside the panel; artwork secondary.
- Widget creation order is the §4 tab order, independent of grid coordinates.

## 3. Architecture summary

Principal oscillator: sine core at 27 Hz–7040 Hz base range, pitch CV (1 V/octave) and audio FM as SGS 301. The principal sine does not pass directly as the output in normal use: it drives two wavetable lookups (Green and Red) at the Warp drive level, and Morph crossfades the two lookups to the Principal Output. The modulation oscillator is a discrete-shape oscillator (Sawtooth/Square/Triangle) with Low/High/Track ranges and its own output. Internal modulation destinations are Pitch, Warp, and Morph. Memory Skew reassigns Audio FM controls to table scan when a Buchla memory bank is selected (§9).

## 4. Tab order (creation order, exact)

Principal: Frequency, Fine Tune, Pitch CV Input, Audio FM Input, Audio FM Amount, Pitch CV Attenuverter.
Timbre tables: Green Table selector, Red Table selector, Green Table CV Input, Red Table CV Input, Morph Amount, Morph CV Input, Morph CV Attenuverter, Warp Amount, Warp CV Input, Warp CV Attenuverter, Memory Skew Green, Memory Skew Red.
Modulation oscillator: Frequency, Fine Tune, Range, Waveshape, Pitch CV Input, Audio FM Input, Audio FM Amount, Pitch CV Attenuverter.
Internal/Sync: Mod Pitch, Mod Warp, Mod Morph, Mod Index Amount, Mod Index CV Input, Mod Index CV Attenuverter, Sync Mode, Sync Trigger Input.
Outputs: Principal Output, Modulation Oscillator Output.

Totals: **24 parameters, 10 inputs, 2 outputs** (36 tab stops).

## 5. Parameters (IDs are build contract)

IDs follow tab order among parameters only:

- Principal: Frequency 0, Fine Tune 1, Audio FM Amount 2, Pitch CV Attenuverter 3.
- Timbre: Green Table 4, Red Table 5, Morph Amount 6, Morph CV Attenuverter 7, Warp Amount 8, Warp CV Attenuverter 9, Memory Skew Green 10, Memory Skew Red 11.
- Modulation: Frequency 12, Fine Tune 13, Range 14, Waveshape 15, Audio FM Amount 16, Pitch CV Attenuverter 17.
- Internal/Sync: Mod Pitch 18, Mod Warp 19, Mod Morph 20, Mod Index Amount 21, Mod Index CV Attenuverter 22, Sync Mode 23.
- `PARAMS_LEN = 24`.

| Parameter | Widget | Range | Default | Randomize |
|---|---|---|---|---|
| Principal frequency | RoundBlackKnob, log normalised→27–7040 Hz | §7 quantity | 110 Hz (A2) | On |
| Principal fine tune | RoundBlackKnob | −100…+100 cents | 0 | On |
| Principal audio FM amount | RoundBlackKnob | −1…+1 | 0 | On (display switches to Green scan in Memory Skew, §9) |
| Principal pitch CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Green / Red table selector | RoundBlackSnapKnob, 24 positions | §6 labels | 0 Buchla table 1 | On |
| Morph amount | RoundBlackKnob | −1…+1 bipolar | 0 | On |
| Morph CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Warp amount | RoundBlackKnob | 0…1 | 0.5 (50%) | On |
| Warp CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Memory Skew Green / Red | CKSS switches | 0 Off, 1 On | 0 (indicator, §9) | **Off** |
| Modulation frequency | RoundBlackKnob, normalised 0–1 | §7 range-dependent | 0.5 centre | On |
| Modulation fine tune | RoundBlackKnob | −100…+100 cents | 0 | On |
| Modulation range | CKSS switch | 0 Low, 1 High, 2 Track | 0 Low | **Off** |
| Modulation waveshape | CKSS switch | 0 Sawtooth, 1 Square, 2 Triangle | 2 Triangle | **Off** |
| Modulation audio FM amount | RoundBlackKnob | −1…+1 | 0 | On (display switches to Red scan in Memory Skew, §9) |
| Modulation pitch CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Mod pitch / warp / morph | CKSS switches | 0 Off, 1 On | 0 Off | **Off** |
| Mod index amount | RoundBlackKnob | 0…1 | 0 | On |
| Mod index CV attenuverter | RoundBlackKnob | −1…+1 | +1 | On |
| Sync mode | CKSS switch | 0 Off, 1 Soft, 2 Hard | 0 Off | **Off** |

Names (exact pattern): "Principal frequency", "Principal fine tune", "Principal audio FM amount", "Principal pitch CV attenuverter", "Green table selector", "Red table selector", "Morph amount", "Morph CV attenuverter", "Warp amount", "Warp CV attenuverter", "Memory Skew Green", "Memory Skew Red", "Modulation frequency", "Modulation fine tune", "Modulation range", "Modulation waveshape", "Modulation audio FM amount", "Modulation pitch CV attenuverter", "Mod pitch", "Mod warp", "Mod morph", "Mod index amount", "Mod index CV attenuverter", "Sync mode".

## 6. Wavetable sets (locked: three flavours × 8, generated in code)

Each colour selector has **24 positions** in this order, spoken by the switch labels:

- Indices 0–4: Buchla table 1–5.
- Indices 5–7: Buchla memory A, B, C.
- Indices 8–15: PPG table 1–8.
- Indices 16–23: Modern table 1–8.

All tables are 2048-sample single-cycle arrays generated deterministically at first use (no external files, no copied hardware or PPG data — **clone decision**). Peak normalised to 0.89.

- **Buchla 1–5:** additive sine series, harmonics 1–32, amplitude `n^(−p)` with p = 2.2, 1.6, 1.2, 0.9, 0.65 for tables 1–5, all sine phases.
- **Buchla Memory A/B/C:** deterministic pseudo-random data (xorshift32, seeds fixed per bank in code) smoothed by a one-pole whose width differs per bank, with deterministic silent blocks (bank A ≈20%, B ≈12%, C ≈28% of the table zeroed in fixed positions), then normalised. Fixed seeds make presets reproducible, unlike volatile hardware memory.
- **PPG 1–8:** additive formant tables. Centre harmonics [1, 2, 3, 4, 6, 8, 12, 16]; amplitude of harmonic n is a Gaussian in log-frequency around the centre (σ = 0.7 octave) plus a 0.25 fundamental floor, harmonics 1–64, sine phases. Each table emphasises a different formant region in the bright PPG manner.
- **Modern 1–8:** eight deterministic recipes — (1) evolving harmonic decay `n^−0.8` with phase rotation `0.7n` rad; (2) high formant Gaussian centred at harmonic 24; (3) smoothed pulse train, width 0.18; (4) seeded noise-cluster, harmonics 8–32 only; (5) metallic bright `n^−0.5` with seeded phases; (6) soft analog `n^−2` with slight even harmonics; (7) sine through frozen tanh drive ×3; (8) quadratic phase dispersion `0.15n²` rad. Exact recipe constants live in `src/WavetableBank.hpp` comments.

**Table CV inputs (locked addition):** Green Table CV and Red Table CV inputs, no attenuverters. Sanitised voltage clamped 0–10 V divides into 24 equal zones (`index = clamp(floor(v/10 × 24), 0, 23)`); while patched, the effective selector index overrides the knob. No debounce in v1 (consistent with other stepped CV selectors in this project). Selector quantity displays the effective table label from a per-sample snapshot while CV is patched (§7).

## 7. Pitch, displays, and effective values

Identical pitch architecture to SGS 301 (§7 there), with these SGS 300 specifics:

- Principal display quantity: nearest note + cents deviation + Hz from the base+fine+pitch-CV snapshot (audio FM/internal mod excluded), default A2 110 Hz. Fine tune −100…+100 cents.
- Table selector quantities (custom class): display string is the effective table label — snapshot index while Table CV is patched, knob index otherwise. `getDisplayValue()` returns the effective index. `setDisplayValue(index)` sets the base knob.
- Audio FM amount quantities (principal and modulation): display percent normally; while the corresponding colour's effective table is a Buchla memory bank, display "Table scan N%" from the §9 snapshot instead. The parameter name does not change.
- Modulation frequency/ranges/shapes/displays are exactly as SGS 301 §7 except Waveshape is the discrete switch of §5. Track offset is `(v − 0.5) × 48` semitones + fine cents, tracking the principal base+fine+pitch-CV snapshot frequency. Defaults: Range Low, Waveshape Triangle, frequency knob centred (Low ≈4 Hz, High ≈436 Hz, Track 0).

## 8. Lookup, Morph, and Warp (locked models)

Per sample, after advancing the principal phase `p` and computing `sine = sin(2πp)`:

- **Warp drive:** `drive = clamp(warpAmount + warpAtten × clamp(warpCv/10,−1,1) + (modWarpOn ? index × modNorm : 0), 0, 1.5)`. Default amount 0.5, attenuverter +1.
- **Lookup position:** `pos = clamp((sine × drive + 1) / 2, 0, 1)`, sample index `pos × 2047` with linear interpolation and wrap at the table end (index 2048 wraps to 0) for non-memory tables. Both colours use the same position.
- **Morph:** `m = clamp(morphAmount + morphAtten × clamp(morphCv/10,−1,1) + (modMorphOn ? index × modNorm : 0), −1, 1)`. Green weight `(1 − m)/2`, Red weight `(1 + m)/2`. Default morph 0 = equal blend.
- **Principal output** = `greenSample × greenWeight + redSample × redWeight`, scaled to ±5 V nominal (×5), clamped to ±10 V safety. (Table samples are peak-normalised to 0.89, so a single table at morph extreme peaks near ±4.45 V; this headroom is deliberate so Warp folder-style overdrive in later patches does not hard-clip internally.) **Clone decision:** if listening tests judge this too quiet, the single documented adjustment point is the output scale constant in `SGS300.cpp`, changed deliberately and recorded — not a hidden normaliser.

## 9. Memory Skew (locked mapping)

- Effective Green table is Buchla memory (indices 5–7) ⇒ **Principal Audio FM Amount** becomes Green Table Scan: knob −1…+1 maps to scan position 0…1; a patched Principal Audio FM input adds `clamp(audio/10,−1,1) × 0.5` to scan position instead of pitch FM, clamped 0…1. Memory lookup uses a 256-sample window: start index `scan × (2048 − 256)`, position within the window from §8 `pos`, clamped inside the table (no wraparound).
- Effective Red table is Buchla memory ⇒ **Modulation Audio FM Amount** becomes Red Table Scan identically, using the Modulation Audio FM input.
- Selecting any non-memory table (including PPG/Modern) restores that knob's normal FM amount function; knob position is retained, only its meaning/display changes (§7).
- **Memory Skew Green/Red switches are indicator parameters** (locked): the module sets them every sample from the effective selector state (On iff that colour is a memory bank, considering Table CV override). Randomize is disabled for them. They exist so VoiceOver speaks the scan-mode state by name; user toggles are overwritten next sample by design and the manual text must say so.

## 10. Modulation oscillator, internal routing, and sync

- **Shapes (discrete):** Sawtooth `2p − 1`; Square `p < 0.5 ? +1 : −1`; Triangle `p < 0.5 ? 4p − 1 : 3 − 4p`. All bipolar ±1; audio output ±5 V.
- **Index:** `index = clamp(indexAmount + indexAtten × clamp(indexCv/10,−1,1), 0, 1)`, default 0, attenuverter +1.
- **Destinations (locked):** Mod Pitch adds `index × modNorm × 12` semitones; Mod Warp adds `index × modNorm` to warp drive (§8); Mod Morph adds `index × modNorm` to morph (§8). Combinable freely.
- **Audio FM** (both oscillators): `amount × clamp(audio/10,−1,1) × 24` semitones, amount default 0 — except when Memory Skew reassigns the amount knob/input (§9).
- **Pitch CV:** `atten × cv × 12` semitones, attenuverter default +1 (unity 1 V/octave).
- **Sync:** identical definitions to SGS 301 §10 (Hard resets modulation phase on principal wraps and Sync Trigger edges; Soft phase-locks with the 20 ms pull; Off free). Default Off.
- Process order per sample mirrors SGS 301: modulation pitch/sync/phase first (Track uses the previous sample's principal snapshot), then principal phase, then lookup/morph/warp.

## 11. Defaults, reset, randomize

- New module: Principal A2 110 Hz, fine tunes 0, pitch attenuverters +100%, audio FM amounts 0, Green/Red = Buchla table 1, Morph 0, Warp 50%, Morph/Warp attenuverters +100%, Modulation Low/Triangle/centred, all internal switches Off, Index 0, Sync Off, Memory Skew indicators Off.
- `onReset`: Rack restores parameter defaults; module resets both phases to 0 and clears edge/sync histories and snapshots. Memory Skew indicators follow the restored selectors next sample.
- Randomize: continuous knobs **and both table selectors** randomize (all 24 choices); Range, Waveshape, Mod Pitch/Warp/Morph, Sync Mode, and Memory Skew indicators do not (`randomizeEnabled=false`).
- No stored JSON state beyond parameters; wavetables are regenerated deterministically from code, so no preset can drift.

## 12. Factory presets (five, locked set)

Files in `presets/SGS300/*.vcvpreset`. Common: Principal A2 110 Hz, fine tunes 0, pitch/morph/warp/index attenuverters +100%, audio FM amounts 0, Sync Off unless stated. Selector indices per §6.

| Preset | Green | Red | Morph/Warp | Modulation routing |
|---|---|---|---|---|
| Classic Buchla Morph | Buchla 3 (idx 2) | Buchla 5 (idx 4) | Morph 0%, Warp 50% | Low Triangle ≈4 Hz, Mod Morph On, Index 50% |
| Memory Chaos | Buchla memory A (idx 5) | Buchla 2 (idx 1) | Morph −20%, Warp 70% | Low Triangle 2 Hz, Mod Warp + Mod Morph On, Index 60% |
| PPG Sweep | PPG 1 (idx 8) | PPG 8 (idx 15) | Morph 0%, Warp 60% | Low Triangle 1 Hz, Mod Morph On, Index 80% |
| Modern Metallic | Modern 5 (idx 20) | Modern 2 (idx 17) | Morph 0%, Warp 80% | Track 0, Triangle, Mod Pitch On, Index 60%, Sync Hard |
| Slow Drift | Modern 1 (idx 16) | PPG 3 (idx 10) | Morph 0%, Warp 40% | Low Triangle 1 Hz, Mod Morph + Mod Warp On, Index 35% |

Memory Skew switch values in preset files are set 0; the module overwrites indicators from the effective selectors on load (§9).

## 13. Package file structure (build contract)

```
SGS300/
  Makefile
  plugin.json               (slug SGS300, name "SGS 300", brand Warrior Audio Labs, version 2.0.0, GPL-3.0-or-later)
  src/plugin.cpp
  src/SGS300.cpp            (module + widget per §§2–10)
  src/WavetableBank.hpp     (Rack-free deterministic generation of all 24 tables + lookup helpers)
  res/SGS300.svg            (420×380 panel per §2)
  presets/SGS300/*.vcvpreset (five files per §12)
```

Build/package/install only on owner go-ahead, per `docs/Build-Checklist.md` Gate 8.

## 14. Verification plan (build gates)

Per `docs/Build-Checklist.md`, plus SGS 300-specific tests (standalone harness against `WavetableBank.hpp`):

1. Determinism: generating the bank twice yields identical samples (checksum comparison in the harness); all 24 tables peak-normalise to 0.89 ±0.01 and contain no non-finite samples.
2. Lookup: Warp 100% (drive 1.0) sweeps the full table across a sine cycle with wraparound continuity at the ends; Warp 0% holds the centre sample constant.
3. Morph: −100% reproduces Green alone, +100% Red alone, 0% the equal sum, at matched Warp.
4. Table CV zones: 0 V selects index 0, 10 V selects index 23, mid-zone voltages select the documented indices; selector display speaks effective labels while patched.
5. Memory Skew: Green = Memory A switches Principal Audio FM Amount display to scan percent and moves the lookup window start across the table; switching Green to PPG restores FM amount display and pitch FM. Skew indicator switches track effective selectors including Table CV override.
6. Pitch/Track/Sync behaviour matches the SGS 301 tests (§14 there) for the shared architecture.
7. Static: 24 params / 10 inputs / 2 outputs once each in §4 order; selector label count 24; no duplicate names; widgets inside 420×380.
8. Compile clean + `-Wall -Wextra` syntax clean. Owner VoiceOver/ear test at build-cycle end, including a judgement on the §8 output scale constant.

## 15. Clone decisions and deviations summary

- All wavetable contents are generated clone data (§6): Buchla-style harmonic tables, deterministic memory-bank simulations, algorithmic PPG-style formant tables, and algorithmic Modern tables. No hardware or PPG data is copied.
- Table selectors extended to 24 choices across three flavours (owner additions beyond the documented 8), with modulatable Table CV inputs overriding the knobs.
- Memory Skew scan model and indicator switches (§9) realise the documented reassignment behaviour; exact hardware scan mechanics are unpublished.
- Warp/Morph depth mappings and output scaling (§8) are clone choices.
- Hardware MIDI note-on sync replaced by Sync Trigger input; preset bus replaced by Rack presets; pitch is Rack 1 V/octave only per global decision.

## 16. Acceptance criteria

Complete when implemented exactly as above, Build Checklist Gates 1–8 pass, the five presets load and fully determine the documented sounds, packaging/installation is hash-verified on go-ahead, and the plain-English completion report is delivered with owner runtime testing pending at build-cycle end.
