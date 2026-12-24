#pragma once
// Conclave tests: an instrument to play offline, a counter of allocations, a click meter and a WAV writer.
#include "ConclaveDsp.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

inline std::atomic<bool> gWatch { false }; inline std::atomic<long> gAllocs { 0 };
#ifdef RIG_WATCH_NEW
void* operator new (std::size_t n) { if (gWatch) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { if (gWatch && p) ++gAllocs; std::free (p); }
void operator delete[] (void* p) noexcept { operator delete (p); }
void operator delete (void* p, std::size_t) noexcept { operator delete (p); }
void operator delete[] (void* p, std::size_t) noexcept { operator delete (p); }
void* operator new (std::size_t n, std::align_val_t a) { if (gWatch) ++gAllocs; return std::aligned_alloc ((std::size_t) a, (n + (std::size_t) a - 1) / (std::size_t) a * (std::size_t) a); }
void* operator new[] (std::size_t n, std::align_val_t a) { return operator new (n, a); }
void operator delete (void* p, std::align_val_t) noexcept { operator delete (p); }
void operator delete[] (void* p, std::align_val_t) noexcept { operator delete (p); }
void operator delete (void* p, std::size_t, std::align_val_t) noexcept { operator delete (p); }
void operator delete[] (void* p, std::size_t, std::align_val_t) noexcept { operator delete (p); }
#endif

namespace rig
{
    using namespace cnc;
    inline int fails = 0;
    #define CHECK(ok, ...) do { if (! (ok)) { ++rig::fails; std::printf ("  FAIL %s:%d  ", __FILE__ + std::string (__FILE__).rfind ('/') + 1, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

    // a sound for the engines that need one: two bars of a plucked, breathing tone made here
    inline std::shared_ptr<const Recording> recording()
    {
        static const auto rec = []
        {
            auto r = std::make_shared<Recording>(); r->name = "test"; r->sr = 48000; r->rootHz = 261.63; r->id = 0x1234; std::uint32_t n = 1;
            for (int i = 0; i < 96000; ++i)
            {
                const double t = i / 48000.0, e = std::exp (-0.6 * t) * std::min (1.0, i / 200.0); double x = 0; for (int k = 1; k < 14; ++k) x += std::sin (6.283185307 * 261.63 * k * t + k) * std::exp (-0.2 * k * (1 + t)) / k;
                n = n * 1664525u + 1013904223u; r->L.push_back ((float) (0.35 * e * (x + 0.04 * ((std::int32_t) n / 2147483648.0))));
            }
            return std::shared_ptr<const Recording> (r);
        }();
        return rec;
    }
    inline std::shared_ptr<const LayerData> layerData (int engine)
    {
        auto d = std::make_shared<LayerData>(); if (engine == eRelic || engine == eCodex || engine == eDust) d->sound = recording();
        if (engine == eWitness) { LayerData::Zone z; z.sound = recording(); d->zones.push_back (z); }
        for (int f = 0; f < 8; ++f) for (int i = 0; i < 64; ++i) d->drawn[(size_t) f][(size_t) i] = (float) (1 - 2 * std::fmod (i / 64.0 + 0.5, 1.0));
        return d;
    }

    // a pure sine that starts and stops softly: whatever clicks in a test is not the engine's doing
    template <unsigned Acc> struct Sine : Spirit
    {
        double sr = 48000, ph = 0; float g = 0, to = 0, v = 0; int q = 0;
        void prepare (double s, int) override { sr = s; }
        void start (const NoteInfo&, const LayerData*, std::uint32_t) override { ph = 0; g = 0; to = 0.25f; v = 0; q = 0; }
        void release() override {}
        void render (SpiritBlock& b) override
        { for (int i = 0; i < kBlock; ++i) { ph += b.pitchHz[i] / sr; ph -= std::floor (ph); g += (to - g) * 0.004f; float x = g * (float) std::sin (6.283185307 * ph + (b.fm ? b.fm[i] * 0.5 : 0)); if (b.excite) { v += (b.excite[i] - v) * 0.05f; x += 0.2f * v; } b.outL[i] = b.outR[i] = x; } }
        bool silent() const override { return false; }
        void view (SpiritView& w) const override { w.level = g; }
        unsigned accepts() const override { return Acc; }
        void bodyFilter (const float* in, float* out, int n) override { for (int i = 0; i < n; ++i) out[i] = in[i] * 0.7f; }
        void choke() override { to = 0; }
    };
    inline std::unique_ptr<Spirit> sines (int e) { if (e == eIdol) return std::make_unique<Sine<acStrike>>(); return std::make_unique<Sine<acStrike | acExcite | acFM | acBody>>(); }

    struct Rig
    {
        std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); State st; std::vector<float> h; std::vector<float> L, R; float peak = 0; bool finite = true, keep = true; double last[8] {};
        Rig() { d->loadSays = 0; h.resize (kNumParams); for (int i = 0; i < kNumParams; ++i) h[(size_t) i] = control (i).def; }
        void engine (int l, int e, bool data = true)
        {
            st.set (layerS (l, sEngine), (float) e); if (e < kEngines) for (int k = 0; k < kDials; ++k) h[(size_t) layerP (l, k)] = unwarp (kDial[e][k].def, kDial[e][k].lo, kDial[e][k].hi, kDial[e][k].centre);
            if (data && e < kEngines) d->setLayer (l, layerData (e));
        }
        void tie (int k, int from, int to, int kind, float amount, bool on = true)
        {
            st.tie[(size_t) k].from = (std::int8_t) from; st.tie[(size_t) k].to = (std::int8_t) to; st.tie[(size_t) k].kind = (std::int8_t) kind; h[(size_t) tieP (k, yOn)] = on; h[(size_t) tieP (k, yAmount)] = amount;
            h[(size_t) tieP (k, yThresh)] = tieDialDefault (kind, 0); st.set (tieS (k, zDial4), tieDialDefault (kind, 1)); st.set (tieS (k, zOwn), kTieOwnDef[kind]);
        }
        void push() { d->setState (st); d->setParams (h.data()); }
        void prepare (double sr = 48000) { push(); d->prepare (sr); d->service(); d->regenerate (7); d->setParams (h.data()); d->service(); }
        void run (int n) { double o[8]; for (int i = 0; i < n; ++i) { d->process (0, 0, o); for (int c = 0; c < 8; ++c) { finite = finite && std::isfinite (o[c]); last[c] = std::max (last[c], std::fabs (o[c])); } if (keep) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); } peak = std::max (peak, (float) std::max (std::fabs (o[0]), std::fabs (o[1]))); } }
        void on (int n, int v = 100, int ch = 1) { d->midiEvent (1, ch, n, v); }
        void off (int n, int ch = 1) { d->midiEvent (2, ch, n, 0); }
    };
    inline double rms (const std::vector<float>& x, size_t a, size_t b) { double s = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return b > a ? std::sqrt (s / (double) (b - a)) : 0; }
    // what is above 8 kHz: the loudest sample of it. A sine has none, a click does.
    inline double click (const std::vector<float>& x, size_t a, size_t b, double sr = 48000)
    {
        fgd::Biq f1, f2; f1.hp (sr, 8000, 0.54); f2.hp (sr, 8000, 1.31); double m = 0; const size_t s = a > 2000 ? a - 2000 : 0;
        for (size_t i = s; i < std::min (b, x.size()); ++i) { const double y = f2.run (f1.run (x[i])); if (i >= a) m = std::max (m, std::fabs (y)); }
        return m;
    }
    inline double db (double x) { return 20 * std::log10 (x + 1e-9); }
    inline void wav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr = 48000)
    {
        FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return; const std::uint32_t n = (std::uint32_t) l.size(), b = n * 4;
        auto u4 = [&] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u2 = [&] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
        std::fwrite ("RIFF", 1, 4, f); u4 (36 + b); std::fwrite ("WAVEfmt ", 1, 8, f); u4 (16); u2 (1); u2 (2); u4 ((std::uint32_t) sr); u4 ((std::uint32_t) sr * 4); u2 (4); u2 (16); std::fwrite ("data", 1, 4, f); u4 (b);
        for (std::uint32_t i = 0; i < n; ++i) { u2 ((std::uint16_t) (std::int16_t) std::lrint (std::max (-1.0f, std::min (1.0f, l[i])) * 32767)); u2 ((std::uint16_t) (std::int16_t) std::lrint (std::max (-1.0f, std::min (1.0f, r[i])) * 32767)); }
        std::fclose (f);
    }
    inline const char* const kKind[kTieKinds] = { "Strike", "Excite", "Vocode", "FM", "Ring", "Duck" };
}
