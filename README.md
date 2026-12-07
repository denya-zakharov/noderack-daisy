# Node Rack → Daisy

A visual no-code synth in the browser whose modules are shared C++ (WASM in the page, the same code in Daisy Seed firmware).
**Live:** the GitHub Pages link of this repo (root redirects to `kick/`). **Start here:** [.claude/skills/node-rack/SKILL.md](.claude/skills/node-rack/SKILL.md).
UI based on [greench1y/node-rack](https://github.com/greench1y/node-rack) (MIT). Firmware builds need the `libDaisy` / `DaisySP` submodules (`git submodule update --init --recursive`).

# Node Rack — Phase 0 spike

One C++ DSP core (`core/nr_core.h`, DaisySP Oscillator + Svf, MIT) built two ways:

| Target | Build | Output |
|---|---|---|
| Daisy Seed firmware | `. ./env.sh && make -C firmware` | `firmware/build/noderack_spike.bin` (~83 KB, internal flash) |
| Browser (AudioWorklet) | `./build_wasm.sh` | `web/nr_core.wasm` (~9 KB, no imports) |

- Knob 1 = pot on Seed pin A0 → cutoff (firmware). In browser: slider or any MIDI CC via "MIDI learn".
- `node test_render.mjs` — offline render with a cutoff sweep → `sweep.wav`.
- Run page: `python -m http.server 8765` in `web/`, open http://127.0.0.1:8765 (Chrome).
- Flash (once you have a Seed): BOOT+RESET → https://flash.daisy.audio → upload the .bin.

Toolchains: `~/tools` (env.sh, `NR_TOOLS`) (Arm GNU 13.3.rel1, emsdk latest), make via winget (ezwinports).
Not verified yet (no hardware): firmware actually running, CPU load on M7, native-vs-WASM null test.

## Kick (one real Node Rack module on the shared C++ backend)

`kick/` = the original Node Rack UI (copied `index.html`, MIT) with the palette limited to **Kick + Speakers**.
The kick's DSP is `core/nr_kick.h` — a C++ port of the original `nr-kick` worklet — compiled to WASM
and loaded as AudioWorklet `nr-kick` (drop-in: same params, input, hit message → same look & animation).

- Build: `./kick/build.sh` → `kick/nr_kick.wasm`, `kick/nr_wasm_worklet.js` (wasm embedded), plus a Cortex-M7 compile check.
- Run: `python -m http.server 8766` in `kick/`, open http://127.0.0.1:8766 — press ▶, tap the kick.
- A/B: `?engine=js` = original JS worklet. `node kick/compare.mjs` — max diff 2e-3 after the 2 ms click (float vs double).
- `?selftest` writes engine/level into the tab title (headless check: wasm rms 0.843, js 0.845).

### Kick v2 (2026-12-07)
- New knobs in the C++ core (WASM only; `?engine=js` keeps the original 5): **shape** (sine→tri→square), **click**, **bend** (sweep time), **tone** (LP). Defaults = original sound (compare.mjs still 2e-3).
- `node kick/variants.mjs` → `kick/variants/*.wav` per knob.
- Shock ring drawn on an overlay canvas (`D.kick.fx`), no longer clipped by the face's square.
- `firmware_kick/` — bare Daisy Seed: 9 pots A0–A8, button D7, gate D8, LED on hit. `build/noderack_kick.bin` 84 KB. See `firmware_kick/WIRING.md`.

### Kick v3 (2026-12-07)
- +**noise** (40 ms noise burst), **fm** (feedback FM, 2-sample averaged so it can't scream at Nyquist), **boom** (sine sub tail at base pitch, 4× length). Defaults 0 = unchanged sound.
- Page now includes Node Rack sequencers (tempo / melody / beats) and the LFO ("wobble") — still the original JS worklets; default patch tempo ×4 → beats kick row → kick → speakers.
- Firmware: 12 pots on A0–A11 (WIRING.md updated).

### Kick face v4 (2026-12-07)
Knobs grouped in rows, a knob's colour = the colour of the part of the drawing it changes:
- **body, black** — pitch: head size + skin wobble speed · length: arc around the head (drains as the hit decays) · boom: dark halo that swells with the sub tail
- **volume, peach** — 16 dots (lit = volume, flare with the real output level) + shock ring reach/weight
- **attack, white** — punch: ray length/jump · bend: ray curl + how slowly the head settles · click: centre flash · noise: sparks
- **timbre, rust** — shape: circle→square · fm: gear-like ripples (spin on a hit) · drive: harder corners + thicker outline · tone: skin glow
Face is drawn on the overlay canvas (never clipped); reacts to live LFO modulation and the real output level.

### Kick face v5 (2026-12-07)
Dedicated "screen" (280×176, dark orange) above the knobs; everything is drawn and clipped inside it.
volume = opacity of the whole picture · boom = slow bass waves rolling out, as long as the sub tail sounds ·
punch = bigger jump + rays shoot out + screen shake · click = short white starburst · shape/fm/drive = hard square, saw teeth, torn corners ·
tone = soft warm glow behind and on the drum.

### Kick face v6 (2026-12-07) — back to the original three circles
Default knobs = the original look (black head, graphite skin, orange beater, black shock ring). Knobs only deform those circles:
pitch size + skin wobble · length skin width · boom soft dark shadow + slow breathing · volume opacity (100% = solid) ·
punch jump + screen shake + heavier shock ring · bend inner circles slide off-centre and swing back · click white flash on the beater ·
noise black crumbs break off the edge · drive (above 20%) circles crack into shards that fly apart · shape circles -> squares ·
fm saw teeth on all circles · tone beater heat (dull ember -> hot orange with soft glow).

### Kick face v7 (2026-12-07) — clean / final look
Black screen, one orange palette (head #ff5a1f, skin #151517, beater ember #5a1806 -> hot #ffb23d, flash #fff3e2).
All geometry symmetric: uniform skin vibration (no egg shapes), drive = equal sectors pushed straight out, noise = grains on a
golden-angle spiral, bend = inner circles follow late + twist, click = 8-ray spark (long/short). Knobs spread in a 4-column grid.

### v8 (2026-12-07) — node back to the original look
Kick tile = original Node Rack face (three circles + shock ring, 80×70) with the original knob order/colours, new knobs appended (2 rows of 6).
The v7 animation now lives in a floating window (`#viz`, bottom-right) that follows the kick hit last (`KICKVIZ` in index.html). C++ engine only.

### v9 (2026-12-07)
Floating window removed. The animation (KICKVIZ, designed at 280×176) is the node's face, scaled into a small 140×88 black screen
in place of the original circle; knobs as in v8.

### v10 (2026-12-07)
No grey screen: the animation is drawn straight on the orange node tile. Palette: head black, skin #2e2e33,
ember #8a2406, hot #ffc46b, flash white. The boom halo is clamped to H/2-2, so it no longer clips square.

### v11 (2026-12-07)
The whole kick figure turns slowly: one full turn every 24 s (constant, not tied to tempo).

### v12 (2026-12-07) — switch tiles off, export to Daisy
- **Switch off** (power button top-left of a tile, or select + `M`): the tile's outputs are unplugged, cables stay; it dims.
  Kick off = silent, tempo off = sequence stops, wobble off = knob returns to its value, speakers off = leaves the master.
  Saved with the patch (`mute: true`).
- **Export menu** (↓): `patch.json` as before, or **Daisy Seed firmware (.bin)**.
  - Template firmware `firmware_patch/` (= `kick/fw/noderack_patch.bin`) holds a 160-byte `nr::PatchData` block (`core/nr_patch.h`)
    marked `NRPATCH1`. The browser finds it and writes the patch into it: kick knobs, speakers volume, tempo, clock division,
    the beats row that feeds the kick, one wobble → kick knob. No compiler in the loop; only those 160 bytes change.
  - What fits: one kick, tempo → beats (or tempo straight into the kick), one wobble on one kick knob. Everything else
    (and every switched-off tile) is listed as "left out" in the export report.
  - On the Seed: pots are pickup (exported value plays until a pot is turned), button D7 / gate D8 add hits.
  - Flash: BOOT+RESET, Daisy Web Programmer → .bin → Program. Untested on hardware (no Seed yet).
- `patch_test/`: host build of the same `nr_patch.h`; `node patch_test.js <exported.bin> out.wav [sec]` plays an exported
  firmware's patch to WAV (verified: 110 bpm, 6 hits/bar for the exported pattern, wobble changes the pitch, muted wobble drops out).

### v13 (2026-12-07)
- Kick knobs in the order of a hit: row 1 body (pitch, punch, bend, length, boom, black), row 2 attack + colour (click, noise white; drive, shape, fm rust; tone peach). Volume alone, bigger, right side above `out`. Face 156x98.
- Bend: three spiral arms on the skin; winding = bend (visible at rest); on a hit they glow and unwind over the bend time (short = flick, long = zap).
- Boom: 1-4 resting rings show the amount; on a hit heavy sub-waves roll out for as long as the tail lasts (lower pitch = slower), plus a swelling dark halo. Shock ring fades before the face edge.

### v14 (2026-12-07)
Bend no longer draws arms on top: it twists the whole drum. Every circle becomes a shell (radius grows over one turn from a seam) and every point turns by an angle that grows with its radius; teeth, sectors, grains and click rays twist with it. Shortest bend = clean circles, default = barely, max = a clear shell. On a hit the twist and seam swing round and unwind over the bend time (short = flick, long = galaxy swirl).

### v15 (2026-12-07)
Bend twist made even: 4 equal blades per circle instead of one seam, the same seams and spin for head, skin and beater, so the drum winds like a symmetric pinwheel / galaxy and stays nested.

## v16 — My Daisy: hardware profile + pot mapping
- PatchData v2 (`core/nr_patch.h`, still 160 bytes): `pot_map[12]`, `n_pots`, `n_btns`, `gate_fn`, `btn_fn[4]`.
  Pot targets: K_* kick knobs 0..11, 12 speakers vol, 13 bpm (40..240), 14 wobble speed (0.05..20 Hz exp), 15 wobble amount.
- Firmware reads only the pots that exist (A0..A<n-1>, pickup), buttons on D7/D9/D10/D11 (hit / play-stop / tap tempo / mute),
  gate jack D8 (off / hit / clock in = one step per pulse / reset).
- Page: Export ↓ → "My Daisy Seed" panel (pots, buttons, gate; saved in localStorage `noderack-daisy-hw`);
  right-click any knob → map to pot N (white badge on the knob; saved in the patch as `pots`). Export report lists the wiring.
- Host test: `node patch_test.js <bin> <wav> [sec] [clock|tap|stop|pots]`.

## v17 — synth tiles: Tone, Voice, Filter (C++ core, Daisy-ready)
- `core/nr_synth.h`: `Tone` (morph sine→tri→saw→square, width, sub, built-in FM operator + fm input),
  `Voice` (complex osc: carrier wave/fold/sync, modulator ratio (snapped)/FM/feedback/mod wave/ring, AD env on gate or drone,
  env→FM, glide, drive), `Filter` (ZDF state-variable, resonance to near self-oscillation, drive, LP/BP/HP, decay env on cutoff).
- `kick/build_synth.sh` → `nr_synth.wasm` → `nr_synth_worklet.js` (processors nr-tone, nr-voice, nr-vcf); also compiles for Cortex-M7.
- Page: palette sound = kick, tone, voice; shape = filter. Every knob has its own input jack. Not in the Daisy export yet.

## v18 — Draw: hand-drawn / recorded modulation
- Tile `draw` (palette: control). 64-point curve looped by worklet `nr-draw`: free (`rate` Hz) or clock-locked (one loop per `ticks` clock ticks), restart input.
- `low` / `high` (−100…+100 % of the knob travel each) = what the top / bottom of the pad mean → unipolar, bipolar, inverted, narrow ranges.
  `smooth`: 0 = steps, 50 % = smooth curve, above = extra glide.
- Modes: draw (paint the curve) / rec (hold the mouse on the pad, move up/down while it plays — the gesture is written under the playhead).
  Buttons: clear, flip, random. Output → any knob input. Not in the Daisy export yet.

## v19 — recorder, effects in palette, mixer mute, note-length clock, short labels
- `rec` tile (worklet `nr-rec`): record mic (getUserMedia, no AGC/NS/EC) or the `in` cable, up to 60 s; plays back loop / once (`play` gate input
  or click), knobs start / len / pitch (st) / level; takes stored in IndexedDB `noderack/takes` under `v.take`; "save .wav".
- Palette: effects = echo, reverb; mix & out = mixer, speakers. Mixer: M button per channel (`v.m1..m6`).
- Tempo outputs relabelled as note lengths: 4 bars, 2 bars, bar, 1/2, 1/4 (beat), 1/8, 1/16, 1/32, 1/64 (ids unchanged).
  Math verified (64 beats → 4/8/16/…/1024 ticks); pulses are now short (≤ 1/8 beat) instead of 50 % gates for the slow outputs.
- Knob captions ≤ 5 letters (SHORT map), fixed 38 px knob columns; full name in tooltip.

## v20 — Draw = freehand drawing, new Scale tile
- `draw` reworked: freehand strokes (`v.strokes`, x/y in −1..1) → one path resampled by length to 512 points; a pen traces it in a loop.
  Outputs `out` = y (height), `x` = left-right. `rate` 0.02–2000 Hz (audio rate = you hear the drawing) or clock `ticks`. Buttons undo / clear / cat.
  The old low/high/smooth/rec controls are gone.
- `scale` (palette: control, worklet `nr-scale`): range + (0…+1) / ± / − (−1…0), amount ×−2…×2 (minus = upside down), shift −100…+100 %;
  scope of the last 2 s (grey in, black out) and a bar with the output range.

## v21 — reverb, compressor, Turing
- `core/nr_fx.h` (C++, same code for WASM and Daisy): `nr::Reverb` (8-line FDN hall: size, decay RT60, damp, pre-delay, width 0..150% mid/side, wet) and `nr::Compressor` (threshold, ratio, attack, release, makeup, 6 dB soft knee, sidechain input).
  Built by `kick/build_fx.sh` into `kick/nr_fx_worklet.js` (`nr-hall`, `nr-comp`); the ARM compile check passes.
- Tiles: **reverb** (stereo out; drag ↔ L↔R, ↕ decay) and **compressor** (inputs `in` and `side`; shows the transfer curve and the dB of gain reduction).
  Both are in the effects group; the old `space` tile is no longer in the palette.
- **turing**: 32 random notes looped over a window (`start` scrubs through the notes, `len` 1–32 steps).
  - `change` = chance of a note being replaced on each step; 0 locks the loop.
  - `spread` = how many scale notes the melody spans (default 6); `notes` = density; `root` ±12 semitones.
  - Scales: maj / min / pent / m.pen / dor / chr.
  - Buttons: *new notes* and *lock*. The memory is saved with the patch.
- e2e (`scratchpad/e2e_v21.mjs`):
  - Turing steps 0–7, then 12–15 after scrubbing; change=1 mutates the notes, change=0 freezes them.
  - Reverb L/R correlation is 0.66 at width 100% and 1.00 at width 0.
  - Compressor shows about 22 dB of gain reduction at −30 dB, 8:1.
  - No errors; the state survives a reload.

## v21.1 — demo presets + samples
- Presets (★ menu):
  - **warehouse** — 130 bpm techno: kick, rumble (the kick through a dark wet hall + low-pass), acid bass from turing pumped by the kick, and a sample slot. The slot is a recorder played every 2 bars → echo → hall; it starts with a built-in A minor 9 dub stab.
  - **night drive** — 112 bpm, soft turing melody in A pentatonic + a pumping sub drone.
- Recorder: an **open file** button, or drop an audio file on the tile (dropped anywhere else, it makes a new recorder). The file is mixed to mono, cut to at most 60 s, and stored in IndexedDB like a recorded take.
