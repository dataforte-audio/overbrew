# Overbrew

<p align="center"><img src="screenshot.png" width="320" alt="Overbrew pedal face"></p>

**Overbrew** is a faithful, component-level emulation of the **Interfax
Harmonic Percolator** — the strange 1970s hybrid germanium/silicon fuzz
that Steve Albini made famous. It is a real circuit solve, not a fuzz
approximation: two stacked Ebers-Moll transistors with local feedback,
the shared AC-grounded emitter node, the coupling capacitors and the
asymmetric 1N695 / 4k7 clipper are all solved per sample.

LV2 (with a matching modgui), VST3, CLAP and a JACK standalone app; the
DSP and UI are written in C++ and cairo, the GUI scales from 0.5x and
keeps its aspect ratio, and the presets are data-driven.

```
IN -- HARMONICS 100kA -- C2 47n -- B Q1 (2N404A PNP Ge)
                                    C Q1 -- R1 -- B Q1     local feedback
                                    C Q1 -- R2 -- gnd
                                    C Q1 -- C4 -- B Q2     (2N3565 NPN Si)
                                    C Q1 -- C5 -- gnd
Q1 E ---------------------------+--- Q2 E
                               C3 47u -- gnd
Q2 C -- R4 91k -- +9V
Q2 C -- R3 -- B Q2                    local feedback
Q2 C -- C6 100n -- D3 1N695 -- gnd    asymmetric Ge clipper
                -- R5 4k7 + D2 1N695 -- gnd
                -- BALANCE 50kA -- OUT
```

## What it is

The Harmonic Percolator is only two transistors, but they are not a Fuzz
Face. Q1 is a **PNP germanium** and Q2 an **NPN silicon**; their emitters
are tied together and DC-stacked between the supply and ground, and C3
makes that shared node an AC ground. At audio frequencies each device is
then a plain **common-emitter stage with a local collector-base feedback
resistor**, and the two are cascaded through C4. Q1 is biased close to
saturation, which is where the even-order character and the compression
start. The output is clamped on one side by a germanium diode and on the
other by a germanium diode behind a 4k7 resistor — the asymmetry that
Albini described as "a single-ended amplifier that's clipping".

Q1 is a 2N404A (hFE 30-70 in this circuit); Q2 is a 2N3565, close to a
2N3904 (hFE ~200). Both are modelled with the Ebers-Moll equations for
**both junctions**, so saturation is part of the voice, and the
germanium's low Vbe is why the two stages sit where they do.

## Controls

| Control | Range | What it does |
|---|---|---|
| **HARMONICS** | 0-10 | The original input attenuator. At 0 the input is grounded (silence); turning it up drives the first stage harder, exactly like rolling a guitar's volume up. Modelled as a 100kA (log) pot. |
| **BALANCE** | 0-10 | The original output attenuator, a 50kA pot after the clipper. It always loads the output node with 50k, so it changes level, not the clipper threshold. |
| **MODEL** | Stock / Albini | The two documented component sets (see below). |
| **CLIP** | Germanium / Off / Silicon | The original asymmetric 1N695 pair, the clipper lifted, or the Aion FX symmetric 1N914 pair. |

The **MODEL** and **CLIP** switches are additions — the original has only
the two sliders. They are documented, not hidden: MODEL reproduces the two
versions that circulate, CLIP reproduces the modern diode-switch mods
(Aion FX Particle, Madbean PepperSpray).

### MODEL

| Part | Stock (Interfax) | Albini |
|---|---|---|
| R1 (Q1 C-B) | 220k | 51k |
| R2 (Q1 C-gnd) | 20k | 91k |
| R3 (Q2 C-B) | 750k | 3.9M |
| R4 (Q2 C-+9V) | 91k | 91k |
| C4 (interstage) | 1 uF | 2.2 uF |
| C5 (Q1 C-gnd) | 1 nF | 1.5 nF |
| R5 (clipper) | 4k7 | 4k7 |
| Q1 / Q2 | 2N404A / 2N3565 | 2N404A / 2N3565 |

