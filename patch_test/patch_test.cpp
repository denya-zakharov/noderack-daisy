// Host test: read the patch block out of an exported firmware .bin and play it with the SAME PatchPlayer as the Daisy.
// usage: node patch_test.js <firmware.bin> <out.wav> [seconds] [clock|tap|stop|pots]
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>
#include "../core/nr_patch.h"
int main(int argc, char** argv) {
    if (argc < 3) { puts("usage: patch_test <firmware.bin> <out.wav> [seconds]"); return 1; }
    FILE* f = fopen(argv[1], "rb"); if (!f) { puts("cannot open bin"); return 1; }
    std::vector<unsigned char> b; int c; while ((c = fgetc(f)) != EOF) b.push_back((unsigned char)c); fclose(f);
    long at = -1; nr::PatchData p;
    for (size_t i = 0; i + sizeof p <= b.size(); i++)
        if (!memcmp(&b[i], "NRPATCH1", 8)) { memcpy(&p, &b[i], sizeof p); if (p.version == nr::kPatchVersion) { at = (long)i; break; } }
    if (at < 0) { puts("no patch block"); return 1; }
    printf("patch at %ld flags=%u bpm=%.1f div=%u pat=", at, p.flags, p.bpm, p.div);
    for (int i = 0; i < 16; i++) putchar(p.pat[i] ? 'x' : '.');
    printf(" lfo: target=%d shape=%u div=%d rate=%.2f depth=%.2f\nkick:", p.lfo_target, p.lfo_shape, p.lfo_div, p.lfo_rate, p.lfo_depth);
    for (int i = 0; i < nr::K_COUNT; i++) printf(" %s=%g", nr::kKickParams[i].id, p.kick[i]);
    printf(" out=%g\n", p.out_vol);
    static const char* TN[] = {"pitch","decay","sweep","drive","vol","shape","click","bend","tone","noise","fm","boom","outvol","bpm","lfo_rate","lfo_depth"};
    printf("hw: pots=%u", p.n_pots); for (int i = 0; i < p.n_pots && i < 12; i++) printf(" A%d->%s", i, p.pot_map[i] < 16 ? TN[p.pot_map[i]] : "-");
    printf(" | buttons=%u", p.n_btns); for (int i = 0; i < p.n_btns && i < 4; i++) printf(" b%d=%u", i, p.btn_fn[i]);
    printf(" | gate=%u\n", p.gate_fn);
    const char* mode = argc > 4 ? argv[4] : "";
    const float sr = 48000.f, secs = argc > 3 ? (float)atof(argv[3]) : 4.f; const int N = (int)(sr * secs);
    nr::PatchPlayer pl; pl.Init(p, sr);
    std::vector<short> pcm(N); float o[48]; int hits = 0; double e = 0, pk = 0;
    // modes: "clock" = 16 pulses per second into the gate jack (clock in); "tap" = taps 600 ms apart then play;
    //        "stop" = run/stop button pressed at 1 s; "pots" = every mapped pot turned to 1.0 at 1 s
    float cg[48]; int ms = 0;
    for (int i = 0; i < N; i += 48, ms++) {
        const float* ck = nullptr;
        if (!strcmp(mode, "clock")) { for (int k = 0; k < 48; k++) cg[k] = ((i + k) % 3000) < 1500 ? 1.f : 0.f; ck = cg; }
        if (!strcmp(mode, "tap") && ms % 600 == 0 && ms <= 1800) { pl.Tap(ms + 1); printf("tap @%dms -> bpm %.1f\n", ms, pl.p.bpm); }
        if (!strcmp(mode, "stop") && ms == 1000) { pl.Run(false); printf("stopped at 1s\n"); }
        if (!strcmp(mode, "pots") && ms == 1000) { for (int k = 0; k < p.n_pots; k++) if (p.pot_map[k] != nr::T_NONE) pl.SetTarget(p.pot_map[k], 1.f);
            printf("pots -> 1.0: bpm=%.1f out=%.2f lfo_rate=%.2f\n", pl.p.bpm, pl.p.out_vol, pl.p.lfo_rate); }
        hits += pl.Process(nullptr, ck, o, 48);
        for (int k = 0; k < 48 && i + k < N; k++) { float s = o[k] * 0.8f; s = s > 1 ? 1 : s < -1 ? -1 : s; pcm[i + k] = (short)(s * 32767); e += s * s; if (fabs(s) > pk) pk = fabs(s); } }
    printf("rendered %.1fs: hits=%d rms=%.3f peak=%.3f\n", secs, hits, sqrt(e / N), pk);
    FILE* w = fopen(argv[2], "wb"); int ds = N * 2, rs = 36 + ds, sri = 48000, br = 96000, fmt = 16; short one = 1, bps = 16, ba = 2;
    fwrite("RIFF", 1, 4, w); fwrite(&rs, 4, 1, w); fwrite("WAVEfmt ", 1, 8, w); fwrite(&fmt, 4, 1, w); fwrite(&one, 2, 1, w); fwrite(&one, 2, 1, w);
    fwrite(&sri, 4, 1, w); fwrite(&br, 4, 1, w); fwrite(&ba, 2, 1, w); fwrite(&bps, 2, 1, w); fwrite("data", 1, 4, w); fwrite(&ds, 4, 1, w);
    fwrite(pcm.data(), 2, N, w); fclose(w);
    return 0;
}
