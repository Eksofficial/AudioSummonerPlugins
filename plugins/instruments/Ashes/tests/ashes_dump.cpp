// Prints a hash of what the engine plays for every method, a spread of settings and MIDI, and every preset of 0.5.x, with Afterimage off.
// Used by old_identity.sh, which builds it against the engine before Afterimage and against this one: the two lists must be the same.
#include "AshesDsp.h"
#include <cstdio>
#include <memory>
#include <vector>
using namespace ash;

static void play (const char* what, const std::vector<float>& p, double sr, bool input)
{
    auto d = std::make_unique<Dsp>(); d->prepare (sr); d->regenerate (7); d->setParams (p.data());
    std::uint64_t h = 1469598103934665603ull; double out[8], e = 0; sk::Rng r; r.seed (3);
    const int n = (int) (sr * 1.6);
    for (int i = 0; i < n; ++i)
    {
        if (i == 100) for (int k : { 48, 55, 62 }) d->midiEvent (1, 1, k, 90 + k / 8);
        if (i == n / 4) d->midiEvent (4, 1, 1, 60);
        if (i == n / 3) { d->midiEvent (4, 1, 64, 127); d->midiEvent (2, 1, 48, 0); d->midiEvent (5, 1, 8192, 0); }
        if (i == n / 2) d->midiEvent (4, 1, 64, 0);
        if (i == n * 5 / 8) { d->midiEvent (2, 1, 55, 0); d->event (3, 60, 100, 0); d->event (5, 0.4f, 0, 0); }
        if (i == n * 3 / 4) { d->event (4, 60, 0, 0); d->event (6, 0, 0, 0); d->midiEvent (3, 1, 0, 0); }
        if ((i & 63) == 0) d->setParams (p.data());
        d->process (input ? r.bip() : 0.0, input ? r.bip() : 0.0, out);
        for (int c = 0; c < 8; ++c) { std::uint64_t b; std::memcpy (&b, &out[c], 8); h = (h ^ b) * 1099511628211ull; }
        e += out[0] * out[0];
    }
    std::printf ("%-28s %.0f in%d %016llx rms %.5f latency %d\n", what, sr, (int) input, (unsigned long long) h, std::sqrt (e / n), d->getLatencySamples());
}

int main()
{
    std::vector<float> def (kNumParams); for (int i = 0; i < kNumParams; ++i) def[(size_t) i] = kParams[i].def;
    for (double sr : { 44100.0, 96000.0 })
        for (int m = 0; m < kMethods; ++m) { auto p = def; p[pMethod] = (float) m; p[pMono] = (float) (m & 1); play (kMethodChoices[m], p, sr, true); }
    for (int k = 0; k < 24; ++k) play (presets()[(size_t) k].name, sk::presetValues (presets()[(size_t) k], kParams, kNumParams), 48000.0, (k & 1) != 0);
}
