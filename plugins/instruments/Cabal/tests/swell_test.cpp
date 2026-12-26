// Cabal: the swell from the hit (CabalSwell.h) and the band split round the effects (fx::BandSplit). Plain C++.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Cabal/Source -I plugins/instruments/Ashes/Source -I plugins/instruments/Gurdy/Source -I plugins/instruments/Forged/Source plugins/instruments/Cabal/tests/swell_test.cpp -o swell_test
//   ./swell_test [split | swell]      (no word = both; each part under a minute)
#include "../Source/CabalPresets.h"
#include "../Source/CabalSwell.h"
#include <cstdio>
#include <thread>
using namespace cnc; using vary::Sound; using vary::Clip; using vary::Score; using vary::Host;

static int failed = 0;
#define CHECK(x, what) do { if (! (x)) { ++failed; std::printf ("FAILED: %s\n", what); } } while (false)

static std::vector<std::unique_ptr<factory::Preset>> presets()
{
    std::vector<std::unique_ptr<factory::Preset>> o;
    for (const auto& q : factory::sources()) for (int i = 0; i < q.count; ++i) { auto p = std::make_unique<factory::Preset>(); factory::Reader (*p, q.kind, q.text[i]); o.push_back (std::move (p)); }
    return o;
}
static Sound soundOf (const factory::Preset& p) { Sound s = vary::plain(); for (int i = 0; i < kNumParams; ++i) s.host[(size_t) i] = p.host[(size_t) i]; s.st = p.st; return s; }
static vary::Setup setup() { vary::Setup u; u.sr = 48000; return u; }
static std::uint64_t hashOf (const std::vector<float>& L, const std::vector<float>& R, double)
{
    std::uint64_t h = 1469598103934665603ull; for (const auto* c : { &L, &R }) for (float v : *c) h = (h ^ (std::uint64_t) (std::int64_t) (v * 8388607.0f)) * 1099511628211ull; return h < 16 ? h + 16 : h;
}
static double rms (const Clip& c, double from, double to)
{
    const size_t a = (size_t) std::max (0.0, from * c.sr), b = std::min (c.size(), (size_t) std::max (0.0, to * c.sr)); double e = 0; if (b <= a) return 0;
    for (size_t i = a; i < b; ++i) e += 0.5 * (c.ch[0][i] * c.ch[0][i] + c.ch[1][i] * c.ch[1][i]); return std::sqrt (e / (double) (b - a));
}

