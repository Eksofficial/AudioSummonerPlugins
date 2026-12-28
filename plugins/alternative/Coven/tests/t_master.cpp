// Coven 1.12 offline test: what the layers remember, and the Master (Match, Glue, the listen key), through a small mixer (faders, pans, delays, mutes).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Coven/Source plugins/alternative/Coven/tests/t_master.cpp -o /tmp/t_master
// Parts, to run side by side: /tmp/t_master memory | align | match | mutes | glue | safety | old        (no name: all of them, one after the other)
#define COV_HOST_ONLY 1
#include "t_cov.cpp"
#include <ctime>
#include <string>

static double lufs (const Sig& L, const Sig& R, long a, long b) { return db (kLoud (L, R, a, b)); }
static const char* kPre[kNL] = { "Cinematic Impact", "Cinematic Body", "Cinematic Tail", "Cinematic Sub", "Air Layer" };
static std::vector<float> preset (const char* nm) { for (const auto& p : presets()) if (std::string (p.name) == nm) return sk::presetValues (p, kParams, kNumParams); printf ("no preset %s\n", nm); std::exit (1); }

// full-range layers, the way library sounds come
static std::vector<Layer> library (double sec, uint32_t seed, double every, double peak)
{
    const long n = (long) (sec * SR); std::vector<Layer> s (kNL);
    for (auto& l : s) { l.L.assign ((size_t) n, 0.0); l.R.assign ((size_t) n, 0.0); }
    std::mt19937 rng (seed); std::normal_distribution<double> g;
    auto slope = [&] (int k, long at, double secs, double tau, double att, double lo, double hi, double dbOct, double amp)
    {
        for (double f = 31.25; f < 17000; f *= 2)
        {
            if (f < lo * 0.7 || f > hi * 1.4) continue;
            const double a = amp * std::pow (10.0, dbOct * std::log2 (f / 500.0) / 20.0) * std::sqrt (24000.0 / (f * 0.7071));
            Bi h1 = hp (f * 0.7071, 0.7071), l1 = lp (std::min (f * 1.4142, 20000.0), 0.7071), h2 = h1, l2 = l1;
            for (long i = 0; i < (long) (secs * SR) && at + i < n; ++i)
            {
                const double t = i / SR, e = a * std::exp (-t / (tau * std::pow (500.0 / f, 0.15))) * std::min (1.0, t / att), x = g (rng), y = 0.7 * x + 0.71 * g (rng);
                s[(size_t) k].L[(size_t) (at + i)] += e * l1.run (h1.run (x)); s[(size_t) k].R[(size_t) (at + i)] += e * l2.run (h2.run (y));
            }
        }
    };
    auto thump = [&] (int k, long at, double f0, double f1, double tau, double amp)
    {
        double ph = 0;
        for (long i = 0; i < (long) (1.2 * SR) && at + i < n; ++i)
        { const double t = i / SR; ph += 2 * M_PI * (f1 + (f0 - f1) * std::exp (-t / 0.03)) / SR; const double v = amp * std::sin (ph) * std::exp (-t / tau) * std::min (1.0, t / 0.001); s[(size_t) k].L[(size_t) (at + i)] += v; s[(size_t) k].R[(size_t) (at + i)] += v; }
    };
    const double q = std::min (1.0, every / 1.5);      // quick hits are short ones
    for (double t0 = 0.5; t0 < sec - 0.3; t0 += every)
    {
        const long at = (long) (t0 * SR);
        slope (LImpact, at, 0.5 * q, 0.045 * q, 0.0004, 60, 16000, -2, 1.0); thump (LImpact, at, 180, 70, 0.07 * q, 2.0);
        slope (LBody, at, 1.0 * q, 0.16 * q, 0.002, 40, 8000, -5, 1.0);      thump (LBody, at, 110, 60, 0.22 * q, 2.5);
        slope (LTail, at, 1.45 * q, 0.42 * q, 0.015, 40, 12000, -3.5, 1.0);
        slope (LSub, at, 0.8 * q, 0.2 * q, 0.004, 31, 500, -8, 0.4);         thump (LSub, at, 70, 42, 0.35 * q, 3.0);
        slope (LAir, at, 0.8 * q, 0.16 * q, 0.003, 1000, 16000, 2, 1.0);
    }
    for (auto& l : s) { double p = 0; for (size_t i = 0; i < l.L.size(); ++i) p = std::max ({ p, std::abs (l.L[i]), std::abs (l.R[i]) }); const double k = std::pow (10.0, peak / 20) / p; for (auto& v : l.L) v *= k; for (auto& v : l.R) v *= k; }
    return s;
}

