// ARM INPUT: a series of grunts, the wait at the end, a ninth in place of the oldest, a full memory, Retro, and playing the takes.
#include "ono_test.h"
using namespace ono;

struct Rig
{
    Dsp d; double sr; float v[kNumParams]; Dsp::View w; Rng r { 9 };
    explicit Rig (double rate) : sr (rate) { d.prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void run (const std::vector<float>& x, double noise = 0.0)
    {
        double out[8];
        for (float s : x) { for (auto& o : out) o = 0; const double q = s + noise * r.gauss(); d.process (q, q, out); for (double o : out) if (! std::isfinite (o)) { CHECK (false, "broken output"); return; } }
        d.fillView (w);
    }
    void hush (double s, double noise = 0.0) { std::vector<float> z ((size_t) (s * sr), 0.0f); run (z, noise); }
    int found() { Grunt g[kMaxGrunts]; return splitGrunts (d.memAudio().data(), (int) d.memMeta()[0], sr, g); }
};

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (double noise : { 0.0, 0.002 })
        {
            Rig q (sr);
            q.hush (1.0, noise);
            q.d.command (cmdArm);
            for (int i = 0; i < 3; ++i) { q.run (shout (sr, 0.4 + 0.2 * i, 200.0 + 60 * i, 0.5, (uint64_t) i + 1), noise); q.hush (0.8, noise); CHECK (q.w.grunts == i + 1, "%.0f: %d grunts after %d", sr, q.w.grunts, i + 1); CHECK (q.w.armed && q.w.more, "not armed for another"); }
            CHECK (q.found() == 3 && q.w.captures == 3, "found %d, captures %d", q.found(), q.w.captures);
            q.hush (3.0, noise);
            CHECK (! q.w.armed && ! q.w.more, "still armed after a long pause");
            q.run (shout (sr, 0.5, 300, 0.5, 8), noise); q.hush (1.0, noise);
            CHECK (q.w.grunts == 3, "recorded while not armed");
            // three more on top of the ones that are there
            q.d.command (cmdArm);
            for (int i = 0; i < 5; ++i) { q.run (shout (sr, 0.35, 240.0 + 30 * i, 0.3, (uint64_t) i + 20), noise); q.hush (0.7, noise); }
            CHECK (q.w.grunts == 8 && ! q.w.armed, "%d grunts, armed %d", q.w.grunts, (int) q.w.armed);
            // the ninth takes the place of the oldest
            Grunt g[kMaxGrunts]; splitGrunts (q.d.memAudio().data(), (int) q.d.memMeta()[0], sr, g);
            const std::vector<float> second (q.d.memAudio().begin() + g[1].start, q.d.memAudio().begin() + g[1].end);
            q.d.command (cmdArm); q.run (shout (sr, 0.5, 180, 0.5, 40), noise); q.hush (0.8, noise);
            splitGrunts (q.d.memAudio().data(), (int) q.d.memMeta()[0], sr, g);
            CHECK (q.w.grunts == 8, "%d after the ninth", q.w.grunts);
            bool same = true; for (int i = 200; i < 2000; ++i) same = same && std::abs (second[(size_t) i] - q.d.memAudio()[(size_t) (g[0].start + i)]) < 1.0e-6f;
            CHECK (same, "the oldest did not go first");
        }
    {   // long ones: the memory is ten seconds, so old ones go early
        Rig q (48000.0);
        q.hush (0.5); q.d.command (cmdArm);
        for (int i = 0; i < 5; ++i) { q.run (shout (48000.0, 3.0, 200.0 + 20 * i, 0.5, (uint64_t) i + 1)); q.hush (0.8); if (! q.w.armed) q.d.command (cmdArm); CHECK (q.d.memMeta()[0] <= 480000.0f, "past the end"); }
        CHECK (q.w.grunts >= 2 && q.w.grunts <= 3, "%d long grunts", q.w.grunts);
    }
    {   // Retro: a new performance replaces the old one, once, as recorded
        Rig q (48000.0); q.v[pRetro] = 1.0f; q.d.setParams (q.v);
        q.hush (0.5);
        for (int i = 0; i < 2; ++i) { q.d.command (cmdArm); q.run (shout (48000.0, 0.5, 200, 0.4, (uint64_t) i + 1)); q.hush (0.8); CHECK (! q.w.armed && ! q.w.more && q.w.grunts == 1, "retro kept %d, armed %d", q.w.grunts, (int) q.w.armed); }
        CHECK (std::abs (q.d.memMeta()[1] - 0.4f) < 0.02f, "retro changed the level: %.2f", q.d.memMeta()[1]);
    }
    {   // cancel in the middle leaves what was there
        Rig q (48000.0); q.hush (0.5);
        q.d.command (cmdArm); q.run (shout (48000.0, 0.5, 200, 0.4, 1)); q.hush (3.5);
        const auto was = q.d.memAudio(); const float len = q.d.memMeta()[0];
        q.d.command (cmdArm); auto s = shout (48000.0, 1.0, 300, 0.4, 2); s.resize (20000); q.run (s); CHECK (q.w.recording, "not recording"); q.d.command (cmdArm); q.hush (1.0);
        CHECK (q.d.memAudio() == was && q.d.memMeta()[0] == len, "a cancelled take changed the grunts");
    }
    {   // two shouts with a short breath between them are one grunt; a session's memory is counted when it comes in
        std::vector<float> x; add (x, shout (48000.0, 0.3, 200, 0.5, 1)); quiet (x, 48000.0, 0.08); add (x, shout (48000.0, 0.3, 200, 0.5, 2)); quiet (x, 48000.0, 0.4); add (x, shout (48000.0, 0.3, 200, 0.5, 3));
        Grunt g[kMaxGrunts]; CHECK (splitGrunts (x.data(), (int) x.size(), 48000.0, g) == 2, "%d", splitGrunts (x.data(), (int) x.size(), 48000.0, g));
        Rig q (48000.0); std::copy (x.begin(), x.end(), q.d.memAudio().begin()); q.d.memMeta()[0] = (float) x.size(); q.d.memMeta()[2] = 1.0f; q.d.memorySwapped(); q.d.fillView (q.w); CHECK (q.w.grunts == 2, "%d", q.w.grunts);
        // a take plays to its end
        auto t = shout (48000.0, 0.5, 100, 0.6, 5); std::copy (t.begin(), t.end(), q.d.memAudio().begin() + q.d.memSlotCap()); q.d.memMeta()[3] = (float) t.size(); q.d.memMeta()[5] = 1.0f;
        q.d.command (cmdTake0); q.hush (0.2); CHECK (q.w.playing && q.w.playSlot == 1, "not playing"); q.hush (0.5); CHECK (! q.w.playing, "does not stop");
    }
    return done ("t_grunts");
}