//============================================================================== the split
static void split()
{
    // the three bands add up to the input: flat in level at every pitch, with the split low, high and both
    for (const auto& k : { std::pair<float, float> { 120, 20000 }, { 20, 4000 }, { 200, 3000 } })
    {
        float worst = 0;
        for (double hz : { 30.0, 60.0, 120.0, 200.0, 500.0, 1500.0, 3000.0, 4000.0, 9000.0 })
        {
            fx::BandSplit b; b.set (48000, k.first, k.second); double in = 0, out = 0; float x[kBlock], c[kBlock];
            for (int blk = 0; blk < 1500; ++blk) { for (int i = 0; i < kBlock; ++i) x[i] = (float) std::sin (6.283185307179586 * hz * (blk * kBlock + i) / 48000); float was[kBlock]; std::copy (x, x + kBlock, was); b.run (0, x, c, kBlock); if (blk > 700) for (int i = 0; i < kBlock; ++i) { in += was[i] * was[i]; const float y = x[i] + c[i]; out += y * y; } }
            worst = std::max (worst, (float) std::fabs (10 * std::log10 (out / in)));
        }
        std::printf ("split %.0f .. %.0f Hz: the bands add up to the input within %.3f dB\n", k.first, k.second, worst); CHECK (worst < 0.05f, "the split changes the level");
    }
    // how much of a 50 Hz sub reaches the effect with the split at 200 Hz
    { fx::BandSplit b; b.set (48000, 200, 20000); double in = 0, out = 0; float x[kBlock], c[kBlock];
      for (int blk = 0; blk < 1500; ++blk) { for (int i = 0; i < kBlock; ++i) x[i] = (float) std::sin (6.283185307179586 * 50.0 * (blk * kBlock + i) / 48000); float was[kBlock]; std::copy (x, x + kBlock, was); b.run (0, x, c, kBlock); if (blk > 700) for (int i = 0; i < kBlock; ++i) { in += was[i] * was[i]; out += x[i] * x[i]; } }
      std::printf ("a 50 Hz sine with Clean below 200 Hz: %.1f dB of it reaches the effect\n", 10 * std::log10 (out / in)); CHECK (10 * std::log10 (out / in) < -40, "the sub still reaches the effect"); }

    // in the chain: every effect, on a whole preset, stereo and 7.1. A split at rest (20, 20000) is bit for bit as before; on, it stays finite and sane
    const auto list = presets(); const factory::Preset* base = nullptr; for (const auto& p : list) if (p->name == "Timber Crash") base = p.get(); if (base == nullptr) base = list.front().get();
    auto run = [&] (int f, float low, float high, int lane, sk::OutMode mode, Clip& c)
    {
        Sound s = soundOf (*base); s.host[(size_t) fxOn (f)] = 1; if (f == xDrive) s.host[(size_t) fxP (f, 0)] = 18; s.st.set (fxS (f, vLane), (float) lane); if (lane != 0) s.host[(size_t) (lane == 1 ? pSendA : pSendB)] = 0;
        s.st.set (fxS (f, vLow), low); s.st.set (fxS (f, vHigh), high); auto u = setup(); u.mode = mode; vary::Renderer r; return r.render (s, Score::notes ({ 60 }, 1.0, 100, 1.0), u, c);
    };
    static const char* const name[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };
    std::vector<std::thread> t; std::atomic<int> next { 0 }; std::vector<std::string> line (kFx * 2);
    auto one = [&] (int f, int lane)
    {
        Clip off, again, on; if (! run (f, 20, 20000, lane, sk::OutMode::stereo, off) || ! run (f, 20, 20000, lane, sk::OutMode::stereo, again) || ! run (f, 150, 6000, lane, sk::OutMode::stereo, on)) { CHECK (false, "a render with a split failed"); return; }
        double top = 0, d = 0; for (size_t i = 0; i < on.size(); ++i) { top = std::max (top, (double) std::fabs (on.ch[0][i])); if (i < off.size()) d += std::pow (on.ch[0][i] - off.ch[0][i], 2.0); }
        CHECK (off.ch == again.ch, "the same render twice differs"); CHECK (top < 1.0, "a split goes over full scale"); if (f == xEq) CHECK (on.ch == off.ch, "EQ has no split, yet it changed");
        char buf[160]; std::snprintf (buf, sizeof buf, "%-11s %s  peak %.2f, differs by %.1f dB of the sound", name[f], lane == 0 ? "main  " : "send A", top, d > 0 ? 10 * std::log10 (d / (double) on.size()) - 20 * std::log10 (rms (on, 0, on.seconds()) + 1e-12) : -999.0); line[(size_t) (f * 2 + lane)] = buf;
    };
    for (int w = 0; w < 3; ++w) t.emplace_back ([&] { for (int i; (i = next++) < kFx * 2;) one (i / 2, i % 2); });
    for (auto& x : t) x.join(); for (const auto& l : line) std::printf ("%s\n", l.c_str());
    Clip sur; CHECK (run (xReverb, 200, 20000, 0, sk::OutMode::surround71, sur), "7.1 with a split failed"); CHECK (run (xDrive, 200, 5000, 2, sk::OutMode::surround71, sur), "7.1 send with a split failed");
}

