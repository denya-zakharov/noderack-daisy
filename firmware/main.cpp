// Daisy Seed firmware: same nr::Patch as the browser.
// Hardware mapping (would come from a board profile): Knob 1 = pot on A0 (pin D15) -> cutoff.
#include "daisy_seed.h"
#include "../core/nr_core.h"
using namespace daisy;

static DaisySeed hw;
static nr::Patch patch;
static float buf[256];

static void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
    patch.SetParamNorm(nr::P_CUTOFF, hw.adc.GetFloat(0)); // Knob 1
    patch.Process(buf, (int)size);
    for (size_t i = 0; i < size; i++) { out[0][i] = buf[i]; out[1][i] = buf[i]; }
}

int main(void) {
    hw.Init();
    hw.SetAudioBlockSize(48);
    AdcChannelConfig cfg;
    cfg.InitSingle(seed::A0);
    hw.adc.Init(&cfg, 1);
    hw.adc.Start();
    patch.Init(hw.AudioSampleRate());
    hw.StartAudio(AudioCallback);
    for (;;) {}
}
