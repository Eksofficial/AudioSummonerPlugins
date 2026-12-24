// Conclave: one sound into many. Plain C++. Parts, to be run side by side:  rolls30 | rolls60 | rolls100a | rolls100b | sets | loop   (no word = all). Each under a minute.
#include "rig.h"
#include "../Source/ConclaveVary.h"
#include <thread>
using namespace cnc; using vary::Sound;

// a sound of the kind a player would roll: two or three engines, a tie, a filter, some effects
static Sound base (int k)
{
    Sound s = vary::plain(); auto put = [&] (int l, int e, float level) { s.st.set (layerS (l, sEngine), (float) e); vary::defaultDials (s, l, e); s.host[(size_t) layerP (l, lLevel)] = level; };
    s.st.set (layerS (0, sEngine), (float) eEmpty); switch (k % 5) { case 0: put (0, eIdol, -6); break; case 1: put (0, eFlame, -6); put (1, eIron, -9); vary::setTie (s, 0, 0, 1, tExcite, 50); break; case 2: put (0, eStrings, -6); put (2, eChoir, -10); vary::setTie (s, 0, 0, 2, tDuck, 40); break; case 3: put (0, eCodex, -8); put (1, eLegion, -8); break; default: put (0, eBreath, -6); put (1, eIdol, -12); put (3, eFlame, -12); vary::setTie (s, 0, 1, 3, tFM, 25); break; }
    s.host[(size_t) filterP (0, fCutoff)] = 3000; if (k & 1) s.host[(size_t) fxOn (xReverb)] = 1; return s;
}
static void rolls (float dist, int first = 0, int kN = 500)
{
    std::atomic<int> next { 0 }, silent { 0 }, hot { 0 }, none { 0 }, off { 0 }, lock { 0 }, never { 0 }; std::atomic<int> changed { 0 }; std::vector<std::thread> t; const auto t0 = std::chrono::steady_clock::now(); std::vector<float> alike ((size_t) kN), peak ((size_t) kN);
    std::vector<float> want (5); std::vector<vary::Features> ref (5); { vary::Renderer r; for (int k = 0; k < 5; ++k) { vary::Clip c; const auto s = base (k); r.render (s, vary::trial (s), vary::quick(), c); want[(size_t) k] = vary::measure (c).moment; ref[(size_t) k] = vary::features (c, s); } }
    for (int w = 0; w < 2; ++w) t.emplace_back ([&] { vary::Renderer r; for (int i; (i = next++) < kN;)
    {
        const int I = i + first; Sound s = base (i), o; const vary::Dice d { (std::uint32_t) I + 5 }; const int g = I % (kLockGroups + 1); if (g < kLockGroups) s.st.lockGroups = 1u << g; for (int q = 0; q < 12; ++q) s.st.lock (d.i (kNumControls, q), true); s.st.lock (layerP (0, 2), true); vary::Clip c;
        if (! vary::rollGood (r, s, vary::seedOf (99, I, (int) (dist * 100)), dist, o, want[(size_t) (i % 5)], &c)) { ++none; continue; } const auto v = vary::measure (c); if (v.moment < -45) ++silent; if (v.peak >= 0) ++hot; const float at = std::max (-34.0f, std::min (-9.0f, want[(size_t) (i % 5)])); bool held = g == gMixPad; for (int l = 0; l < kLayers; ++l) held = held || s.st.locked (layerP (l, lLevel)); if (v.moment - at > 4 || (! held && v.moment - at < -4)) ++off; peak[(size_t) i] = v.peak; alike[(size_t) i] = vary::alike (ref[(size_t) (i % 5)], vary::features (c, o));
        bool ch = false; for (int q = 0; q < kNumControls; ++q) { const bool same = s.get (q) == o.get (q); ch = ch || ! same; if (same) continue; if (s.st.locked (q) || (vary::groupOf (q) >= 0 && s.st.lockedGroup (vary::groupOf (q)))) { ++lock; std::printf ("lock %s\n", control (q).id); } if (vary::groupOf (q) < 0 ) { ++never; std::printf ("never %s\n", control (q).id); } } changed += ch;
        if (s.st.lockedGroup (gTies)) for (int q = 0; q < kTies; ++q) if (s.st.tie[(size_t) q].from != o.st.tie[(size_t) q].from || s.st.tie[(size_t) q].kind != o.st.tie[(size_t) q].kind) ++lock; if (o.st.tuning != s.st.tuning) ++never;
    } });
    for (auto& x : t) x.join(); double a = 0; float top = -99; for (int i = 0; i < kN; ++i) { a += alike[(size_t) i]; top = std::max (top, peak[(size_t) i]); } std::printf ("%3.0f %%: %d rolls, none found %d, silent %d, at 0 dBFS %d, off level %d, locks broken %d, never-rolled moved %d, changed %d; mean likeness %.2f, highest peak %.1f dBFS, %.1f s\n", dist * 100, kN, (int) none, (int) silent, (int) hot, (int) off, (int) lock, (int) never, (int) changed, a / kN, top, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    CHECK (none == 0 && silent == 0 && hot == 0 && off == 0, "a roll is not usable"); CHECK (lock == 0 && never == 0, "a lock was broken"); CHECK (changed == kN, "a roll changed nothing");
}
static void sets()
{
    auto make = [] (const Sound& s, vary::SetPlan p, int n, bool backwards) { { vary::Renderer r; vary::aim (r, s, p); } std::vector<vary::Clip> c ((size_t) n); std::atomic<int> next { 0 }, bad { 0 }; std::vector<std::thread> t; for (int w = 0; w < 2; ++w) t.emplace_back ([&] { vary::Renderer r; for (int i; (i = next++) < n;) { const int q = backwards ? n - 1 - i : i; if (! vary::vary (r, s, p, q, 0, c[(size_t) q])) ++bad; } }); for (auto& x : t) x.join(); CHECK (bad == 0, "%d variations could not be made", (int) bad); return c; };
    for (int k = 0; k < 3; ++k)
    {
        Sound s = base (k + 1); if (k == 1) { auto& g = s.st.gesture; g.on = true; g.seconds = 0.8f; g.level.n = 3; g.level.p[0] = { 0, 0, 0 }; g.level.p[1] = { 0.3f, 1, 0 }; g.level.p[2] = { 1, 0, 0 }; g.pitch.n = 2; g.pitch.p[0] = { 0, 0.4f, 0 }; g.pitch.p[1] = { 1, 0.7f, 0 }; }
        vary::SetPlan p; p.seed = 4711 + (std::uint32_t) k; p.reach_ = k == 2 ? 0.6f : 0.3f; p.hold = 0.6f; const int n = k == 0 ? 64 : 16; auto now = [] { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }; const double t0 = now(); const auto a = make (s, p, n, false); const double t1 = now(); const auto b = make (s, p, std::min (n, 16), true); int diff = 0; float lo = 99, hi = -99, pk = -99; double sec = 0; bool finite = true;
        for (int i = 0; i < n; ++i) { const auto& x = a[(size_t) i]; if (i < (int) b.size() && x.ch != b[(size_t) i].ch) ++diff; const auto v = vary::measure (x); lo = std::min (lo, v.lufs); hi = std::max (hi, v.lufs); pk = std::max (pk, v.peak); sec += x.seconds(); for (float y : x.ch[0]) finite = finite && std::isfinite (y); CHECK (std::fabs (x.ch[0].front()) < 1e-4f && std::fabs (x.ch[0].back()) < 1e-4f, "an end is not silent"); }
        std::printf ("%d variations, %.1f s of sound in %.1f s on two threads; again, backwards: %d differ; loudness %.2f to %.2f LUFS, peak %.1f\n", n, sec, t1 - t0, diff, lo, hi, pk); CHECK (diff == 0 && finite, "a seed does not repeat"); CHECK (hi - lo < 1.0f && pk < 0, "loudness %.2f dB apart", hi - lo);
    }
}
static void loops()
{
    vary::Renderer r; for (int k = 0; k < 5; ++k)
    {
        const auto s = base (k); vary::Clip c; auto sc = vary::Score::notes ({ 57 }, 4.0, 100, 0); CHECK (r.render (s, sc, {}, c), "no sound"); const vary::Clip whole = c; CHECK (vary::cutLoop (c, 1.0, 2.0), "too short"); std::vector<float> two (c.ch[0]); two.insert (two.end(), c.ch[0].begin(), c.ch[0].end());
        const size_t n = c.size(); const double at = rig::click (two, n - 40, n + 200, c.sr), body = rig::click (whole.ch[0], 48000, 96000, c.sr); std::printf ("loop %d: %.4f s, over 8 kHz at the join %.1f dB, in the sound itself %.1f dB\n", k, c.seconds(), rig::db (at), rig::db (body)); CHECK (at < body * 1.3 + 3e-4, "the join clicks");
    }
    // stopping
    vary::Flag stop { true }; r.cancel = &stop; vary::Clip c; CHECK (! r.render (base (0), vary::Score::notes ({ 60 }, 5), {}, c), "a cancelled render went on"); r.cancel = nullptr;
    {   // a muted layer still drives its ties: that is what a stem relies on
        Sound t = base (0); t.st.set (layerS (1, sEngine), (float) eIron); vary::defaultDials (t, 1, eIron); t.host[(size_t) layerP (0, lMute)] = 1; vary::Clip a, b; const auto sc = vary::Score::notes ({ 60 }, 0.5, 100, 0); r.render (t, sc, {}, a); vary::setTie (t, 0, 0, 1, tFM, 60); r.render (t, sc, {}, b); double d = 0; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) d = std::max (d, (double) std::fabs (a.ch[0][i] - b.ch[0][i])); std::printf ("a muted layer's tie changes the other by %.1f dBFS\n", rig::db (d)); CHECK (d > 1e-3, "a stem would lose its ties");
    }
    // slices
    Sound w = vary::plain(); w.st.set (layerS (0, sEngine), (float) eWitness); w.st.set (layerS (2, sEngine), (float) eIdol); w.st.nSlices[0] = 5; for (int i = 0; i < 5; ++i) w.st.slice[0][(size_t) i] = 0.2f * (float) i; const int n = vary::slicesToLayers (w, 0); CHECK (n == 5 && w.engine (2) == eIdol && w.engine (1) == eWitness && w.get (layerP (1, 0)) == 0.2f && w.get (layerP (5, 1)) == 1.0f, "slices %d", n);
    // cross: all from one side is that side; the same seed gives the same child
    const auto A = base (1), B = base (4); const auto a = vary::cross (A, B, { 0, 0, 0, 0, 0, 0 }, 0.5f, 5, 0), b = vary::cross (A, B, { 2, 2, 2, 2, 2, 2 }, 0.5f, 5, 0); int da = 0, dbb = 0, same = 0; for (int c2 = 0; c2 < kNumParams; ++c2) { da += a.host[(size_t) c2] != A.host[(size_t) c2]; dbb += b.host[(size_t) c2] != B.host[(size_t) c2]; } CHECK (da == 0 && dbb == 0, "cross: %d %d differ", da, dbb); float want = -16; int good = 0;
    for (int k = 0; k < 24; ++k) { auto x = vary::cross (A, base (k), { 1, 1, 1, 1, 1, 1 }, 0.6f, (std::uint32_t) k / 4 + 1, k % 4), y = vary::cross (A, base (k), { 1, 1, 1, 1, 1, 1 }, 0.6f, (std::uint32_t) k / 4 + 1, k % 4); same += x.host == y.host && x.st.soft == y.st.soft; good += vary::fit (r, x, want); } std::printf ("cross: %d of 24 repeat, %d can be heard at the wanted level\n", same, good); CHECK (same == 24 && good >= 22, "cross");
}
int main (int n, char** a)
{
    const std::string w = n > 1 ? a[1] : ""; if (w.empty() || w == "rolls30") rolls (0.3f); if (w.empty() || w == "rolls60") rolls (0.6f); if (w.empty() || w == "rolls100a") rolls (1, 0, 250); if (w.empty() || w == "rolls100b") rolls (1, 250, 250); if (w.empty() || w == "sets") sets(); if (w.empty() || w == "loop") loops(); std::printf ("%s\n", rig::fails ? "FAILED" : "all good"); return rig::fails != 0;
}