The published descriptions match what the model does: the stock values
are the **more compressed, unrulier, noisier** setting; the Albini values
are **smoother and more controlled**, with more headroom (Madbean's
comparison of the two builds; Aion's usage notes).

### CLIP

* **Germanium** — the original: D3 (1N695, cathode at the output) clamps
  the negative excursion directly at about -0.26 V; D2 (1N695, anode at
  the output) is in series with R5 4k7 and clamps the other side softly.
  This anti-parallel asymmetry is the source of the strong even-order
  content.
* **Off** — the clipper is lifted. This is **much louder**; Madbean warns
  to turn the Balance down for the no-diode position.
* **Silicon** — Aion's alternate: two 1N914 in series each way, an
  anti-parallel pair that clamps symmetrically at about ±1.4 V. It is
  harder and noticeably louder than the germanium side, so the presets
  pull Balance back.

## Presets

The original has no published artist settings — only two sliders and no
numbers. The presets below are **house settings** built from the circuit
and from the published descriptions; none is claimed as an artist's
setting. Program 0 is the default (Albini, germanium).

| Preset | Harmonics | Balance | Model | Clip | Source / intent |
|---|---|---|---|---|---|
| Albini Standard (default) | 6.5 | 9.0 | Albini | Ge | The everyday voice; the default. |
| Stock Snarl | 8.0 | 7.5 | Stock | Ge | The stock unit's more compressed, unruly side. |
| Warm Boost | 3.0 | 5.5 | Albini | Off | Low drive, clipper lifted: the pedal's warm, near-clean boost side. |
| Velcro | 10.0 | 8.5 | Albini | Ge | Maximum Harmonics into the germanium pair: the ripped-velvet fuzz. |
| Silicon Wall | 9.0 | 4.5 | Stock | Si | Symmetric silicon, stock bias: harder and more squared. |
| Glass Room | 4.5 | 5.0 | Albini | Si | The most open setting, with the sharper symmetric edges. |
| Rolled Back | 2.5 | 8.0 | Stock | Ge | Cleans up like a rolled-back guitar volume. |
| Splat | 10.0 | 5.0 | Albini | Si | The most aggressive, tight and percussive setting. |

The Balance positions differ a lot between the clipper modes because the
germanium pair loads the output node hard; this is the real pedal's
behaviour, not a bug. The preset table lives in
`presets/overbrew.json`; `make presets` regenerates the checked-in
`plugins/Overbrew/Presets.hpp`.

## The model

* **Devices** — Ebers-Moll with both junctions for Q1 (PNP) and Q2 (NPN).
  Q1: Is 2.4e-7 A, forward beta 35, reverse beta 2. Q2: Is 4.5e-15 A,
  forward beta 200, reverse beta 3. These are calibrated to the published
  DC readings of a stock unit (Q1 Veb 0.12 V at ~70 uA, Q2 Vbe 0.57 V),
  not guessed.
* **DC operating point** (9 V, 300 K). Stock: Q1 E/B/C
  1.87/1.75/1.38 V, Q2 E/B/C 1.87/2.44/2.70 V. Albini: Q1
  3.90/3.79/3.74 V, Q2 3.90/4.46/5.26 V. The stock collector voltages and
  both junctions match the published measurements to ~0.1 V. The absolute
  emitter node is ~0.14 V below the measured stock value (the measured
  unit's supply was 9.44 V); the Albini Q2 base in the published table is
  not consistent with a conducting silicon transistor, so the model uses
  the physically consistent value instead.
* **Solver** — the linear input network (source, 100kA pot, C1, C2) is
  eliminated analytically. The six remaining unknowns (Q1 base/collector,
  Q2 base/collector, output node, R5/D2 mid node) are solved with a
  damped Newton iteration per sample, warm-started from the previous
  sample. The emitter node is treated as an AC ground: C3 47 uF puts its
  pole around 10 Hz with the two transistor emitter resistances, so this
  is a documented approximation below ~20 Hz.
* **Capacitors** — trapezoidal companion models; the states start at the
  DC equilibrium, so there is no startup thump and bypass is exact.
* **Diode models** — 1N695 with n = 1.5 and Is = 1.23e-6 A (Vf ~0.26 V at
  1 mA, Madbean's measurement); the two 1N914 in series each way are
  modelled as one device with 2·Vt.
* **CPU** — 2.54 % of one x86-64 core at 48 kHz, 256-frame blocks (60 s of
  audio in 1.53 s). Expect roughly 10-15 % of a Pi 4 core.

### Deviations and honest limits

* The original unit is **not** modelled as a specific serial number: the
  transistor parameters are an effective, calibrated pair, not a measured
  2N404A and 2N3565. Germanium leakage varies unit to unit; the model
  keeps the published operating point.
* The 9 V rail is ideal. The original has no supply filter; the Aion
  replica adds R6 47R and C7/C8, which are not in the signal model.
* The emitter node is AC-grounded (see above), so sub-20 Hz behaviour is
  approximate.
* The "lower octave" that players report at extreme settings is a dynamic
  bias effect. A steady sine at maximum Harmonics produces strong even
  harmonics but **no measured subharmonic**, so the plugin does not claim
  an octave-down mode.
* The bipolar transistor models have no parasitic capacitances; the
  pedal's top end is set by C5/C6, not by device fT.
* The silkscreen, the case and the face are our own; no manufacturer
  trade dress is reproduced.

## GUI

The face is a full-bleed cairo scene, *The Moka*: a curvy stove-top moka
pot on a lit gas hob in a warm tiled kitchen. The pot is our own design —
rounded boiler, flared upper chamber, brass waist band with rivets, a
wide lid with a small vent, a short spout and a bolted black handle — with
no octagonal facet and no maker's mark, so it reads as an Italian moka
rather than any particular brand.

The controls sit in the scene: HARMONICS and BALANCE are the two glass
**sight glasses** flanking the pot (the fader caps are the floats, each
scale on the outside of its tube so the pair reads symmetrically), MODEL
and CLIP are **slide switches** on the hob front with their positions
printed under them, the CHECK lamp is the **pilot light** between them and
the footswitch is the **ignition button** on the hob. The silkscreen
lettering, the extra switches and the whole scene are ours.

The desktop UI is cairo (CPU raster, no OpenGL) in a fixed 320×580 design
space, resizable from 0.5x with the aspect ratio kept, and HiDPI-aware.
The two faders are click-to-position and drag; the wheel works (Shift
gives finer steps), and a double-click resets a fader. The switches step
on click and the footswitch toggles bypass. Linux hosts use `ui:X11UI`; on
Wayland the UI runs through XWayland (LV2 has no Wayland UI type).

The same `plugins/Overbrew/Artwork.hpp` renders the **modgui**
(`make modgui`): a 0.8x CSS pedal with 61-frame fader strips, toggle
strips, the LED and a bypass element. It follows mod-ui's host CSS rules
(controls above the `.mod-drag-handle`, the bypass light out-specifying
`.mod-pedal .mod-light`).

## Building

```sh
git submodule update --init --recursive   # DPF
make                                      # LV2 + modgui, VST3, CLAP, JACK app
make NOUI=true                            # DSP only (no cairo/X11)
make install INSTALL_DIR=~/.lv2           # LV2 bundle
make install-all INSTALL_DIR=~/.lv2 VST3_DIR=~/.vst3 CLAP_DIR=~/.clap BIN_DIR=~/.local/bin
```

Requires a C++17 compiler, cairo (`libcairo2-dev` / `brew install cairo`)
for the UI, and the DPF submodule. The DSP binary links no UI libraries
(`lv2_sep`): Stom-Pi's mod-host loads only `overbrew_dsp.so`.

### Tests

```sh
make test          # LV2 C-API harness: attenuators, asymmetric Ge clipper,
                   # symmetric Si pair, lifted clipper, Stock/Albini bias,
                   # bypass (exact dry, no click), 44.1-192 kHz
make test-clap     # CLAP factory + process smoke test
make test-ui       # real cairo UI under Xvfb + XTest (faders, switches)
make test-modgui   # headless Chrome vs the cairo artwork, per control
make test-all
```

`tests/modgui_check.py` is a real check: a wrong fader value reports
`mean |diff| 7.10` and `FAIL` (the correct value is ~0.43).

## Layout

```
plugins/Overbrew/
  DistrhoPluginInfo.h    ids, parameter enum, UI size
  OverbrewEngine.{hpp,cpp}  the circuit model and per-sample solver
  PluginOverbrew.cpp     DPF wrapper (bypass crossfade, programs)
  UIOverbrew.cpp         cairo UI, fader/switch interaction
  Artwork.hpp            the pedal face (shared with the modgui)
  BrandPath.hpp          baked "dataforte" wordmark (Bitcount Grid Double, OFL)
  Presets.hpp            generated from presets/overbrew.json
presets/overbrew.json    preset source of truth
tools/gen_presets.py     JSON -> Presets.hpp
tools/gen_brand.py       font -> BrandPath.hpp
tools/render_modgui.cpp  Artwork.hpp -> modgui images/CSS/TTL
tests/                   LV2, CLAP, UI and modgui harnesses
```

## Sources

* **Aion FX, Particle Vintage Fuzz build documentation** v1.1.1
  (2025-04-04) — the stock and Albini schematics, the 2N404A/2N3565
  parts and the usage notes ("Harmonics is an input attenuator).
  <https://aionfx.com/app/files/docs/particle_documentation.pdf>
* **Madbean Pedals, PepperSpray** (2024-06-07, and the 2018 1590A
  edition) — the measured DC voltages of both versions, the stock/Albini
  comparison, the 4k7 in the original clipper, the louder no-diode
  position. <https://www.madbeanpedals.com/projects/_folders/StandardSeries/pdf/PepperSpray.pdf>
* **PCB Guitar Mania, Germanium Percolator** (2018) — an independent
  redraw that confirms the topology and the two clipper sets.
* **Reverb, "The Curious Cult of the Harmonic Percolator"** — the history
  and the plain beige case.
* **Premier Guitar, Steve Albini feature** and the "Percolator Pedals With
  Steve Albini" interview — the single-ended/even-harmonic description
  and the pedal's role; no knob positions are published.
* **TDPRI / The Gear Page** circuit-analysis threads — the two cascaded
  common-emitter stages with local shunt feedback.
* **pedalpcb** community thread — the 4k7 in series with one diode and
  the symmetric-clipping/lower-octave observation (the latter is a
  dynamic effect; see the deviations above).

The Harmonic Percolator name and the Interfax name belong to their
owners; they are used here only to describe the emulated circuit.

## Licence

GPL-2.0-or-later. Copyright (C) 2026 Dataforte.
