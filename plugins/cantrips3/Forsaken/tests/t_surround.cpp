// Every layout the kit hands over: passing is exact in every channel, a cancel stops and ends all of them at the same sample from their own
// last moment, the image stays, and all come back together.
#include "fsk_test.h"
struct Lay { const char* name; int mask, n; };
static const Lay kLays[] = { { "mono", 0x01, 1 }, { "stereo", 0x03, 2 }, { "quad", 0x33, 6 }, { "5.0", 0x37, 6 }, { "5.1", 0x3F, 6 }, { "7.1", 0xFF, 8 } };
using Multi = std::array<Buf, 8>;
// a different sound in every speaker; the LFE a 45 Hz rumble
static Multi scene (int mask, double sr, double secs)
{
    Multi m; const St a = makeSound (sSpell, sr, secs), b = makeSound (sEngine, sr, secs), c = makeSound (sVoice, sr, secs), d = makeSound (sCharge, sr, secs); const size_t n = a.L.size();
    for (auto& x : m) x.assign (n, 0.f);
    for (size_t i = 0; i < n; ++i) { const float v[8] = { a.L[i], a.R[i], c.L[i], (float) (0.3 * std::sin (sk::twoPi * 45 * i / sr)), 0.5f * b.L[i], 0.6f * b.R[i], d.L[i], d.R[i] }; for (int k = 0; k < 8; ++k) if (mask >> k & 1) m[(size_t) k][i] = v[k]; }
    for (auto& x : m) for (auto& v : x) v *= 0.4f;   // (quiet enough that no ending touches the ceiling: the limiter lets go slowly)
    return m;
}
struct Rig
{
    Dsp d; std::vector<float> p = defaults(); Lay lay; Multi out;
    Rig (const Lay& l, double sr) : lay (l) { d.prepare (sr); d.setLayoutMask (l.mask); d.reset(); d.setParams (p.data()); }
    template <class F> void run (const Multi& in, int to, F at)
    {
        for (int i = 0; i < to; ++i) { if (i % 64 == 0) { at (i); d.setParams (p.data()); } double x[8] = {}, o[8]; for (int c = 0; c < lay.n; ++c) x[c] = in[(size_t) c][(size_t) i]; d.processMulti (x, lay.n, o); for (int c = 0; c < 8; ++c) out[(size_t) c].push_back ((float) o[c]); }
    }
};
int main()
{
    const double sr = 48000;
    for (const Lay& l : kLays)
    {
        const Multi in = scene (l.mask, sr, 3.0); const int cut = 57600, back = 110016;
        double off = 0, ramp = 0, step = 0, low = 0, lvl = 0, worstL = 0, left = 0, ret = 0, extra = 0; int nl = 0;
        for (int e = 0; e < kNumEndings; ++e)
        {
            Rig r (l, sr); r.p[pEnding] = (float) e; r.p[pLength] = 0.5f; r.p[pReturn] = 1; r.p[pSpace] = 8; const int lat = r.d.getLatencySamples();
            r.run (in, 144000, [&] (int i) { r.p[pCancel] = i >= cut && i < back; });
            for (int c = 0; c < 8; ++c)
            {
                const Buf& o = r.out[(size_t) c]; const bool has = (l.mask >> c & 1) || (l.n == 1 && c == 1); const Buf& x = in[(size_t) (l.n == 1 ? 0 : c)];
                if (! has) { extra = std::max (extra, rms (o, 0, 144000)); continue; }
                for (int i = 0; i < cut; ++i) off = std::max (off, (double) std::abs (o[(size_t) (i + lat)] - x[(size_t) i]));                       // passing: the same numbers
                for (int i = back + (e == eSmother ? 24000 : 48); i < 144000 - lat; ++i) ret = std::max (ret, (double) std::abs (o[(size_t) (i + lat)] - x[(size_t) i]));      // back: the same again (Smother's own little room still rings, 140 dB down)
                (c == 3 ? low : step) = std::max (c == 3 ? low : step, stepAt (o, cut + lat, sr));
                const double dl = std::abs (db (rms (o, cut + lat, cut + lat + 960)) - db (rms (o, cut + lat - 960, cut + lat))); if (c != 3) { lvl += dl; ++nl; worstL = std::max (worstL, dl); }
                if (e != eSmother) for (int i = 0; i < 48; ++i) ramp = std::max (ramp, std::abs (o[(size_t) (back + lat + i)] - x[(size_t) (back + i)] * std::min (1.0, (i + 1) / 48.0)));   // one ramp for every channel
                left = std::max (left, rms (o, back - 4800, back));                                                                                   // silent before it returns
            }
        }
        printf ("%-7s passing %.2g off, back %.2g off, worst step at the cut %.2f (LFE %.2f), level over the cut %.2f dB (worst %.1f), silence left %.1g, empty speakers %.1g\n", l.name, off, ret, step, low, lvl / nl, worstL, left, extra);
        CHECK (off == 0 && ret == 0, "%s: not exact", l.name); CHECK (step < 1.6 && low < 4, "%s: step", l.name); CHECK (lvl / nl < 1.8, "%s: level", l.name); CHECK (ramp < 1e-5, "%s: not back together (%.2g)", l.name, ramp); CHECK (left < 1e-4, "%s: not silent", l.name); CHECK (extra == 0, "%s: an empty speaker sounds", l.name);
    }
    {   // the image: the same sound in the front (L) and quieter in the sides (Ls) stays one sound; a speaker that was silent stays silent; LR of a 7.1 track alone = a stereo track
        const Lay& l = kLays[5]; const St s = makeSound (sSpell, sr, 2.0); Multi in; for (auto& x : in) x.assign (s.L.size(), 0.f); in[0] = s.L; in[1] = s.R; const int cut = 57600;
        double same = 0, img = 0, quiet = 0;
        for (int e = 0; e < kNumEndings; ++e)
        {
            Rig a (kLays[1], sr), b (l, sr); a.p[pEnding] = b.p[pEnding] = (float) e; a.p[pTone] = b.p[pTone] = -20; auto at = [&] (Rig& r) { return [&r] (int i) { r.p[pCancel] = i >= cut; }; };
            a.run (in, 90000, at (a)); b.run (in, 90000, at (b));
            for (int c = 0; c < 2; ++c) for (size_t i = 0; i < 90000; ++i) same = std::max (same, (double) std::abs (a.out[(size_t) c][i] - b.out[(size_t) c][i]));
            for (int c = 2; c < 8; ++c) quiet = std::max (quiet, rms (b.out[(size_t) c], 0, 90000));
            Multi w = in; for (size_t i = 0; i < s.L.size(); ++i) { w[4][i] = 0.5f * s.L[i]; w[5][i] = 0.5f * s.R[i]; }
            Rig q (l, sr); q.p[pEnding] = (float) e; q.p[pSpace] = 0; q.run (w, 90000, at (q)); double d2 = 0, e2 = 1e-12;
            for (size_t i = (size_t) cut + 72; i < 90000; ++i) for (int c = 0; c < 2; ++c) { const double x = 0.5 * q.out[(size_t) c][i], y = q.out[(size_t) c + 4][i]; d2 += (x - y) * (x - y); e2 += x * x; }
            if (e != eSmother) img = std::max (img, std::sqrt (d2 / e2)); // (Smother always has a little room, which differs from pair to pair)
        }
        printf ("front alone on a 7.1 track against a stereo track: %.2g; the other speakers %.2g; the sides against the front they copy: %.4f of the level\n", same, quiet, img);
        CHECK (same == 0, "7.1 differs from stereo"); CHECK (quiet == 0, "silent speakers sound"); CHECK (img < 0.05, "image");
    }
    {   // the kept sound plays in front only, and is the file; ARM folds; a surround track into two speakers is folded
        const Lay& l = kLays[5]; const St s = makeSound (sSpell, sr); const Multi in = scene (0xFF, sr, 3.0); Rig r (l, sr); r.d.regenerate (4);
        std::copy (s.L.begin(), s.L.end(), r.d.memAudio().begin()); std::copy (s.R.begin(), s.R.end(), r.d.memAudio().begin() + r.d.memSlotCap());
        for (int c = 0; c < 2; ++c) { r.d.memMeta()[(size_t) c * 3] = (float) s.L.size(); r.d.memMeta()[(size_t) c * 3 + 1] = 0.5f; r.d.memMeta()[(size_t) c * 3 + 2] = 1; } r.d.memorySwapped();
        r.d.event (evAudition, 0.6f, -1, 0); r.run (in, 100000, [] (int) {}); Voice v; v.prepare (sr); Buf L, R; renderCancel (v, s.L.data(), s.R.data(), (int) s.L.size(), 57600, sr, r.p.data(), 4, 0, true, L, R);
        double d = 0; for (int i = 400; i < 80000 && i < (int) L.size(); ++i) d = std::max (d, (double) std::abs (r.out[0][(size_t) i + 72] - L[(size_t) i])); double o = 0; for (int c = 2; c < 8; ++c) o = std::max (o, rms (r.out[(size_t) c], 400, 80000));
        printf ("audition on a 7.1 track against the file: %.2g, in the other speakers %.2g\n", d, o); CHECK (d < 1e-6 && o == 0, "audition");
        Rig f (l, sr); f.d.setOutput (sk::OutMode::stereo, 0); f.p[pCeiling] = 0; f.run (in, 24000, [] (int) {}); double q = 0; for (int i = 0; i < 20000; ++i) { const size_t k = (size_t) i; q = std::max (q, std::abs (f.out[0][k + 72] - (in[0][k] + 0.7071 * (in[2][k] + in[4][k] + in[6][k])))); }
        printf ("into two speakers: %.2g from the fold\n", q); CHECK (q < 0.02 && rms (f.out[4], 0, 24000) == 0, "fold");
    }
    {   // random settings and cuts in 7.1: finite, under the ceiling
        const Multi in = scene (0xFF, sr, 3.0); sk::Rng g; g.seed (7); double top = 0; bool ok = true;
        for (int k = 0; k < 6; ++k)
        {
            Rig r (kLays[5], sr); r.run (in, 144000, [&] (int) { if (g.chance (0.1)) { const int i = g.below (kNumParams); r.p[(size_t) i] = (float) g.range (kParams[i].lo, kParams[i].hi); } r.p[pCeiling] = -0.3f; r.p[pMidi] = 1; if (g.chance (0.01)) r.d.command (cmdCancel); if (g.chance (0.02)) r.d.midiEvent (g.chance (0.5) ? 1 : 2, 1, 60, 90); });
            for (auto& c : r.out) for (float x : c) { ok = ok && std::isfinite (x); top = std::max (top, (double) std::abs (x)); }
        }
        printf ("7.1, random settings: %s, top %.3f\n", ok ? "finite" : "NOT FINITE", top); CHECK (ok && top < 0.967, "random");
    }
    printf ("%s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
