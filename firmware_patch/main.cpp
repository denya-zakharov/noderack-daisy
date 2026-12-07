// Node Rack Patch — template firmware for a bare Daisy Seed.
// The browser exports a patch by writing PatchData (core/nr_patch.h) into this .bin over kPatch below:
// tempo -> beats -> kick -> speakers, plus one wobble on a kick knob. DSP = core/nr_kick.h, the same file the browser runs.
//
// v2: the patch also says what is soldered to this Seed (the "My Daisy" panel in the browser):
//   pots     A0..A<n-1>, each moves one mapped parameter (pickup: the exported value plays until you turn that pot)
//   buttons  D7, D9, D10, D11 — hit / play-stop / tap tempo / mute
//   gate     D8 (3.3 V) — hit / clock in (one step per pulse) / reset to step 1
// Audio OUT L/R. LED flashes on every hit. Wiring: see WIRING.md next to this file.
#include "daisy_seed.h"
#include "../core/nr_patch.h"
using namespace daisy;

// The patch block the browser overwrites. Default content = plain 4/4 kick at 110 bpm, classic 12-pot wiring
// (same as nr::DefaultPatch()). volatile + used: always read from flash at run time, never folded into code.
extern "C" __attribute__((used, aligned(4))) const volatile nr::PatchData kPatch = {
    {'N', 'R', 'P', 'A', 'T', 'C', 'H', '1'}, nr::kPatchVersion, nr::PF_SEQ | nr::PF_KICK,
    {50.f, 0.45f, 0.55f, 0.2f, 1.f, 0.f, 0.5f, 0.035f, 20000.f, 0.f, 0.f, 0.f},
    0.7f, 110.f, 6,
    {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0},
    0, -1, -1, 0.5f, 1.f,
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, 12, 1, nr::GF_HIT, 0,
    {nr::BF_HIT, nr::BF_RUN, nr::BF_TAP, nr::BF_MUTE},
    {}};

static DaisySeed       hw;
static nr::PatchPlayer player;
static nr::PatchData   P;
static Switch          button[nr::kMaxButtons];
static GPIO            gate;
static int             nPots = 0, nBtns = 0;
static float           pot[nr::kMaxPots], pot0[nr::kMaxPots];
static bool            took[nr::kMaxPots], gatePrev = false;
static float           hbuf[256], cbuf[256], obuf[256];
static volatile uint32_t hits = 0;

static void AudioCallback(AudioHandle::InputBuffer, AudioHandle::OutputBuffer out, size_t size) {
    for (int i = 0; i < nPots; i++) {
        const uint8_t t = P.pot_map[i]; if (t == nr::T_NONE) continue;
        pot[i] += 0.05f * (hw.adc.GetFloat(i) - pot[i]);
        if (!took[i] && fabsf(pot[i] - pot0[i]) > 0.04f) took[i] = true;   // pickup: moved -> this pot rules now
        if (took[i]) player.SetTarget(t, pot[i]);
    }
    bool hit = false;
    for (int b = 0; b < nBtns; b++) {
        button[b].Debounce();
        switch (P.btn_fn[b]) {
            case nr::BF_HIT:  hit |= button[b].Pressed(); break;
            case nr::BF_RUN:  if (button[b].RisingEdge()) player.Run(!player.running); break;
            case nr::BF_TAP:  if (button[b].RisingEdge()) player.Tap(System::GetNow()); break;
            case nr::BF_MUTE: if (button[b].RisingEdge()) player.muted = !player.muted; break;
        }
    }
    const bool g = P.gate_fn != nr::GF_OFF && gate.Read();
    if (P.gate_fn == nr::GF_HIT) hit |= g;
    if (P.gate_fn == nr::GF_RESET && g && !gatePrev) player.Reset();
    gatePrev = g;
    for (size_t i = 0; i < size; i++) { hbuf[i] = hit ? 1.f : 0.f; cbuf[i] = g ? 1.f : 0.f; }
    hits += player.Process(hbuf, P.gate_fn == nr::GF_CLOCK ? cbuf : nullptr, obuf, (int)size);
    for (size_t i = 0; i < size; i++) {
        float s = obuf[i] * 0.8f;
        s = s > 1.f ? 1.f : (s < -1.f ? -1.f : s);
        out[0][i] = s; out[1][i] = s;
    }
}

int main(void) {
    hw.Init();
    hw.SetAudioBlockSize(48);
    hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);

    // copy the patch out of flash byte by byte (volatile), fall back to the default if it is not a valid block
    const volatile uint8_t* src = reinterpret_cast<const volatile uint8_t*>(&kPatch);
    uint8_t* dst = reinterpret_cast<uint8_t*>(&P);
    for (size_t i = 0; i < sizeof P; i++) dst[i] = src[i];
    if (P.version != nr::kPatchVersion) P = nr::DefaultPatch();
    nPots = P.n_pots > nr::kMaxPots ? nr::kMaxPots : P.n_pots;
    nBtns = P.n_btns > nr::kMaxButtons ? nr::kMaxButtons : P.n_btns;

    // only the pots that are really there: unconnected ADC pins float and would grab parameters
    if (nPots > 0) {
        AdcChannelConfig cfg[nr::kMaxPots];
        const Pin pins[nr::kMaxPots] = {seed::A0, seed::A1, seed::A2, seed::A3, seed::A4, seed::A5,
                                        seed::A6, seed::A7, seed::A8, seed::A9, seed::A10, seed::A11};
        for (int i = 0; i < nPots; i++) cfg[i].InitSingle(pins[i]);
        hw.adc.Init(cfg, nPots);
        hw.adc.Start();
        System::Delay(5);
        for (int i = 0; i < nPots; i++) { pot[i] = pot0[i] = hw.adc.GetFloat(i); took[i] = false; }
    }

    const Pin bpins[nr::kMaxButtons] = {seed::D7, seed::D9, seed::D10, seed::D11};
    for (int b = 0; b < nBtns; b++) button[b].Init(bpins[b], hw.AudioCallbackRate());
    if (P.gate_fn != nr::GF_OFF) gate.Init(seed::D8, GPIO::Mode::INPUT, GPIO::Pull::PULLDOWN);

    player.Init(P, hw.AudioSampleRate());
    hw.StartAudio(AudioCallback);

    uint32_t seen = 0, led_until = 0;
    for (;;) {
        const uint32_t now = System::GetNow();
        if (hits != seen) { seen = hits; led_until = now + 60; }
        hw.SetLed(now < led_until);
    }
}
