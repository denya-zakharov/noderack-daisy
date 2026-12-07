---
name: node-rack
description: Context for the Node Rack → Daisy project (browser visual synth with tiles and cables whose DSP is shared C++ compiled to WASM and to Daisy Seed firmware). Use when continuing work on NodeRackSpike, adding a tile/module, building WASM or firmware, exporting a patch to Daisy, writing presets, or testing the page.
---

# Node Rack → Daisy: what is going on here

## The idea in one paragraph
Node Rack is a no-code visual synth in the browser: you drop **tiles** (tempo, drums, oscillators, effects…) on a canvas and connect them with **cables**.
The goal is that the browser is the full product (play with headphones, no backend), a MIDI controller or DIY knob box is level 2, and level 3 is **flashing the same patch to a Daisy Seed** to run standalone.

This works because each module's DSP is written once as **header-only C++** in `core/`:
- **Browser:** the header is compiled with emscripten to WASM and embedded in an AudioWorklet.
- **Daisy:** the same header is compiled for Cortex-M7 in the firmware.

The UI started as a copy of github.com/greench1y/node-rack (single `index.html`, MIT, by Aleksei Atapin). Its look is kept on purpose.

The author has **no Daisy Seed yet**. The firmware compiles and is checked by a host emulator (`patch_test`), but it has never run on real hardware.

## Layout
```
core/            header-only C++ DSP, shared by WASM and firmware
  nr_kick.h      Kick (12 knobs: pitch decay sweep drive shape click bend tone noise fm boom vol)
  nr_synth.h     Tone (simple osc + FM), Voice (complex osc: 2 osc, FM, fold, sync, ring, AD env), Filter (ZDF SVF LP/BP/HP + reso)
  nr_fx.h        Reverb (8-line FDN, stereo width) + Compressor (soft knee, sidechain)
  nr_patch.h     PatchData v2 (160-byte "NRPATCH1" block) + PatchPlayer (sequencer/clock/LFO/kick on device)
kick/            THE APP. index.html (~3100 lines, all UI + JS worklets) + WASM worklets
  wasm_*.cpp     thin C exports over core/ headers   -> build*.sh -> nr_*.wasm -> nr_*_worklet.js (base64-embedded)
  *_worklet_template.js   AudioWorkletProcessor wrappers (__WASM_B64__ placeholder)
  fw/noderack_patch.bin   firmware template that the page binary-patches on "Export → Daisy"
firmware_patch/  Daisy firmware that reads the NRPATCH1 block (pots/buttons/gate per hardware profile)
firmware_kick/   earlier bare kick firmware (WIRING.md: pins)
patch_test/      host build of PatchPlayer (WASM, node) that plays an exported .bin to WAV
tests/           headless-Chrome e2e scripts (CDP on :9334) + node numeric tests of the WASM modules
web/             phase-0 spike (MIDI learn, DaisySP osc/svf in WASM) — historical
libDaisy, DaisySP  git submodules (electro-smith), needed only for firmware/web builds
README.md        changelog v1…v21 with what was verified each time
```

## Run it
```
cd kick && python -m http.server 8766      # then open http://127.0.0.1:8766/
```
- Press ▶ (or Space) to start audio.
- ★ opens the presets menu. **night drive** and **warehouse** are the good demos; warehouse has a sample slot.
- `?engine=js` switches the kick to the original JS kick for A/B.

It is also hosted on GitHub Pages: the repo root `index.html` redirects to `kick/`.

## Build (Git Bash on Windows)
- **Toolchains:** Arm GNU 13.3.rel1 and emsdk under `~/tools`; change it with `NR_TOOLS`. Run `. ./env.sh` before building.
- **WASM:**
  - `sh kick/build.sh` → kick
  - `sh kick/build_synth.sh` → tone, voice, vcf
  - `sh kick/build_fx.sh` → hall, comp
  - Each script also compiles the header for Cortex-M7, so you can see it still fits Daisy.
- **Firmware:**
  - `cd firmware_patch && make`, then copy `build/noderack_patch.bin` to `kick/fw/`.
  - The page finds the block by its `NRPATCH1` magic. The block sits at byte 84624 in the current build, but the page searches for it, so the offset can change.
- **Host check of an export:** `node patch_test/patch_test.js file.bin out.wav [clock|tap|stop|pots]`.

## How a tile is defined (kick/index.html)
`D[type] = { … }`:

| field | meaning |
|---|---|
| `name` | tooltip: "Title — how to use" |
| `w`, `h` | face size |
| `params` | `{min,max,v,exp,step,fmt}`; `{o:N, v}` = an option set |
| `pin` | knobs that get a modulation inlet (`k:<id>`) |
| `ins` / `outs` | `{id, k:'audio'\|'cv'\|'gate'}` |
| `enc` / `encRows` / `encC` | knob layout and colours |
| `opts` | labels for option params |
| `actions` + `actRow` | buttons |
| `init(v)` | fill default state |
| `build(c,m)` | returns `{nodes, ins:{id:[node,idx]}, outs:{id:[node,idx]}, params:{id:AudioParam}, set:{id:fn}, an, port}` |
| `draw(g,m,W,H,now)` | the canvas face |
| `press(m)` | returns `{move(dx,dy)}` for drag |
| `click(m,x,y)` | click on the face |

Helpers you will use:
- **Audio nodes:**
  - `wk(c, name, {ni, no, pd})` makes a mono AudioWorkletNode.
  - For stereo, build the AudioWorkletNode yourself; see `fxNode`.
  - `P(w, ids)` returns its AudioParams.
  - `meter(c, node)` gives an analyser; `rms(an)` reads it.
