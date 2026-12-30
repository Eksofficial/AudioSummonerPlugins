// TALK: every creature and tongue in the three voices, the dial ends, odd recordings and rates, seeds, cancel; the line's own memory;
// and Retro against Tongues itself (retired/Tongues), sample for sample.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips2/Ono/Source -I retired/Tongues/Source plugins/cantrips2/Ono/tests/t_talk.cpp -lpthread
#include "ono_test.h"
#include "TonguesVoice.h"
#include <functional>
using namespace ono;

// A made-up line: shouts of a syllable's length with hisses between them. Not a real voice.
static std::vector<float> speech (double sr, int syllables, double hz, uint64_t seed)
{
    std::vector<float> x;
    Rng r (seed);
    for (int i = 0; i < syllables; ++i)
    {
        const int n = (int) ((0.05 + 0.04 * r.uni()) * sr);
        for (int k = 0; k < n; ++k) x.push_back ((float) (0.08 * r.gauss() * std::sin (kPiOno * k / n)));
        add (x, shout (sr, 0.13 + 0.09 * r.uni(), hz * (1.0 + 0.15 * r.bip()), 0.4 + 0.3 * r.uni(), seed * 31 + (uint64_t) i));
        if (i % 4 == 3) quiet (x, sr, 0.12);
    }
    return x;
}

static void check (const std::vector<NewTake>& t, double sr, const talk::Params& p, const char* what)
{
    CHECK ((int) t.size() == p.takes, "%s: %d takes", what, (int) t.size());
    for (const auto& k : t)
    {
        double pk = 0.0, s = 0.0, dc = 0.0;
        bool ok = true;
        for (float v : k.audio) { ok = ok && std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); s += v * v; dc += v; }
        const double n = (double) std::max<size_t> (1, k.audio.size()), rms = std::sqrt (s / n);
        CHECK (ok, "%s c%d t%d src%d: broken sample", what, p.creature, p.tongue, p.source);
        CHECK (pk < 0.901 && rms > 0.03 && rms < 0.101, "%s c%d t%d src%d: peak %.2f rms %.3f", what, p.creature, p.tongue, p.source, pk, rms);
        CHECK (std::abs (dc / n) < 0.01, "%s: DC", what);
        CHECK (k.seconds > 0.1 && k.seconds < 9.9 && std::abs (k.seconds * sr - n) < 1.0, "%s: %.2f s", what, k.seconds);
        CHECK (std::abs (k.audio.front()) < 0.01f && std::abs (k.audio.back()) < 0.01f, "%s c%d t%d src%d: a click at an end", what, p.creature, p.tongue, p.source);
    }
}