//============================================================================== the swell
static void swells()
{
    const auto list = presets(); vary::Renderer r; const auto u = setup(); int made = 0, refused = 0;
    const char* want[] = { "Timber Crash", nullptr };
    std::vector<const factory::Preset*> pick; for (const auto& p : list) if (p->name == want[0]) pick.push_back (p.get());
    for (size_t i = 3; i < list.size() && pick.size() < 14; i += 13) pick.push_back (list[i].get());
    for (const auto* p : pick)
    {
        const Sound s = soundOf (*p); const float seconds = 1.5f;
        const auto m = swell::make (r, s, seconds, u, hashOf);
        if (! m.ok) { ++refused; std::printf ("%-28s no swell: %s\n", p->name.c_str(), m.why.c_str()); CHECK (! m.why.empty(), "a refusal without a reason"); continue; }
        ++made;
        auto get = [&m] (int c) { return m.sound.get (c); }; const float hit = (float) marks::hitSeconds (get, m.sound.st, u.bpm);
        CHECK (std::fabs (hit - m.hitAt) < 0.01f, "the hit is not where it should be");
        CHECK (swell::has (m.sound), "the swell is not there");
        { int a = 0, b = 0; for (int l = 0; l < kLayers; ++l) { a += s.used (l); b += m.sound.used (l); } CHECK (a == b, "the swell took a layer"); }

        // a short tap still reaches the hit
        Clip tap; CHECK (r.render (m.sound, Score::notes ({ 60 }, 0.05, 100, 6), u, tap), "render failed");
        Clip plain; r.render (s, Score::notes ({ 60 }, 0.05, 100, 6), u, plain);
        const double h0 = hit - seconds, after = rms (tap, hit, hit + 0.4), before = rms (plain, h0, h0 + 0.4);
        // the swell rises: the last tenth before the hit is louder than a tenth in its middle
        Clip held; r.render (m.sound, Score::notes ({ 60 }, hit + 1, 100, 2), u, held);
        const double mid = rms (held, h0 + 0.6, h0 + 0.7), last = rms (held, hit - 0.11, hit - 0.01);
        std::printf ("%-28s hit %.2f s, swell level %.1f dB; before the hit %.1f -> %.1f dB; hit after a tap %.1f dB (was %.1f)\n", p->name.c_str(), hit, m.sound.get (glob (uSwellLevel)),
                     vary::dB (mid), vary::dB (last), vary::dB (after), vary::dB (before));
        CHECK (after > 0.5 * before, "the hit is lost after a tap");

        // saved and read again it is still there
        { State st; const auto t = text::write (m.sound.st, false, m.sound.host.data()); Host h {}; for (int i = 0; i < kNumParams; ++i) h[(size_t) i] = control (i).def; text::read (t, st, h.data()); CHECK (st.swellSound == m.sound.st.swellSound, "the swell is not saved"); }
        { Sound alone = m.sound; for (int l = 0; l < kLayers; ++l) alone.host[(size_t) layerP (l, lMute)] = 1; alone.st.gesture.on = false; for (int g : { uWeight, uRoom, uWidth, uEpic, uBass }) alone.st.set (glob (g), 0);
          Clip sw; r.render (alone, Score::notes ({ 60 }, hit + 0.5, 100, 1), u, sw); const double a = rms (sw, hit - 0.9, hit - 0.7), b = rms (sw, hit - 0.2, hit - 0.01), c = rms (sw, hit + 0.05, hit + 0.25);
          CHECK (b > 2 * a, "the swell does not rise into the hit"); CHECK (c < 0.1 * b, "the swell goes on past the hit"); if (! (b > 2 * a && c < 0.1 * b)) std::printf ("  %s alone: %.1f %.1f %.1f\n", p->name.c_str(), vary::dB (a), vary::dB (b), vary::dB (c)); }
        // making it again replaces it, and taking it out puts everything back
        const auto again = swell::make (r, m.sound, seconds, u, hashOf); CHECK (again.ok && again.rec->id == m.rec->id, "made again it is not the same");
        if (again.ok) for (int c = 0; c < kNumControls; ++c) if (std::fabs (again.sound.get (c) - m.sound.get (c)) > 0.05f) { CHECK (false, "made again a setting moved"); std::printf ("  %s\n", control (c).id); break; }
        Sound back = m.sound; CHECK (swell::remove (back, u.bpm), "no swell to remove");
        for (int c = 0; c < kNumControls; ++c)
            if (std::fabs (back.get (c) - s.get (c)) > 1.0e-4f) { CHECK (false, "taking it out leaves a setting moved"); std::printf ("  %s %g %g\n", control (c).id, back.get (c), s.get (c)); break; }
        CHECK (back.st.gesture.on == s.st.gesture.on && std::fabs (back.st.gesture.seconds - s.st.gesture.seconds) < 1.0e-4f && back.st.gesture.level.n == s.st.gesture.level.n && back.st.gesture.pitch.n == s.st.gesture.pitch.n, "the gesture did not come back");
    }
    std::printf ("%d swells made, %d refused\n", made, refused); CHECK (made >= 8, "too few presets take a swell");
}

int main (int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (what.empty() || what == "split") split();
    if (what.empty() || what == "swell") swells();
    std::printf (failed == 0 ? "all passed\n" : "%d failed\n", failed); return failed == 0 ? 0 : 1;
}