- **Values:** `iv(m,id)` is the value, `nv(m,id)` the normalized value. Use `setVal(m,id,v)` and `nudge(m,id,dn)` to change one, and call `save()` after.
- **Labels and colours:** `LBL` and `SHORT` hold labels (at most 5 characters under a knob); `OPTNAME` holds tooltips for options. `O` is orange.
- **Palette:** a tile shows up when its name is added to the `PAL` group list: time, sound, shape, effects, control, mix & out. The group sets the tile's theme.
- **Modulation:** a cable into a knob goes through an `nr-map` node, so the knob value becomes base + 0.5·signal, clamped to 0..1.
- **Worklets:**
  - Small JS processors live in the `WORKLET` string, e.g. `nr-clock`, `nr-turing`, `nr-draw`, `nr-scale`, `nr-rec`.
  - C++ ones are loaded in `startAudio()` with `ctx.audioWorklet.addModule(...)`.
- **Presets:** the `PRESETS` array entries look like `{id, name, note, mods:[[id,type,v]], cables:['o1.x4 > o2.clock', …]}`.
- **Clock outputs:** `d16`, `d8`, `d4` (= 1 bar), `d2`, `x1` (= 1/4), `x2` (1/8), `x4` (1/16), `x8`, `x16`.

### Adding a C++ module (the pattern that works)
1. Write the DSP in `core/nr_<x>.h` as `nr::<X>` with `Init(sr)` and `Process(...)`. Then:
   - no heap;
   - no exceptions;
   - fixed buffers;
   - check for NaN at extreme knob settings.
2. Add C exports in `kick/wasm_<x>.cpp` and a processor in the template. Each knob is an AudioParam.
3. Write `build_<x>.sh`: emcc, then base64 into the worklet JS, then the ARM compile check.
4. Write a numeric node test (see `tests/fx_test.mjs`), then add the tile, then run an e2e test with a screenshot.

**Keep the drop-in rule:** to replace a JS module, register the C++ worklet under the same processor name with the same params. That way the UI stays untouched.

## Daisy export (PatchData v2, core/nr_patch.h)
- **What fits on the device today:** 1 kick, tempo → beats (kick row), 1 wobble. This is what `PatchPlayer` implements.
- **Browser only for now:** synth and fx tiles, turing, recorder, draw. Their DSP headers already compile for Cortex-M7, but `PatchPlayer`, `PatchData` and the exporter do not support them yet.
- **Hardware profile:** set in the export menu and saved in localStorage `noderack-daisy-hw`.
  - Fields: `n_pots` (≤12, on pins A0..), `n_btns` (≤4, on D7/D9/D10/D11), `btn_fn` (hit/run/tap/mute), `gate_fn` on D8 (off/hit/clock/reset), `pot_map[12]`.
  - Pot targets:
    - `0..11` = the kick knobs;
    - `12` = output volume;
    - `13` = bpm;
    - `14` = LFO rate;
    - `15` = LFO depth;
    - `255` = none.
- **Mapping pots in the UI:** right-click a knob to give it a pot.

## Testing
- **e2e:** `node tests/e2e_v21.mjs http://127.0.0.1:8766/index.html <outDir>`.
  - It starts headless Chrome on CDP port 9334, calls `clearAll()`, `addObj()`, `addCable()`, `setVal()`, `loadPreset()` and reads `M` (the tiles) and `cables`.
  - It writes a screenshot to the output folder.
- **Audio has to be started after every reload:** `ctx && ctx.state==='running' || togglePlay()`.
- **Mic tests:** add `--use-fake-ui-for-media-stream --use-fake-device-for-media-stream`.
- **What to report:**
  - signal level / peak;
  - NaN count;
  - stepping behaviour;
  - whether the state survives a reload.

  Nobody listens by ear in the tests, so say so when you report.

## Conventions with the user
- **Language:** reply in Russian with English technical terms. The user often dictates, so read short or odd words the obvious way. If a word changes what you would build, ask about it.
- **Look:**
  - Tiles must look like the original Node Rack: flat, orange/black/white/grey, Space Mono font.
  - Knob labels are at most 5 characters.
  - Faces are clean and symmetric, with no random jitter.
  - The kick face is a black screen with three orange circles.
- **Clarity:**
  - Name things in plain words: "4 bars" and "1/16", not "/16".
  - One tile does one clear job: draw only draws; scale handles +, ± and −.
- **After each change:**
  - back up `index.html` as `index.before_<feature>.html` (not committed);
  - run the e2e test and look at the screenshot;
  - add a section to the README.

## Status (2026-12-07, v21.1) and next steps
- **Done:**
  - Kick in C++ with the animated face.
  - Tile mute.
  - Daisy export with hardware profile and pot mapping.
  - Tone, Voice and Filter.
  - Draw (freehand modulation) and Scale.
  - Recorder: mic, file drop, reverse.
  - Echo, Reverb, Compressor.
  - Mixer mute.
  - Note-length clock.
  - Turing (looping random melody with scrub).
  - Presets: night drive, warehouse.
- **Next:**
  - Port the sequencers and the new tiles into `PatchPlayer` so they can go to Daisy.
  - Budget meter (CPU/RAM per tile on the Seed).
  - WebMIDI learn in the main app.
  - WebUSB DFU flashing from the page.
  - Test on a real Seed once one is bought.