int main()
{
    std::vector<std::function<void()>> jobs;
    // every creature in every tongue
    for (int c = 0; c < kCreatures; ++c)
        jobs.push_back ([c]
        {
            const double sr = c % 3 == 1 ? 44100.0 : 48000.0;
            const auto line = speech (sr, 9, 90.0 + 15.0 * c, (uint64_t) c + 1);
            for (int t = 0; t < tongues::kLanguages; ++t)
                for (int src = 0; src < 2; ++src)
                {
                    talk::Params p; p.creature = c; p.tongue = t; p.source = src; p.takes = 1;
                    std::vector<NewTake> k;
                    CHECK (talk::renderTalk (p, line.data(), (int) line.size(), sr, 11u + (unsigned) t, k, nullptr), "no takes");
                    check (k, sr, p, "plain");
                }
        });
    // the ends of the dials
    for (int part = 0; part < 4; ++part)
        jobs.push_back ([part]
        {
            const double sr = 48000.0;
            const auto line = speech (sr, 8, 170.0, 5);
            for (int j = part; j < 60; j += 4)
            {
                Rng r ((uint64_t) j + 1);
                talk::Params p; p.creature = j % kCreatures; p.tongue = (j / 3) % tongues::kLanguages; p.source = j / 4 % 2; p.takes = 1; p.retro = j % 5 == 0;
                for (double* d : { &p.size, &p.lilt, &p.mumble, &p.rasp, &p.chirp, &p.variation, &p.breath, &p.body }) *d = r.uni() < 0.5 ? 0.0 : 100.0;
                p.pitch = r.uni() < 0.5 ? -12.0 : 12.0;
                std::vector<NewTake> k;
                CHECK (talk::renderTalk (p, line.data(), (int) line.size(), sr, 5u, k, nullptr), "no takes");
                check (k, sr, p, "ends");
            }
        });
    // Retro is Tongues
    jobs.push_back ([]
    {
        const auto line = speech (48000.0, 9, 130.0, 3);
        for (int t = 0; t < tongues::kLanguages; ++t)
            for (int v = 0; v < 2; ++v)
            {
                tng::Params q; q.language = t; q.takes = 2;
                if (v) { q.size = 70; q.pitch = -3; q.lilt = 85; q.mumble = 60; q.rasp = 80; q.chirp = 75; q.variety = 90; }
                talk::Params p; p.tongue = t; p.creature = t; p.source = 1; p.retro = true; p.takes = 2;
                p.size = q.size; p.pitch = q.pitch; p.lilt = q.lilt; p.mumble = q.mumble; p.rasp = q.rasp; p.chirp = q.chirp; p.variation = q.variety;
                std::vector<tng::Take> a;
                std::vector<NewTake> b;
                tng::renderTakes (q, line.data(), (int) line.size(), 48000.0, 42u, a, nullptr);
                talk::renderTalk (p, line.data(), (int) line.size(), 48000.0, 42u, b, nullptr);
                bool same = a.size() == b.size();
                for (size_t i = 0; same && i < a.size(); ++i) same = a[i].audio == b[i].audio;
                CHECK (same, "Retro in tongue %d is not Tongues", t);
                p.source = 0;
                CHECK (talk::renderTalk (p, nullptr, 0, 48000.0, 42u, b, nullptr), "Retro cannot speak by itself");
                check (b, 48000.0, p, "retro alone");
            }
    });
    // rates, odd recordings, seeds, cancel
    jobs.push_back ([]
    {
        talk::Params p; p.source = 1; p.takes = 1;
        std::vector<NewTake> a, b, c;
        for (double sr : { 88200.0, 96000.0, 192000.0 }) { const auto l = speech (sr, 4, 140.0, 8); CHECK (talk::renderTalk (p, l.data(), (int) l.size(), sr, 1u, a, nullptr), "%.0f", sr); check (a, sr, p, "rate"); }
        const double sr = 48000.0;
        std::vector<float> none (48000, 0.0f), hiss (48000), dc (48000, 0.4f), one = shout (sr, 0.12, 200, 0.5, 4);
        Rng r (3);
        for (auto& v : hiss) v = (float) (0.1 * r.gauss());
        CHECK (! talk::renderTalk (p, none.data(), 48000, sr, 1u, a, nullptr), "silence gives takes");
        CHECK (! talk::renderTalk (p, one.data(), 1000, sr, 1u, a, nullptr), "20 ms gives takes");
        for (auto* x : { &hiss, &dc, &one }) if (talk::renderTalk (p, x->data(), (int) x->size(), sr, 1u, a, nullptr)) for (float v : a[0].audio) if (! std::isfinite (v)) { CHECK (false, "odd recording: broken sample"); break; }
        auto l = speech (sr, 60, 140.0, 8); l.resize (480000);
        CHECK (talk::renderTalk (p, l.data(), (int) l.size(), sr, 1u, a, nullptr), "ten seconds"); check (a, sr, p, "ten seconds");

        l = speech (sr, 9, 140.0, 8); p.takes = 3;
        for (int src = 0; src < 2; ++src)
        {
            p.source = src;
            talk::renderTalk (p, l.data(), (int) l.size(), sr, 7u, a, nullptr); talk::renderTalk (p, l.data(), (int) l.size(), sr, 7u, b, nullptr); talk::renderTalk (p, l.data(), (int) l.size(), sr, 8u, c, nullptr);
            CHECK (a[0].audio == b[0].audio && a[2].audio == b[2].audio, "a seed does not repeat");
            CHECK (a[0].audio != c[0].audio && a[0].audio != a[1].audio, "takes or seeds are the same");
        }
        std::atomic<bool> stop { true };
        CHECK (! talk::renderTalk (p, l.data(), (int) l.size(), sr, 1u, a, &stop), "cancel is ignored");
        for (int n : { 1, 2, 3, 9 }) { Rng q (5); const auto v = talk::shuffled (n, q); unsigned seen = 0; int old = 0; for (int i = 0; i < n; ++i) { seen |= 1u << v[(size_t) i]; old += i > 0 && v[(size_t) i] == v[(size_t) i - 1] + 1; } CHECK (seen == (1u << n) - 1 && old == 0, "shuffle of %d: %d neighbours kept", n, old); }
    });
    std::atomic<size_t> next { 0 };
    std::vector<std::thread> th;
    for (int k = 0; k < 4; ++k) th.emplace_back ([&] { for (size_t j; (j = next++) < jobs.size();) jobs[j](); });
    for (auto& t : th) t.join();

    // the line has a place of its own: the grunts stay
    {
        const double sr = 48000.0;
        Dsp d; Dsp::View w; float v[kNumParams];
        d.prepare (sr);
        for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        auto run = [&] (const std::vector<float>& x) { double out[8]; for (float s : x) { for (auto& o : out) o = 0; d.process (s, s, out); } d.fillView (w); };
        const std::vector<float> hush (48000, 0.0f);
        d.setParams (v); run (hush);
        d.command (cmdArm); run (shout (sr, 0.5, 200, 0.5, 1)); run (hush); d.command (cmdArm);
        CHECK (w.grunts == 1 && ! w.hasLine, "%d grunts, line %d", w.grunts, (int) w.hasLine);
        const std::vector<float> was (d.memAudio().begin(), d.memAudio().begin() + d.memSlotCap());
        v[pSound] = (float) kTalk; d.setParams (v);
        d.command (cmdArm); run (speech (sr, 8, 150.0, 2)); run (hush); run (hush);
        CHECK (w.hasLine && w.lineSeconds > 1.0f && ! w.armed && w.grunts == 1, "line %.2f s, armed %d", w.lineSeconds, (int) w.armed);
        CHECK (std::equal (was.begin(), was.end(), d.memAudio().begin()), "the line changed the grunts");
        const float first = w.lineSeconds;
        d.command (cmdArm); run (speech (sr, 3, 150.0, 6)); run (hush); run (hush);
        CHECK (w.lineSeconds < first && w.captures == 3, "a second line does not take the first one's place");
        for (int c = cmdTake0; c < cmdTake0 + kMaxTakes; ++c) d.command (c);
        d.fillView (w); CHECK (! w.playing, "an empty take, or the line, plays");
    }
    // every Talk preset
    for (const auto& q : presets())
        for (const auto& s : q.values) if (s.first == pSound && (int) s.second == kTalk) { bool who = false; for (const auto& z : q.values) who = who || z.first == pCreature; CHECK (who, "%s has no creature", q.name); }
    CHECK (presets().size() == 33, "%d presets", (int) presets().size());
    return done ("t_talk");
}
