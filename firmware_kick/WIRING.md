# Node Rack Kick — bare Daisy Seed

Firmware: `build/noderack_kick.bin` (~84 KB, internal flash). DSP = `core/nr_kick.h`, same file the browser runs as WASM.

## Parts
- Daisy Seed (any rev), breadboard, USB cable
- 12 × 10 kΩ linear pots (all 12 analog inputs of the Seed)
- 1 × momentary push button
- 3.5 mm jack (or headphones via a small amp / mixer line-in)
- optional: gate input jack + resistor divider

## Wiring (Seed pin numbers counted on the board, pin 1 = top-left next to USB)

| What | Seed pin | Name |
|---|---|---|
| Pot ends (all 12) | 21 / 20 | 3V3A / AGND |
| pitch pot wiper | 22 | A0 |
| length | 23 | A1 |
| punch (sweep) | 24 | A2 |
| drive | 25 | A3 |
| volume | 26 | A4 |
| shape | 27 | A5 |
| click | 28 | A6 |
| bend | 29 | A7 |
| tone | 30 | A8 |
| noise | 31 | A9 |
| fm | 32 | A10 |
| boom | 35 | A11 |
| Button (other leg → DGND pin 40) | 8 | D7 |
| Gate in | 9 | D8 — **3.3 V max**: for 5–10 V Eurorack gates use a divider (e.g. 22k series + 10k to GND) |
| Audio out L / R | 18 / 19 | ref AGND (pin 20) |
| Power | USB, or 5–17 V into VIN (pin 39) | |

The on-board LED flashes on every hit. Output is line level: plug into a mixer / audio interface / powered speaker.

## Flash
1. Hold **BOOT**, tap **RESET**, release BOOT (Seed enters DFU).
2. Open https://flash.daisy.audio in Chrome → upload `noderack_kick.bin` → Program.
   Windows may need the WinUSB driver once (Zadig, "DFU in FS Mode").
3. Or CLI: `dfu-util -a 0 -s 0x08000000:leave -D build/noderack_kick.bin`

Rebuild: `. ../env.sh && make` (needs `../libDaisy` built).
