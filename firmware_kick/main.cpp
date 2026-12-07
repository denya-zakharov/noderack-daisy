// Node Rack Kick — standalone firmware for a bare Daisy Seed.
// DSP = core/nr_kick.h, the SAME file the browser runs as WASM.
//
// Wiring (see WIRING.md):
//   12 pots (10k lin): wiper -> A0..A11, ends -> 3V3A (pin 21) and AGND (pin 20)
//     A0 pitch  A1 length  A2 punch  A3 drive  A4 volume  A5 shape  A6 click  A7 bend  A8 tone  A9 noise  A10 fm  A11 boom
//   Button (to DGND): D7  — tap to hit
//   Gate in (3.3 V logic! divide Eurorack gates): D8 — rising edge hits
//   Audio out: OUT L (pin 18) / OUT R (pin 19), ref AGND
//   On-board LED flashes on every hit.
#include "daisy_seed.h"
#include "../core/nr_kick.h"
using namespace daisy;

static DaisySeed hw;
static nr::Kick  kick;
static Switch    button;
static GPIO      gate;
static float     knob[nr::K_COUNT];
static float     gbuf[256], obuf[256];
static volatile uint32_t hits = 0;

static void AudioCallback(AudioHandle::InputBuffer, AudioHandle::OutputBuffer out, size_t size) {
    // knobs: smooth ADC (one-pole) and map 0..1 -> value with the same curves as the UI
    for (int i = 0; i < nr::K_COUNT; i++) knob[i] += 0.05f * (hw.adc.GetFloat(i) - knob[i]);
    kick.pitch = nr::KickFromKnob(nr::K_PITCH, knob[nr::K_PITCH]);
    kick.decay = nr::KickFromKnob(nr::K_DECAY, knob[nr::K_DECAY]);
    kick.sweep = nr::KickFromKnob(nr::K_SWEEP, knob[nr::K_SWEEP]);
    kick.drive = nr::KickFromKnob(nr::K_DRIVE, knob[nr::K_DRIVE]);
    kick.shape = nr::KickFromKnob(nr::K_SHAPE, knob[nr::K_SHAPE]);
    kick.click = nr::KickFromKnob(nr::K_CLICK, knob[nr::K_CLICK]);
    kick.bend  = nr::KickFromKnob(nr::K_BEND,  knob[nr::K_BEND]);
    kick.tone  = nr::KickFromKnob(nr::K_TONE,  knob[nr::K_TONE]);
    kick.noise = nr::KickFromKnob(nr::K_NOISE, knob[nr::K_NOISE]);
    kick.fm    = nr::KickFromKnob(nr::K_FM,    knob[nr::K_FM]);
    kick.boom  = nr::KickFromKnob(nr::K_BOOM,  knob[nr::K_BOOM]);
    const float vol = nr::KickFromKnob(nr::K_VOL, knob[nr::K_VOL]);

    // trigger: button or gate held high for the block; the kick itself fires on the rising edge
    button.Debounce();
    const bool g  = gate.Read();
    const bool on = button.Pressed() || g;
    for (size_t i = 0; i < size; i++) gbuf[i] = on ? 1.f : 0.f;

    hits += kick.Process(gbuf, obuf, (int)size);
    for (size_t i = 0; i < size; i++) {
        float s = obuf[i] * vol * 0.8f;          // headroom for the codec
        s = s > 1.f ? 1.f : (s < -1.f ? -1.f : s);
        out[0][i] = s; out[1][i] = s;
    }
}

int main(void) {
    hw.Init();
    hw.SetAudioBlockSize(48);                    // 1 ms blocks at 48 kHz
    hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

    AdcChannelConfig cfg[nr::K_COUNT];
    const Pin pins[nr::K_COUNT] = {seed::A0, seed::A1, seed::A2, seed::A3, seed::A4, seed::A5, seed::A6, seed::A7, seed::A8, seed::A9, seed::A10, seed::A11};
    for (int i = 0; i < nr::K_COUNT; i++) cfg[i].InitSingle(pins[i]);
    hw.adc.Init(cfg, nr::K_COUNT);
    hw.adc.Start();
    // start from the current knob positions (no glide on power-up)
    for (int i = 0; i < nr::K_COUNT; i++) knob[i] = hw.adc.GetFloat(i);

    button.Init(seed::D7, hw.AudioCallbackRate());
    gate.Init(seed::D8, GPIO::Mode::INPUT, GPIO::Pull::PULLDOWN);

    kick.Init(hw.AudioSampleRate());
    hw.StartAudio(AudioCallback);

    uint32_t seen = 0, led_until = 0;
    for (;;) {
        const uint32_t now = System::GetNow();
        if (hits != seen) { seen = hits; led_until = now + 60; }
        hw.SetLed(now < led_until);
    }
}
