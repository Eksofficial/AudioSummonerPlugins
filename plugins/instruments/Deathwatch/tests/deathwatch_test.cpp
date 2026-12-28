// Offline test of Deathwatch's engine (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Deathwatch/Source
//       plugins/instruments/Deathwatch/tests/deathwatch_test.cpp -o /tmp/dw && /tmp/dw
// `dw --patterns` writes every preset's holes for four passes, to compare with reference/reference.js.

#include "DeathwatchRender.h"
#include <chrono>
#include <cstdio>
#include <memory>

using namespace dw;

static int fails = 0;
static void check (bool ok, const char* what) { if (! ok) { ++fails; std::printf ("FAIL: %s\n", what); } }

struct Run { std::vector<float> out; float peak = 0.0f, rmsDb = -200.0f; int bad = 0; unsigned taps = 0; };

static Run run (Dsp& d, const std::vector<float>& v, double sr, double seconds, bool host, double bpm, int channels = 2)
{
    Run r;
    const int n = (int) (sr * seconds), block = 256;
    r.out.reserve ((size_t) (n * channels));
    double sum = 0.0, ppq = 0.0;
    for (int at = 0; at < n; at += block)
    {
        d.setTransport (bpm, ppq, host);
        d.setParams (v.data());
        for (int i = 0; i < std::min (block, n - at); ++i)
        {
            double o[8];
            d.process (0.0, 0.0, o);
            for (int c = 0; c < channels; ++c)
            {
                if (! std::isfinite (o[c])) ++r.bad;
                r.peak = std::max (r.peak, (float) std::abs (o[c]));
                sum += o[c] * o[c];
                r.out.push_back ((float) o[c]);
            }
        }
        ppq += bpm / 60.0 * std::min (block, n - at) / sr;
    }
    Dsp::View view;
    d.fillView (view);
    for (auto& b : view.b) r.taps += b.taps;
    r.rmsDb = (float) (10.0 * std::log10 (sum / std::max<size_t> (1, r.out.size()) + 1.0e-20));
    return r;
}

static std::unique_ptr<Dsp> fresh (const std::vector<float>& v, double sr)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (sr);
    d->setParams (v.data());
    return d;
}