//==============================================================================
struct Strip { std::unique_ptr<Dsp> d; std::vector<float> p; const Layer* in = nullptr; double fader = 1, pan = 0; int delay = 0; bool on = true, runs = true; std::vector<double> qL, qR; View v; };
struct Mixer
{
    std::vector<Strip> ch; std::unique_ptr<Dsp> master, second; std::vector<float> mp = preset ("Stack Master");
    const Layer* other = nullptr;                                     // another track on the bus
    bool offline = false, locked = false, clock = true, playheadLate = false; int block = 512; long long pos0 = 0; bool shuffle = false; uint32_t seed = 3;
    Sig L, R, rawL, rawR, busL, busR; std::vector<double> gain; View mv, sv;     // out; the layers' own sum at the faders; the bus; the Master's gain, a value a block
    std::function<void (Mixer&, long long)> at;
    static std::unique_ptr<Dsp> make (double sr = SR) { auto d = std::make_unique<Dsp>(); d->prepare (sr); d->setOutput (sk::OutMode::stereo, 0); return d; }
    void add (const Layer* l, std::vector<float> p, double db_ = 0, double pan = 0, int delay = 0) { Strip s; s.d = make(); s.p = std::move (p); s.in = l; s.fader = std::pow (10.0, db_ / 20); s.pan = pan; s.delay = delay; ch.push_back (std::move (s)); }
    void run (long long n)
    {
        std::mt19937 r (seed); double o[8];
        L.assign ((size_t) n, 0.0); R = rawL = rawR = busL = busR = L; gain.clear();
        for (auto& s : ch) { s.qL.assign ((size_t) (s.delay + 1), 0.0); s.qR = s.qL; }
        std::vector<size_t> ord; for (size_t i = 0; i < ch.size(); ++i) ord.push_back (i);
        for (long long t = 0; t < n; t += block)
        {
            const int B = (int) std::min<long long> (block, n - t);
            if (at) at (*this, t);
            if (shuffle) std::shuffle (ord.begin(), ord.end(), r);
            for (size_t q : ord)
            {
                Strip& s = ch[q]; if (! s.runs) continue;
                s.d->setOffline (offline); s.d->setHostFlags (locked, false); s.d->setParams (s.p.data()); s.d->setPlayhead (pos0 + t, clock);
                const double gl = s.fader * (s.pan > 0 ? 1 - s.pan : 1) * (s.on ? 1 : 0), gr = s.fader * (s.pan < 0 ? 1 + s.pan : 1) * (s.on ? 1 : 0);
                for (int i = 0; i < B; ++i)
                {
                    const size_t u = (size_t) (t + i); const double in[8] = { s.in->L[u], s.in->R[u] };
                    s.d->processMulti (in, 2, o);
                    if (s.delay > 0) { const size_t k = (size_t) ((t + i) % s.delay); std::swap (s.qL[k], o[0]); std::swap (s.qR[k], o[1]); }
                    busL[u] += gl * o[0]; busR[u] += gr * o[1]; if (u + (size_t) s.delay < rawL.size()) { rawL[u + (size_t) s.delay] += gl * in[0]; rawR[u + (size_t) s.delay] += gr * in[1]; }
                }
            }
            if (other) for (int i = 0; i < B; ++i) { const size_t u = (size_t) (t + i); busL[u] += other->L[u]; busR[u] += other->R[u]; }
            Dsp* m[2] = { master.get(), second.get() };
            for (int i = 0; i < B; ++i) { L[(size_t) (t + i)] = busL[(size_t) (t + i)]; R[(size_t) (t + i)] = busR[(size_t) (t + i)]; }
            for (int k = 0; k < 2; ++k) if (m[k])
            {
                m[k]->setOffline (offline); m[k]->setHostFlags (locked, false); m[k]->setParams (mp.data()); m[k]->setPlayhead (pos0 + t - (playheadLate ? 1024 : 0), clock);
                for (int i = 0; i < B; ++i) { const size_t u = (size_t) (t + i); const double in[8] = { L[u], R[u] }; m[k]->processMulti (in, 2, o); L[u] = o[0]; R[u] = o[1]; }
            }
            if (master) { master->fillView (mv); gain.push_back (mv.masterGainDb); }
        }
        for (auto& s : ch) s.d->fillView (s.v);
        if (second) second->fillView (sv);
        pos0 += 0;
    }
    int lat() const { return 1024 * (1 + (master ? 1 : 0) + (second ? 1 : 0)); }
    // the most the Master's gain moves inside the first `len` seconds of a hit (0.1 = its loud part, 0.3 = into its tail, where the gain may move, slowly)
    double inHits (int a, int b, double len = 0.1, double every = 1.5) const
    {
        double w = 0; for (int h = a; h < b; ++h) { double lo = 99, hi = -99; for (double t = 0.5 + h * every; t < 0.5 + len + h * every; t += block / SR) { const double x = gain[(size_t) std::min<double> ((double) gain.size() - 1, (t * SR + 2048 + 768) / block)]; lo = std::min (lo, x); hi = std::max (hi, x); } w = std::max (w, hi - lo); }
        return w;
    }
    // loudness of the hits a..b (hit times every `every` from 0.5 s) at the Master's output against the layers' own sum
    double off (int a, int b, double every = 1.5) const
    {
        const long x = (long) ((0.45 + a * every) * SR), y = (long) ((0.45 + b * every) * SR), z = lat();
        return lufs (L, R, x + z, y + z) - lufs (rawL, rawR, x, y);
    }
};
static void mixOf (Mixer& m, const std::vector<Layer>& s, std::initializer_list<int> ks) { for (int k : ks) m.add (&s[(size_t) k], preset (kPre[k])); }