static std::vector<float> values (int preset) { return sk::presetValues (presets()[(size_t) preset], kParams, kNumParams); }

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "--patterns")
    {
        for (int p = 0; p < 6; ++p)                  // the six nests the prototype had
        {
            const auto v = values (p);
            auto d = fresh (v, 48000.0);
            for (int pass = 0; pass < 4; ++pass)
                for (int bi = 0; bi < kBeetles; ++bi)
                {
                    Ring32 r;
                    d->holes (bi, pass, r);
                    std::printf ("%s|%d|%d|", presets()[(size_t) p].name, pass, bi);
                    for (int i = 0; i < d->settings().b[(size_t) bi].loop; ++i)
                    {
                        const Hit& h = r[(size_t) i];
                        if (h.on) std::printf ("%d:%d:%d:%d:%d:%.3f ", i, (int) h.burst, (int) h.gap, (int) h.pick, h.answer ? 1 : 0, (double) h.vel);
                    }
                    std::printf ("\n");
                }
        }
        return 0;
    }

    // every preset: sound, no bad samples, sensible level, and it repeats exactly
    for (double sr : { 48000.0, 96000.0 })
    {
        double seconds = 0.0, spent = 0.0;
        for (int p = 0; p < (int) presets().size(); ++p)
        {
            const auto v = values (p);
            const double bpm = v[pTempo], dur = 8.0 * 240.0 / bpm;
            auto a = fresh (v, sr);
            const auto t0 = std::chrono::steady_clock::now();
            const Run x = run (*a, v, sr, dur, true, bpm);
            spent += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            seconds += dur;
            auto b = fresh (v, sr);
            const Run y = run (*b, v, sr, dur, true, bpm);
            const bool same = x.out == y.out;
            check (x.bad == 0, "bad samples");
            check (x.taps > 0, "silent preset");
            check (x.peak <= 1.0f, "over full scale");
            check (same, "does not repeat");
            if (sr == 48000.0)
                std::printf ("%-16s taps %4u  peak %.2f  rms %6.1f dB  repeats %s\n", presets()[(size_t) p].name, x.taps, x.peak, x.rmsDb, same ? "yes" : "NO");
        }
        std::printf ("CPU at %.0f Hz: %.2f %% of one core over all presets\n", sr, 100.0 * spent / seconds);
    }

    // a restart (Lock Randomness) keeps the holes and the sigil and plays the same
    {
        auto v = values (5);
        auto d = fresh (v, 48000.0);
        Saved made; setHole (made, 0, (int) v[beetleParam (0, bSeed)], 3, true);
        d->loadExtra (savedText (made)); d->setParams (v.data());
        const std::string saved = d->saveExtra();
        Dsp clean; clean.prepare (48000.0);
        *d = clean;
        check (d->saveExtra() == saved && ! saved.empty(), "restart lost the holes");
    }
    // holes and sigil: saved, restored, and tied to the seed they were made on
    {
        auto v = values (0);
        auto d = fresh (v, 48000.0);
        Ring32 before, after;
        d->holes (0, 0, before);
        int empty = 0; while (before[(size_t) empty].on) ++empty;
        Saved made; setHole (made, 0, (int) v[beetleParam (0, bSeed)], empty, true);
        d->loadExtra (savedText (made)); d->setParams (v.data());
        d->holes (0, 0, after);
        check (after[(size_t) empty].on, "bored hole missing");
        std::string text = d->saveExtra() + " s:";
        for (int i = 0; i < kSigilSaved; ++i) text += (i ? "," : "") + std::to_string ((i % 16) * 12 - 90);
        auto e = fresh (v, 48000.0);
        check (e->loadExtra (text), "state refused");
        e->setParams (v.data());
        e->holes (0, 0, after);
        check (after[(size_t) empty].on, "bored hole not restored");
        check (e->saveExtra() == text, "state changed by a round trip");
        auto w = v; w[(size_t) beetleParam (0, bSeed)] = 999.0f;
        e->setParams (w.data());
        Ring32 other; e->holes (0, 0, other);
        const auto clean = fresh (w, 48000.0); Ring32 plain; clean->holes (0, 0, plain);
        check (other[(size_t) empty].on == plain[(size_t) empty].on, "hole followed to another seed");
        e->setParams (v.data()); e->holes (0, 0, after);
        check (after[(size_t) empty].on, "hole lost after undoing the seed");
        for (const char* junk : { "", "dw1 h:9,9,9,9", "dw1 h:x", "dw1 s:1,2,3", "nonsense", "dw1 h:0,-4,1,1" })
        {
            auto j = fresh (v, 48000.0);
            j->loadExtra (junk); j->setParams (v.data());
            check (run (*j, v, 48000.0, 0.5, true, 120.0).bad == 0, "junk state");
        }
    }
    // your own sound: cut into bites, played, survives a sample-rate change of nothing
    {
        auto v = values (0);
        for (int i = 0; i < kBeetles; ++i) v[(size_t) beetleParam (i, bFood)] = fOwn;
        auto d = fresh (v, 48000.0);
        const int cap = d->memSlotCap();
        XorShift r (5);
        for (int i = 0; i < 96000; ++i) d->memAudio()[(size_t) i] = (float) ((r() - 0.5) * std::exp (-(i % 8000) / 900.0));
        d->memMeta()[0] = 96000.0f; d->memMeta()[2] = 1.0f;
        for (int i = 0; i < 100; ++i) d->memAudio()[(size_t) (cap + i)] = 0.0f;      // a tiny silent one
        d->memMeta()[3] = 100.0f; d->memMeta()[5] = 1.0f;
        d->memorySwapped();
        check (d->numSlices (0) >= 8, "too few bites");
        check (d->numSlices (1) == 0, "silence was cut into bites");
        const Run x = run (*d, v, 48000.0, 6.0, true, 104.0);
        check (x.bad == 0 && x.taps > 0 && x.peak <= 1.0f, "own sound");
    }
    // the clock: still when stopped, runs with Run or a held note, omen knocks, jumps
    {
        auto v = values (0);
        auto d = fresh (v, 48000.0);
        check (run (*d, v, 48000.0, 1.0, false, 120.0).taps == 0, "ran while stopped");
        v[pRun] = 1.0f;
        check (run (*d, v, 48000.0, 2.0, false, 120.0).taps > 0, "Run does not run");
        v[pRun] = 0.0f; v[pStart] = startNote;
        auto n = fresh (v, 48000.0);
        check (run (*n, v, 48000.0, 1.0, true, 120.0).taps == 0, "played without a note");
        n->midiEvent (1, 1, 60, 100);
        check (run (*n, v, 48000.0, 2.0, false, 120.0).taps > 0, "a note does not start it");
        n->midiEvent (2, 1, 60, 0);
        const unsigned after = run (*n, v, 48000.0, 1.0, false, 120.0).taps;
        check (run (*n, v, 48000.0, 1.0, false, 120.0).taps == after, "kept going after the note");
        auto k = fresh (values (0), 48000.0);
        k->command (cmdKnock);
        const auto kv = values (0);
        check (run (*k, kv, 48000.0, 2.0, false, 120.0).taps == 3, "three knocks");
        auto o = values (0); o[pOmen] = 1.0f;
        auto od = fresh (o, 48000.0);
        run (*od, o, 48000.0, 8.0, true, 120.0);
        Dsp::View view; od->fillView (view);
        check (view.knocks == 3, "omen knocks");
    }
    // surround, and every control at both ends
    for (auto mode : { sk::OutMode::surround51, sk::OutMode::surround71, sk::OutMode::binaural })
    {
        auto v = values (5); v[pSpread] = 100.0f;
        auto d = fresh (v, 48000.0);
        d->setOutput (mode, 0.5);
        const int ch = mode == sk::OutMode::binaural ? 2 : mode == sk::OutMode::surround51 ? 6 : 8;
        const Run x = run (*d, v, 48000.0, 4.0, true, 136.0, ch);
        check (x.bad == 0 && x.peak <= 1.0f && x.taps > 0, "surround");
        if (ch > 2)
        {
            double back = 0.0;
            for (size_t i = 0; i + (size_t) ch <= x.out.size(); i += (size_t) ch) back += std::abs (x.out[i + 4]) + std::abs (x.out[i + 5]);
            check (back > 1.0, "nothing behind");
        }
    }
    for (int end = 0; end < 2; ++end)
    {
        std::vector<float> v ((size_t) kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = end ? kParams[i].hi : kParams[i].lo;
        v[pRun] = 1.0f; v[pStart] = startTransport;
        for (double sr : { 22050.0, 48000.0, 192000.0 })
        {
            auto d = fresh (v, sr);
            const Run x = run (*d, v, sr, 3.0, true, end ? 300.0 : 30.0);
            check (x.bad == 0 && x.peak <= 1.0f, "extremes");
        }
    }
    // stir moves one hole at a time; the MIDI file and the loop
    {
        auto v = values (0);
        auto d = fresh (v, 48000.0);
        Ring32 a, b;
        d->holes (0, 0, a);
        v[(size_t) beetleParam (0, bStir)] = 1.0f;
        d->setParams (v.data());
        d->holes (0, 0, b);
        int changed = 0, na = 0, nb = 0;
        for (int i = 0; i < 16; ++i) { changed += a[(size_t) i].on != b[(size_t) i].on; na += a[(size_t) i].on; nb += b[(size_t) i].on; }
        check (changed == 2 && na == nb, "stir moves one hole");

        for (int p = 0; p < (int) presets().size(); ++p)
        {
            const auto w = values (p);
            const auto m = midiBytes (w, "dw1", w[pTempo]);
            size_t i = 22; long ticks = 0; int on = 0, off = 0; bool end = false;
            auto var = [&] { long x = 0; while (i < m.size()) { const int c = m[i++]; x = (x << 7) | (c & 0x7f); if (! (c & 0x80)) break; } return x; };
            while (i < m.size() && ! end)
            {
                ticks += var();
                const int st = m[i++];
                if (st == 0xff) { const int type = m[i++]; const long len = var(); i += (size_t) len; end = type == 0x2f; }
                else { if (st == 0x90) ++on; else ++off; i += 2; }
            }
            check (end && i == m.size() && on == off && on > 0, "MIDI file");
            check (ticks == exportBars (w) * 1920L, "MIDI length");
        }
        LoopJob j;
        j.params = values (0); j.bpm = 104.0;
        const auto x = renderLoop (j);
        check ((long) x.size() == 2 * std::lround (4 * 240.0 / 104.0 * 48000.0), "loop length");
        float peak = 0.0f; for (float s : x) peak = std::max (peak, std::abs (s));
        check (peak > 0.1f && peak <= 1.0f, "loop level");
        check (renderLoop (j) == x, "loop does not repeat");
        j.mode = sk::OutMode::surround71;
        check (renderLoop (j).size() == x.size() * 4, "surround loop");
    }
    std::printf (fails == 0 ? "All checks passed.\n" : "%d checks FAILED.\n", fails);
    return fails == 0 ? 0 : 1;
}