//==============================================================================
static void partMemory()
{
    printf ("[memory]\n");
    const double sec = 8.0; const long long n = (long long) (sec * SR);
    for (int set = 0; set < 2; ++set)
    {
        StackOpts o; o.seconds = sec; const auto s = set ? library (sec, 7, 1.5, -9) : makeStack (o);
        double worst = 0, cold = 0;
        for (auto ks : { std::vector<int> { 0, 1, 2 }, std::vector<int> { 0, 2, 4 }, std::vector<int> { 1, 2, 3 } })
        {
            auto build = [&] (Mixer& m) { for (int k : ks) m.add (&s[(size_t) k], preset (kPre[k])); };
            Mixer a; build (a); a.run (n);
            const double loop = a.off (2, 4), first = a.off (0, 1);
            std::vector<std::string> st; for (auto& c : a.ch) st.push_back (c.d->saveExtra());
            // the project opened again and bounced at once
            Mixer b; build (b); b.offline = true; for (size_t i = 0; i < ks.size(); ++i) CHECK (b.ch[i].d->loadExtra (st[i]), "loads");
            b.run (n); const double again = b.off (0, 1); const Sig one = b.L;
            const double ref = a.off (0, 1) - 0; (void) ref;
            // the same first hit as the loop would play it: the instances of a, played on from the top
            a.run (n); const double played = a.off (0, 1);
            worst = std::max (worst, std::abs (again - played)); cold = std::max (cold, std::abs (first - played));
            printf ("  %s %d+%d+%d: first hit fresh %+.2f, loop %+.2f, played again %+.2f, reopened and bounced %+.2f LU\n", set ? "library" : "split  ", ks[0], ks[1], ks[2], first, loop, played, again);
            // a second bounce is the same, bit for bit, and a bounce changes nothing that is saved
            for (size_t i = 0; i < ks.size(); ++i) CHECK (b.ch[i].d->saveExtra() == st[i], "a bounce leaves the memory alone");
            for (auto& c : b.ch) c.d->prepare (SR);
            b.run (n); CHECK (b.L == one, "two bounces are the same");
            // a restart of the engine (Lock Randomness) starts from the memory too, and holds it still
            Mixer c; build (c); c.locked = true; for (size_t i = 0; i < ks.size(); ++i) c.ch[i].d->loadExtra (st[i]);
            c.run (n); const Sig l1 = c.L; Dsp clean; clean.prepare (SR); for (auto& q : c.ch) *q.d = clean;
            c.run (n); CHECK (c.L == l1, "locked: every play the same");
        }
        CHECK (worst < 0.35, "a reopened first hit is the loop's (%.2f dB off)", worst);
        CHECK (cold > 1.0, "a fresh one is not (%.2f dB off): the test sees the fault", cold);
    }
    // what must not load
    {
        StackOpts o; o.seconds = 6; const auto s = makeStack (o); Mixer a; mixOf (a, s, { 0, 1, 2 }); a.run ((long long) (6 * SR));
        const std::string good = a.ch[2].d->saveExtra(); CHECK (good.size() > 500, "something is saved (%zu)", good.size());
        for (const std::string& bad : { std::string ("nonsense"), good.substr (0, 300), good.substr (0, good.size() - 8), good + "zzzzzzzz", std::string ("coven1 7fc00000"), std::string() })
        { Dsp d; d.prepare (SR); CHECK (d.loadExtra (bad), "taken"); auto p = preset (kPre[2]); d.setParams (p.data()); double in[8] = {}, q[8]; for (int i = 0; i < 2000; ++i) { in[0] = in[1] = 0.1; d.processMulti (in, 2, q); CHECK (std::isfinite (q[0]) && (i < 1100 || std::abs (q[0]) < 1), "finite"); } CHECK (d.saveExtra().empty(), "a damaged memory is dropped"); }
        // another role: not used
        Dsp d; d.prepare (SR); d.loadExtra (good); auto p = preset (kPre[0]); p[pRoleShape] = 0; d.setParams (p.data()); View v; double in[8] = {}, q[8]; for (int i = 0; i < 4000; ++i) d.processMulti (in, 2, q); d.fillView (v);
        CHECK (v.lowCutHz == 0 && v.shiftMs == 0, "a memory of another role is not used");
        // another rate
        Dsp h; h.prepare (96000); h.loadExtra (good); auto p2 = preset (kPre[2]); h.setParams (p2.data()); for (int i = 0; i < 9000; ++i) h.processMulti (in, 2, q); h.fillView (v); CHECK (v.lowCutHz > 50, "it works at another rate (%.0f Hz)", v.lowCutHz);
    }
    // alone after having learned: a bounce of one track keeps its cuts for good; played live they go after ten seconds of sound, and come back with the others
    {
        StackOpts o; o.seconds = 34; const auto s = library (34, 7, 1.5, -9); Mixer a; mixOf (a, s, { 0, 1, 2 });
        a.run ((long long) (6 * SR)); const View was = a.ch[2].v; const auto keep = a.ch[2].d->saveExtra();
        a.ch[0].runs = a.ch[1].runs = false; a.pos0 += (long long) (6 * SR); a.run ((long long) (5 * SR)); CHECK (std::abs (a.ch[2].v.lowCutHz - was.lowCutHz) < 1 && a.ch[2].v.holding, "solo for 5 s: holds (%.0f, %.0f Hz)", a.ch[2].v.lowCutHz, was.lowCutHz);
        CHECK (a.ch[2].d->saveExtra() == keep, "a solo is not remembered");
        a.pos0 += (long long) (5 * SR); a.run ((long long) (22 * SR)); CHECK (a.ch[2].v.lowCutHz == 0 && ! a.ch[2].v.holding, "alone for good: lets go");
        a.ch[0].runs = a.ch[1].runs = true; a.pos0 += (long long) (22 * SR); a.run ((long long) (3 * SR)); CHECK (a.ch[2].v.lowCutHz > 50, "back with the others");
        Mixer b; mixOf (b, s, { 2 }); b.offline = true; b.ch[0].d->loadExtra (keep); b.run ((long long) (30 * SR)); CHECK (std::abs (b.ch[0].v.lowCutHz - was.lowCutHz) < 1, "bounced alone: keeps its cuts");
    }
    CHECK (usedSlots() == 0, "slots released");
}
static void partAlign()
{
    printf ("[a late layer moved into place]\n");
    for (int set = 0; set < 2; ++set) for (double late : { 8.0, 4.0, -6.0 })
    {
        const double sec = 24; StackOpts o; o.seconds = sec; auto s = set ? library (sec, 7, 1.5, -9) : makeStack (o);
        const long move = (long) (12 * SR), dl = (long) (late * 0.001 * SR); const Layer in = s[0]; const long n = (long) in.L.size();
        for (long i = 0; i < n; ++i) { const long q = i < move ? i - dl : i; s[0].L[(size_t) i] = q >= 0 && q < n ? in.L[(size_t) q] : 0; s[0].R[(size_t) i] = q >= 0 && q < n ? in.R[(size_t) q] : 0; }
        Mixer a; mixOf (a, s, { 0, 1, 2 }); double found = 0, gone = -1;
        a.at = [&] (Mixer& m, long long t) { View v; m.ch[0].d->fillView (v); if (t < move) found = v.shiftMs; else if (std::abs (v.shiftMs) < 0.5 && gone < 0) gone = (t - move) / SR; else if (std::abs (v.shiftMs) >= 0.5) gone = -1; };
        a.run (n);
        printf ("  %s %+.0f ms: shift %+.2f ms, let go after %.1f s\n", set ? "library" : "split  ", late, found, gone);
        CHECK (gone >= 0 && gone < 8.0, "let go");
        // and one that stays late keeps its shift
        if (std::abs (found) > 0.5) { auto s2 = s; for (long i = 0; i < n; ++i) { const long q = i - dl; s2[0].L[(size_t) i] = q >= 0 && q < n ? in.L[(size_t) q] : 0; s2[0].R[(size_t) i] = q >= 0 && q < n ? in.R[(size_t) q] : 0; } Mixer b; mixOf (b, s2, { 0, 1, 2 }); int lost = 0; b.at = [&] (Mixer& m, long long t) { View v; m.ch[0].d->fillView (v); if (t > 6 * SR && std::abs (v.shiftMs) < 0.5) ++lost; }; b.run (n); CHECK (lost == 0, "still late: the shift stays (%d)", lost); }
    }
}
static void partMatch()
{
    printf ("[match]\n");
    const double sec = 10.5; const long long n = (long long) (sec * SR);
    struct Case { const char* name; double f[3], pan[3]; int d[3]; bool late, noise; int block; };
    const Case cs[] = { { "faders at 0", { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, false, false, 512 }, { "faders 0 -6 +3, panned", { 0, -6, 3 }, { 0.5, 0, -0.4 }, { 0, 0, 0 }, false, false, 512 },
                        { "0 -14 -14", { 0, -14, -14 }, { 0, 0, 0 }, { 0, 0, 0 }, false, false, 128 }, { "delays 333 / 0 / 2348", { 0, -3, 0 }, { 0, 0, 0 }, { 333, 0, 2348 }, false, false, 512 },
                        { "compensated playhead", { 0, 0, -6 }, { 0, 0, 0 }, { 0, 0, 0 }, true, false, 512 }, { "another track on the bus", { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, false, true, 1024 } };
    std::mt19937 r (9); std::normal_distribution<double> g; Layer hum; hum.L.assign ((size_t) n, 0); hum.R = hum.L; { Bi a = lp (3000, 0.7), b = a; for (size_t i = 0; i < (size_t) n; ++i) { hum.L[i] = 0.03 * a.run (g (r)); hum.R[i] = 0.03 * b.run (g (r)); } }
    double worst = 0, before = 0;
    for (int set = 0; set < 2; ++set)
    {
        StackOpts o; o.seconds = sec; const auto s = set ? library (sec, 7, 1.5, -9) : makeStack (o);
        for (const auto& c : cs) for (auto ks : { std::vector<int> { 0, 1, 2 }, std::vector<int> { 0, 2, 4 } })
        {
            Mixer m; for (int i = 0; i < 3; ++i) m.add (&s[(size_t) ks[(size_t) i]], preset (kPre[ks[(size_t) i]]), c.f[i], c.pan[i], c.d[i]);
            m.master = Mixer::make(); m.mp[pGlue] = 0; m.playheadLate = c.late; m.block = c.block; if (c.noise) m.other = &hum;
            m.run (n);
            double ref = 0, got = 0; { const long x = (long) (4.95 * SR), y = (long) (9.45 * SR); double e = 0; (void) e; got = lufs (m.busL, m.busR, x + 1024, y + 1024) - lufs (m.rawL, m.rawR, x, y); ref = m.off (3, 6); }
            double e2 = ref + m.mv.heldBackDb;      // (what the peak rule keeps back is the rule's, not an error)
            if (c.noise) { Mixer q; for (int k : ks) q.add (&s[(size_t) k], preset (kPre[k])); q.master = Mixer::make(); q.mp[pGlue] = 0; q.run (n); e2 = m.mv.masterGainDb - q.mv.masterGainDb; }
            // the gain stands still while a hit sounds, once it has settled
            const double loud = m.inHits (4, 6), tail = m.inHits (4, 6, 0.3);
            printf ("  %s %d+%d+%d %-26s bus %+.2f -> %+.2f LU, gain %+.2f dB, kept back %.1f (moves %.2f in a hit, %.2f with its tail), state %d\n", set ? "library" : "split  ", ks[0], ks[1], ks[2], c.name, got, e2, m.mv.masterGainDb, m.mv.heldBackDb, loud, tail, m.mv.matchState);
            worst = std::max (worst, std::abs (e2)); before = std::max (before, std::abs (got));
            CHECK (std::abs (e2) < 0.6, "%s: matched (%+.2f)", c.name, e2); CHECK (m.mv.matchState == mtHolding, "holding"); CHECK (loud < 0.15 && tail < 0.5, "steady (%.2f, %.2f)", loud, tail);
        }
    }
    printf ("  worst: %.2f LU with Match, %.2f without\n", worst, before);
    // reopened and bounced: the first hit already has its gain, and it does not move at all
    {
        const auto s = library (sec, 7, 1.5, -9); Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.run (n); std::vector<std::string> st; for (auto& c : m.ch) st.push_back (c.d->saveExtra()); const auto ms = m.master->saveExtra(); CHECK (! ms.empty(), "the Master saves too");
        Mixer b; mixOf (b, s, { 0, 1, 2 }); b.master = Mixer::make(); b.offline = true; for (int i = 0; i < 3; ++i) b.ch[(size_t) i].d->loadExtra (st[(size_t) i]); b.master->loadExtra (ms); b.run (n);
        double lo = 99, hi = -99; for (double x : b.gain) { lo = std::min (lo, x); hi = std::max (hi, x); }
        printf ("  bounced after reopening: first hit %+.2f LU, gain %.2f .. %.2f dB\n", b.off (0, 1), lo, hi); CHECK (hi - lo < 1e-6 && std::abs (b.off (0, 1)) < 1.2, "one gain from the first sample");
    }
}
static void partMutes()
{
    printf ("[mutes, solos, the user's own moves]\n");
    const double sec = 21; const long long n = (long long) (sec * SR); const auto s = library (sec, 7, 1.5, -9);
    auto at = [] (const Mixer& m, double t) { return m.gain[(size_t) std::min<double> ((double) m.gain.size() - 1, t * SR / m.block)]; };
    {   // a mute or a solo in the mixer for 3 s: nothing moves
        for (int mode = 0; mode < 2; ++mode)
        {
            Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pGlue] = 0;
            m.at = [mode] (Mixer& q, long long t) { const bool in = t > 9.2 * SR && t < 12.2 * SR; if (mode == 0) q.ch[2].on = ! in; else { q.ch[0].on = ! in; q.ch[1].on = ! in; } };
            m.run (n); printf ("  %s for 3 s: %+.2f before, %+.2f at its end, %+.2f later\n", mode ? "solo" : "mute", at (m, 9.1), at (m, 12.1), at (m, 20)); CHECK (std::abs (at (m, 12.1) - at (m, 9.1)) < 0.4 && std::abs (at (m, 20) - at (m, 9.1)) < 0.7, "holds");
        }
    }
    {   // a layer that stops for good, and a fader moved: it follows
        Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pGlue] = 0; m.at = [] (Mixer& q, long long t) { if (t > 6.2 * SR) q.ch[1].fader = 0.25; }; m.run (n);
        printf ("  a fader moved -12 dB: %+.2f LU at the end\n", m.off (10, 13)); CHECK (std::abs (m.off (10, 13)) < 0.6, "follows a fader");
        Mixer q; mixOf (q, s, { 0, 1, 2 }); q.master = Mixer::make(); q.mp[pGlue] = 0; q.at = [] (Mixer& z, long long t) { if (t > 6.2 * SR) z.ch[1].on = false; }; q.run (n);
        printf ("  a layer muted for good: %+.2f LU at the end\n", q.off (11, 13)); CHECK (std::abs (q.off (11, 13)) < 0.8, "follows a layer that went");
    }
    {   // Make-up on a layer is a level move: the Master lets it stand
        double g[2]; for (int k = 0; k < 2; ++k) { Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pGlue] = 0; if (k) for (auto& c : m.ch) c.p[pOutput] = 4; m.run ((long long) (8 * SR)); g[k] = m.off (2, 4); }
        printf ("  Output +4 dB on every layer: %+.2f -> %+.2f LU\n", g[0], g[1]); CHECK (std::abs (g[1] - g[0] - 4) < 0.4, "the user's moves stand");
    }
    {   // the listen key: the layers raw, at the plain latency, and nothing learned meanwhile
        Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.at = [] (Mixer& q, long long t) { if (t / 512 == 750) q.master->command (Dsp::cmdListenOn); if (t / 512 == 1030) q.master->command (Dsp::cmdListenOff); }; m.run (n);
        double e = 0, d = 0; for (size_t i = (size_t) (8.3 * SR); i < (size_t) (10.9 * SR); ++i) { const double x = m.L[i + 2048] - m.rawL[i]; d += x * x; e += m.rawL[i] * m.rawL[i]; }
        printf ("  listen key: null against the raw layers %.0f dB; gain before %+.2f, after %+.2f\n", db (d / e), at (m, 7.9), at (m, 11.2)); CHECK (db (d / e) < -100, "raw"); CHECK (std::abs (at (m, 7.9) - at (m, 11.2)) < 0.05, "nothing learned");
        // the Master goes away with the key down: the layers come back by themselves
        Mixer z; mixOf (z, s, { 0, 1, 2 }); z.master = Mixer::make(); z.at = [] (Mixer& q, long long t) { if (t / 512 == 300) q.master->command (Dsp::cmdListenOn); if (t / 512 == 400) q.master.reset(); }; z.run ((long long) (6 * SR)); CHECK (! z.ch[0].v.listening, "comes back");
    }
    {   // two Masters in a row: one matches
        Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.second = Mixer::make(); m.mp[pGlue] = 0; m.run ((long long) (11 * SR));
        printf ("  two Masters: %+.2f LU, states %d %d\n", m.off (4, 6), m.mv.matchState, m.sv.matchState); CHECK (std::abs (m.off (4, 6)) < 0.6, "matched once"); CHECK ((m.mv.matchState == mtOther) != (m.sv.matchState == mtOther), "one stands down");
    }
    {   // no timeline (the host stands still): it holds what it had and does no harm
        Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.clock = false; m.mp[pGlue] = 0; m.run ((long long) (6 * SR)); CHECK (std::abs (m.mv.masterGainDb) < 1e-9, "no clock: no gain (%.2f)", m.mv.masterGainDb);
    }
}
static void partGlue()
{
    printf ("[glue]\n");
    const double sec = 9.5; const long long n = (long long) (sec * SR);
    for (int set = 0; set < 2; ++set) for (double pk : { -3.0, -15.0 }) for (float g : { 0.0f, 35.0f, 100.0f })
    {
        const auto s = set ? library (sec, 7, 1.5, pk) : [&] { StackOpts o; o.seconds = sec; auto q = makeStack (o); for (auto& l : q) { double p = 0; for (double x : l.L) p = std::max (p, std::abs (x)); const double k = std::pow (10.0, pk / 20) / p; for (auto& x : l.L) x *= k; for (auto& x : l.R) x *= k; } return q; }();
        Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pGlue] = g; double most = 0; m.at = [&] (Mixer& q, long long t) { if (t > 5 * SR) most = std::max (most, (double) q.mv.glueGrDb); }; m.run (n);
        auto peak = [&] (const Sig& a, const Sig& b, long x, long y) { double p = 0; for (long i = x; i < y; ++i) p = std::max ({ p, std::abs (a[(size_t) i]), std::abs (b[(size_t) i]) }); return 20 * std::log10 (p); };
        const long x = (long) (4.9 * SR), y = (long) (9.2 * SR); const double pr = peak (m.rawL, m.rawR, x, y), po = peak (m.L, m.R, x + 2048, y + 2048);
        const double loud = m.inHits (4, 6), tail = m.inHits (4, 6, 0.3);
        printf ("  %s layers at %.0f dBFS, glue %3.0f %%: takes %.1f dB, gives back %.1f, %+.2f LU, peak %+.1f -> %+.1f dBFS, kept back %.1f, gains move %.2f in a hit, %.2f with its tail\n", set ? "library" : "split  ", pk, g, most, m.mv.glueMakeDb, m.off (3, 5), pr, po, m.mv.heldBackDb, loud, tail);
        if (g == 35) CHECK (most > 0.4 && most < 2.6, "a touch (%.1f dB)", most); if (g == 100) CHECK (most > 2.5 && most < 9, "a firm hold (%.1f dB)", most);
        CHECK (po <= (pr < -1 ? -1.0 : pr + (g == 100 ? 3.2 : 2.4)) + 0.3, "peaks (%+.1f against %+.1f)", po, pr); CHECK (loud < 0.15 && tail < 0.5, "steady gains (%.2f, %.2f)", loud, tail);
    }
    // surround: all speakers by the same gain, the LFE does not trigger it
    {
        auto d = Mixer::make(); d->setOutput (sk::OutMode::surround71, 0); auto p = preset ("Stack Master"); p[pGlue] = 100; std::mt19937 r (4); std::normal_distribution<double> g; double o[8]; std::vector<std::array<double, 8>> q ((size_t) 200000); double rmin = 1e9, rmax = 0; bool lfe = true;
        for (int pass = 0; pass < 2; ++pass)
        {
            auto e = Mixer::make(); e->setOutput (sk::OutMode::surround71, 0);
            for (int i = 0; i < 200000; ++i)
            {
                if (i % 256 == 0) { e->setParams (p.data()); e->setPlayhead (i, true); }
                double in[8]; const double env = std::exp (-(i % 48000) / 9000.0); for (int c = 0; c < 8; ++c) in[c] = pass ? (c == 3 ? 0.9 * std::sin (i * 0.0065) : 0.0) : 0.2 * env * g (r);
                e->processMulti (in, 8, o); for (int c = 0; c < 8; ++c) q[(size_t) i][(size_t) c] = in[c];
                if (i < 100000 || i < 1024) continue; const auto& dl = q[(size_t) (i - 1024)];
                if (pass == 0) { double k0 = o[0] / dl[0]; for (int c = 1; c < 8; ++c) if (std::abs (dl[(size_t) c]) > 1e-3 && std::abs (dl[0]) > 1e-3) { const double k = o[c] / dl[(size_t) c]; rmin = std::min (rmin, k / k0); rmax = std::max (rmax, k / k0); } }
                else if (std::abs (o[3] - dl[3]) > 1e-9) lfe = false;
            }
        }
        printf ("  7.1: gains alike within %.1g; the LFE alone %s\n", rmax - rmin, lfe ? "passes untouched" : "is held"); CHECK (rmax - rmin < 1e-9, "one gain for all speakers"); CHECK (lfe, "the LFE does not trigger it");
    }
}
// layers whose own sum peaks over 0 dBFS: the peak rule holds something back; it must not wander from hit to hit, and it must survive a reopening
static void partHot()
{
    printf ("[hot layers]\n");
    const double sec = 20; const long long n = (long long) (sec * SR);
    for (int set = 0; set < 2; ++set) for (float g : { 0.0f, 35.0f })
    {
        const auto s = set ? library (sec, 7, 1.5, -2) : [&] { StackOpts o; o.seconds = sec; return makeStack (o); }();
        Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pGlue] = g; m.run (n);
        double lo = 99, hi = -99; int hops = 0; double last = 0; for (int h = 5; h < 13; ++h) { const double x = m.gain[(size_t) ((0.55 + h * 1.5) * SR + 2816) / (size_t) m.block]; if (h > 5 && std::abs (x - last) > 0.5) ++hops; last = x; lo = std::min (lo, x); hi = std::max (hi, x); }
        Mixer r; mixOf (r, s, { 0, 1, 2 }); r.master = Mixer::make(); r.mp[pGlue] = g; r.offline = true; for (size_t i = 0; i < 3; ++i) r.ch[i].d->loadExtra (m.ch[i].d->saveExtra()); r.master->loadExtra (m.master->saveExtra()); r.run ((long long) (1.5 * SR));
        printf ("  %s glue %2.0f %%: raw peak %+.1f, kept back %.1f, gain %+.2f .. %+.2f dB over eight hits, %d hops; reopened %+.2f against %+.2f\n", set ? "library" : "split  ", g, m.mv.rawPeakDb, m.mv.heldBackDb, lo, hi, hops, r.mv.masterGainDb, m.mv.masterGainDb);
        CHECK (hops <= 1, "the level does not wander (%d hops)", hops); CHECK (std::abs (r.mv.masterGainDb - m.mv.masterGainDb) < 0.1, "reopens at its gain");
    }
}
static void partSafety()
{
    printf ("[quick hits, drones, order, block sizes, rates, stress]\n");
    {   // footsteps every 0.35 s, and a steady sound
        const double sec = 16; const long long n = (long long) (sec * SR);
        const auto s = library (sec, 7, 0.35, -9); Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pGlue] = 0; m.run (n);
        const long x = (long) (11 * SR), y = (long) (15 * SR); const double e = lufs (m.L, m.R, x + 2048, y + 2048) - lufs (m.rawL, m.rawR, x, y); printf ("  hits every 0.35 s: %+.2f LU\n", e); CHECK (std::abs (e) < 0.7, "quick hits");
        std::vector<Layer> d (3); std::mt19937 r (2); std::normal_distribution<double> g; for (int k = 0; k < 3; ++k) { d[(size_t) k].L.assign ((size_t) n, 0); d[(size_t) k].R = d[(size_t) k].L; Bi a = lp (400 * std::pow (4, k), 0.7), b = a; for (size_t i = 4000; i < (size_t) n; ++i) { d[(size_t) k].L[i] = 0.12 * a.run (g (r)); d[(size_t) k].R[i] = 0.12 * b.run (g (r)); } }
        Mixer q; q.add (&d[0], preset (kPre[1])); q.add (&d[1], preset (kPre[2])); q.add (&d[2], preset (kPre[4])); q.master = Mixer::make(); q.run (n);
        double step = 0; for (size_t i = 1; i < q.gain.size(); ++i) step = std::max (step, std::abs (q.gain[i] - q.gain[i - 1]) * SR / q.block); const double e2 = lufs (q.L, q.R, x + 2048, y + 2048) - lufs (q.rawL, q.rawR, x, y);
        printf ("  a drone: %+.2f LU, the gain never faster than %.1f dB a second\n", e2, step); CHECK (std::abs (e2) < 0.8 && step < 6.5, "drone");
    }
    {
        const auto s = library (7, 7, 1.5, -9); const long long n = (long long) (7 * SR); Sig ref;
        struct C { int b; bool sh; }; for (C c : { C { 512, false }, C { 512, true }, C { 64, true }, C { 2048, false }, C { 777, true } })
        { Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.block = c.b; m.shuffle = c.sh; m.run (n); if (ref.empty()) ref = m.L; else { double w = 0; for (size_t i = 0; i < ref.size(); ++i) w = std::max (w, std::abs (ref[i] - m.L[i])); printf ("  block %d%s: %.2g apart\n", c.b, c.sh ? ", any order" : "", w); CHECK (w < 1e-9, "the same whatever the order and block (%.2g)", w); } }
    }
    {   // anything goes: finite, bounded, slots given back
        const auto s = library (4, 9, 0.7, -3); std::mt19937 r (77); std::vector<std::unique_ptr<Dsp>> v; std::vector<std::vector<float>> p; long long t = 0; bool ok = true; double o[8];
        for (int cyc = 0; cyc < 2500; ++cyc)
        {
            if (v.size() < 11 && r() % 20 == 0) { v.push_back (Mixer::make()); auto q = defaults(); q[pRole] = (float) (r() % 8); p.push_back (q); }
            if (! v.empty() && r() % 60 == 0) { const size_t k = r() % v.size(); v.erase (v.begin() + (long) k); p.erase (p.begin() + (long) k); }
            if (r() % 90 == 0) t = r() % 150000;
            const int B = 1 + (int) (r() % 900);
            for (size_t k = 0; k < v.size(); ++k)
            {
                if (r() % 15 == 0) { const int i = (int) (r() % kNumParams); if (i != pGroup) p[k][(size_t) i] = kParams[i].lo + (float) (r() % 1001) / 1000.0f * (kParams[i].hi - kParams[i].lo); }
                if (r() % 50 == 0) v[k]->command ((int) (r() % 6)); if (r() % 80 == 0) { const auto e = v[r() % v.size()]->saveExtra(); v[k]->loadExtra (e); } if (r() % 200 == 0) v[k]->prepare (SR);
                v[k]->setOffline (r() % 9 == 0); v[k]->setHostFlags (r() % 5 == 0, r() % 7 == 0); v[k]->setParams (p[k].data()); v[k]->setPlayhead (t, r() % 30 != 0);
                const Layer& l = s[k % kNL]; for (int i = 0; i < B; ++i) { const size_t u = (size_t) ((t + i) % (long long) l.L.size()); const double in[8] = { l.L[u], l.R[u] }; v[k]->processMulti (in, 2, o); if (! std::isfinite (o[0]) || std::abs (o[0]) > 60) ok = false; }
                View w; v[k]->fillView (w); if (! std::isfinite (w.masterGainDb) || ! std::isfinite (w.stackLossDb)) ok = false;
            }
            t += B;
        }
        CHECK (ok, "stress"); v.clear(); CHECK (usedSlots() == 0, "slots given back");
    }
    {   // CPU, 8 layers and their Master
        const auto s = library (4, 7, 1.5, -9); Mixer m; for (int k = 0; k < 8; ++k) m.add (&s[(size_t) (k % kNL)], preset (kPre[k % kNL])); m.master = Mixer::make(); auto t0 = std::clock(); m.run ((long long) (4 * SR)); const double all = (double) (std::clock() - t0) / CLOCKS_PER_SEC;
        Mixer q; for (int k = 0; k < 8; ++k) q.add (&s[(size_t) (k % kNL)], preset (kPre[k % kNL])); t0 = std::clock(); q.run ((long long) (4 * SR)); const double lay = (double) (std::clock() - t0) / CLOCKS_PER_SEC;
        printf ("  CPU: a layer %.1f %%, the Master of eight %.1f %% of one core\n", 100 * lay / 4 / 8, 100 * (all - lay) / 4); CHECK ((all - lay) / 4 < 0.08, "the Master's CPU");
    }
}
static void partOld()
{
    printf ("[an old Master: Match and Glue off]\n");
    const auto s = library (5, 7, 1.5, -9); Mixer m; mixOf (m, s, { 0, 1, 2 }); m.master = Mixer::make(); m.mp[pMatch] = m.mp[pGlue] = 0; m.run ((long long) (5 * SR)); bool same = true; for (size_t i = 0; i + 1024 < m.L.size(); ++i) if (m.L[i + 1024] != m.busL[i] || m.R[i + 1024] != m.busR[i]) same = false; CHECK (same, "bit exact");
    // switched off while it plays: exact again
    Mixer q; mixOf (q, s, { 0, 1, 2 }); q.master = Mixer::make(); q.at = [] (Mixer& z, long long t) { if (t > 3 * SR) z.mp[pMatch] = z.mp[pGlue] = 0; }; q.run ((long long) (5 * SR)); same = true; for (size_t i = (size_t) (4.5 * SR); i + 1024 < q.L.size(); ++i) if (q.L[i + 1024] != q.busL[i]) same = false; CHECK (same, "exact again after switching off");
}
int main (int c, char** v)
{
    const std::string w = c > 1 ? v[1] : "";
    struct P { const char* n; void (*f)(); }; const P ps[] = { { "memory", partMemory }, { "align", partAlign }, { "match", partMatch }, { "mutes", partMutes }, { "glue", partGlue }, { "hot", partHot }, { "safety", partSafety }, { "old", partOld } };
    for (const auto& p : ps) if (w.empty() || w == p.n) p.f();
    printf ("%d checks, %d failed\n", checks, fails); return fails != 0;
}
