// Conclave: Iron, Strings and Breath, tested without JUCE.
// usage: spirit_physical_test [iron|strings|breath|all] [safety|pitch|level|jump|ties|repeat|cpu|clips|all] [folder for clips]
// "safety" is the long one; the engines can run side by side.
#include "SpiritIron.h"
#include "SpiritStrings.h"
#include "SpiritBreath.h"
#include "ConclaveParams.h"
#include <chrono>
#include <cstdlib>
#include <functional>
#include <new>
using namespace cnc;

static long gAllocs = 0;
void* operator new (std::size_t n) { ++gAllocs; void* p = std::malloc (n ? n : 1); if (! p) throw std::bad_alloc(); return p; }
void* operator new (std::size_t n, std::align_val_t a) { ++gAllocs; void* p = std::aligned_alloc ((std::size_t) a, (n + (std::size_t) a - 1) / (std::size_t) a * (std::size_t) a); if (! p) throw std::bad_alloc(); return p; }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete (void* p, std::align_val_t) noexcept { std::free (p); }
void operator delete (void* p, std::size_t, std::align_val_t) noexcept { std::free (p); }

static int gFail = 0;
static void check (bool ok, const std::string& what) { if (! ok) { ++gFail; if (gFail < 60) std::printf ("  FAIL %s\n", what.c_str()); } }
static std::string fmt (const char* f, double a = 0, double b = 0, double c = 0, double d = 0) { char s[256]; std::snprintf (s, sizeof s, f, a, b, c, d); return s; }

static std::unique_ptr<Spirit> make (int e) { if (e == eIron) return std::make_unique<SpiritIron>(); if (e == eStrings) return std::make_unique<SpiritStrings>(); return std::make_unique<SpiritBreath>(); }
static double noteHz (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); }

struct Rig
{
    int e; double sr; std::unique_ptr<Spirit> s; float dial[kDials], opt[kOpts] {}; double note = 60; float vel = 100.0f / 127.0f;
    std::vector<float> L, R; std::function<void (Rig&, int, SpiritBlock&)> hook; float exc[kBlock] {}, fm[kBlock] {}, hz[kBlock] {};
    Rig (int eng, double rate, int kind = 0) : e (eng), sr (rate), s (make (eng)) { s->prepare (sr, 2); opt[0] = (float) (e == eIron ? 0 : kind); for (int d = 0; d < kDials; ++d) dial[d] = dialInfo (e, d, kind).def; }
    double hold = 1.0;
    float peak = 0; bool finite = true;
    void go (double seconds, std::uint32_t seed = 7, bool keep = true, double stopAfterSilent = 0)
    {
        NoteInfo ni; ni.note = (int) note; ni.velocity = vel; ni.hz = (float) noteHz (note); s->start (ni, nullptr, seed);
        L.clear(); R.clear(); peak = 0; finite = true; silentAt = -1; const int blocks = (int) (seconds * sr / kBlock), rel = (int) (hold * sr / kBlock);
        float l[kBlock], r[kBlock];
        if (keep) { L.reserve ((size_t) blocks * kBlock); R.reserve ((size_t) blocks * kBlock); }
        const long before = gAllocs;
        for (int b = 0; b < blocks; ++b)
        {
            if (b == rel) s->release();
            SpiritBlock k; for (auto& h : hz) h = (float) noteHz (note);
            k.pitchHz = hz; std::memcpy (k.dial, dial, sizeof dial); std::memcpy (k.opt, opt, sizeof opt); k.outL = l; k.outR = r;
            if (hook) hook (*this, b, k);
            s->render (k);
            for (int i = 0; i < kBlock; ++i) { if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) finite = false; peak = std::max (peak, std::max (std::abs (l[i]), std::abs (r[i]))); }
            if (keep) { L.insert (L.end(), l, l + kBlock); R.insert (R.end(), r, r + kBlock); }
            if (b > rel && s->silent()) { silentAt = (b - rel) * kBlock / sr; if (stopAfterSilent >= 0 && ! keep) break; }
            else if (b > rel) silentAt = -1;
        }
        allocs = gAllocs - before;
    }
    double silentAt = -1; long allocs = 0;
};

static double db (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }
// amplitude and phase of one frequency under a Hann window
static double tone (const std::vector<float>& x, double sr, double t, double len, double f, double* ph = nullptr)
{
    const int a = (int) (t * sr), n = std::min ((int) (len * sr), (int) x.size() - a); if (n < 16) return 0;
    double re = 0, im = 0, c = 1, s = 0, wc = 1, ws = 0; const double dc = std::cos (6.283185307179586 * f / sr), ds = std::sin (6.283185307179586 * f / sr), hc = std::cos (6.283185307179586 / n), hs = std::sin (6.283185307179586 / n);
    for (int i = 0; i < n; ++i) { const double v = x[(size_t) (a + i)] * (0.5 - 0.5 * wc); re += v * c; im -= v * s; double q = c * dc - s * ds; s = s * dc + c * ds; c = q; q = wc * hc - ws * hs; ws = ws * hc + wc * hs; wc = q; }
    if (ph) *ph = std::atan2 (im, re);
    return 4.0 / n * std::sqrt (re * re + im * im);
}
// cents of the strongest partial near f (within 2.5 semitones), by the turn of its phase between two windows
static double centsOff (const std::vector<float>& x, double sr, double t, double len, double f, double* amp = nullptr)
{
    const double step = 0.4 / len; double best = 0, bf = f;
    const int K = std::min (90, (int) std::ceil (f * 0.155 / step));
    for (int k = -K; k <= K; ++k) { const double g = f + k * (f * 0.155 / K); const double a = tone (x, sr, t, len, g); if (a > best) { best = a; bf = g; } }
    for (double hop : { 0.02, 0.1 * len + 0.01, 0.4 * len })
    {
        hop = std::floor (hop * sr) / sr;
        double p0, p1; tone (x, sr, t, len, bf, &p0); tone (x, sr, t + hop, len, bf, &p1);
        double d = p1 - p0 - 6.283185307179586 * bf * hop; d -= 6.283185307179586 * std::round (d / 6.283185307179586); bf += d / (6.283185307179586 * hop);
    }
    if (amp) *amp = best;
    return 1200.0 * std::log2 (bf / f);
}
static void wav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) { check (false, "cannot write " + path); return; }
    auto u32 = [&] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [&] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const std::uint32_t bytes = (std::uint32_t) L.size() * 6; std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 ((std::uint32_t) sr); u32 ((std::uint32_t) sr * 6); u16 (6); u16 (24); std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (size_t i = 0; i < L.size(); ++i) for (float v : { L[i], R[i] }) { const int q = (int) std::lrint (std::max (-1.0f, std::min (1.0f, v)) * 8388607.0f); std::fwrite (&q, 3, 1, f); }
    std::fclose (f);
}

struct Mode { int e, kind; const char* name; };
static const Mode kModes[] = { { eIron, 0, "iron" }, { eStrings, 0, "plucked" }, { eStrings, 1, "bowed" }, { eBreath, 0, "reed" }, { eBreath, 1, "lips" }, { eBreath, 2, "flute" } };
static const double kRates[] = { 44100, 48000, 88200, 96000 };

static void safety (const Mode& m)
{
    double worst = 0, longest = 0; int runs = 0, never = 0; std::string wl, ll;
    // every dial at its ends and middle, all ten notes, all four rates; the options turn along
    static const int notes[] = { 12, 24, 36, 48, 60, 72, 84, 96, 108, 120 };
    int turn = 0;
    for (int ri = 0; ri < 4; ++ri)
    {
        Rig r (m.e, kRates[ri], m.kind);
        for (int d = -1; d < kDials; ++d) for (int v = 0; v < 3; ++v) for (int q = 0; q < 10; ++q)
        {
            for (int k = 0; k < kDials; ++k) r.dial[k] = dialInfo (m.e, k, m.kind).def;
            const auto& di = dialInfo (m.e, d < 0 ? 0 : d, m.kind);
            if (d < 0) { for (int k = 0; k < kDials; ++k) { const auto& o = dialInfo (m.e, k, m.kind); r.dial[k] = v == 0 ? o.lo : v == 2 ? o.hi : warp (0.5f, o.lo, o.hi, o.centre); } }
            else r.dial[d] = v == 0 ? di.lo : v == 2 ? di.hi : warp (0.5f, di.lo, di.hi, di.centre);
            for (int k = 0; k < kOpts; ++k) r.opt[k] = 0;
            const int o = turn;
            if (m.e == eIron) { r.opt[0] = (float) (o % 4); r.opt[1] = (float) (o / 4 % 8); r.opt[2] = (float) (o / 3 % 4); r.opt[4] = (float) (o % 21); }
            else if (m.e == eStrings) { r.opt[0] = (float) m.kind; r.opt[1] = (float) (o % 4); r.opt[2] = (float) (o / 2 % 2); r.opt[3] = (float) (o * 7 % 51); r.opt[4] = (float) (o % 3); }
            else { r.opt[0] = (float) m.kind; r.opt[1] = (float) (o % 3); r.opt[2] = (float) (o / 3 % 4); r.opt[3] = (float) (o * 25 % 125); r.opt[4] = (float) (o * 35 % 105); }
            r.note = notes[q]; r.vel = turn % 3 == 2 ? 1.0f : 100.0f / 127.0f; r.hold = d == 3 || turn % 4 ? 0.35 : 0.8; ++turn;
            r.go (r.hold + 3.0, (std::uint32_t) turn, false); ++runs;
            const std::string id = std::string (m.name) + fmt (" dial %.0f at %.0f, note %.0f, %.0f Hz", d + 1, v, r.note, kRates[ri]);
            check (r.finite, id + " not finite"); check (r.peak < 1.995f, id + fmt (" peak %.1f dB", db (r.peak)));
            check (r.allocs == 0, id + " allocates");
            if (r.peak > worst) { worst = r.peak; wl = id; }
            if (r.silentAt < 0) { ++never; check (false, id + " not silent 3 s after release"); } else if (r.silentAt > longest) { longest = r.silentAt; ll = id; }
        }
    }
    // everything moving at once, every block, with all options jumping now and then
    for (int seed = 0; seed < 12; ++seed)
    {
        Rig r (m.e, kRates[seed & 3], m.kind); r.note = 24 + seed * 8; r.hold = 2.0; fgd::Rng g ((std::uint32_t) seed + 5u);
        r.hook = [&] (Rig& q, int b, SpiritBlock& k)
        {
            for (int d = 0; d < kDials; ++d) { const auto& o = dialInfo (m.e, d, m.kind); if (g.next() < 0.2) q.dial[d] = warp ((float) g.next(), o.lo, o.hi, o.centre); k.dial[d] = q.dial[d]; }
            if (g.next() < 0.02) for (int o = m.e == eIron ? 0 : 1; o < kOpts; ++o) q.opt[o] = (float) (int) (g.next() * 5);
            for (int i = 0; i < kBlock; ++i) { q.hz[i] = (float) (noteHz (q.note) * std::pow (2.0, 1.5 * std::sin (b * 0.05 + i * 0.05 / kBlock))); q.fm[i] = (float) g.sym(); q.exc[i] = (float) g.sym(); }
            std::memcpy (k.opt, q.opt, sizeof q.opt); if (b % 400 < 200) k.fm = q.fm; if (b % 300 < 100) k.excite = q.exc; if (g.next() < 0.03) { k.strikeAt = (int) (g.next() * 32); k.strikeVel = (float) g.next(); }
            if (b > (int) (q.hold * q.sr / kBlock)) { k.fm = nullptr; k.excite = nullptr; k.strikeAt = -1; }
        };
        r.go (6.0, (std::uint32_t) seed, false); check (r.finite && r.peak < 1.995f, std::string (m.name) + fmt (" wild %.0f: peak %.1f dB", seed, db (r.peak)));
        check (r.silentAt >= 0, std::string (m.name) + fmt (" wild %.0f: never silent", seed)); worst = std::max (worst, (double) r.peak);
    }
    std::printf ("%-8s safety: %d runs, highest peak %.1f dBFS (%s); longest to silent() after release %.2f s (%s)\n", m.name, runs, db (worst), wl.c_str(), longest, ll.c_str());
}

static void pitch (const Mode& m)
{
    std::printf ("%-8s pitch, cents off (C1 to C7, 44.1 and 96 kHz):", m.name); double worst = 0;
    for (double sr : { 44100.0, 96000.0 }) for (int n = 24; n <= 96; n += 6)
    {
        Rig r (m.e, sr, m.kind); r.note = n; r.hold = 9; if (m.e == eIron) r.dial[10] = 10;
        if (m.e == eBreath) r.dial[1] = 0;          // no vibrato: its sidebands are stronger than the note itself high up
        r.go (2.2);
        double a; const double c = centsOff (r.L, sr, 0.9, 0.7, noteHz (n), &a); worst = std::max (worst, std::abs (c)); std::printf (" %.1f", c);
        check (std::abs (c) <= 2.0, std::string (m.name) + fmt (" note %.0f at %.0f: %.1f cents (level %.0f dB)", n, sr, c, db (a)));
    }
    std::printf ("  worst %.2f\n", worst);
    // each dial at its ends: is the note still the note?
    std::printf ("%-8s pitch with a dial at its ends (C2 C4 C6, 48 kHz):", m.name);
    for (int d = 0; d < kDials; ++d) for (int v = 0; v < 2; ++v)
    {
        const auto& o = dialInfo (m.e, d, m.kind); double w = 0; int silent = 0;
        for (int n : { 36, 60, 84 }) { Rig r (m.e, 48000, m.kind); r.note = n; r.hold = 9; r.dial[d] = v ? o.hi : o.lo; r.go (1.5); double a; const double c = centsOff (r.L, 48000, 0.7, 0.5, noteHz (n), &a); if (a < 1.0e-3) ++silent; else if (std::abs (c) > std::abs (w)) w = c; }
        std::printf (" %s %s %.1f%s", o.name, v ? "hi" : "lo", w, silent ? "(quiet)" : ""); if (! v) std::printf (" /"); else std::printf (";");
    }
    std::printf ("\n");
}

// mean difference in dB over the bands where either sound is within 50 dB of its loudest band
static double differ (const std::vector<double>& a, const std::vector<double>& b)
{
    const double ta = *std::max_element (a.begin(), a.end()) - 50, tb = *std::max_element (b.begin(), b.end()) - 50; double s = 0; int n = 0;
    for (size_t i = 0; i < a.size(); ++i) if (a[i] > ta || b[i] > tb) { s += std::abs (std::max (a[i], ta) - std::max (b[i], tb)); ++n; }
    return n ? s / n : 0;
}

static void level (const Mode& m)
{
    std::printf ("%-8s default peaks, velocity 100, C1 to C8 by octave:", m.name);
    for (int n = 24; n <= 108; n += 12) { double lo = 99, hi = -99; for (double sr : kRates) for (int s = 0; s < 2; ++s) { Rig r (m.e, sr, m.kind); r.note = n; r.hold = 9; r.go (1.5, (std::uint32_t) (s * 991 + 3)); lo = std::min (lo, db (r.peak)); hi = std::max (hi, db (r.peak)); }
        std::printf (" %.1f..%.1f", lo, hi); check (lo >= -15.0 && hi <= -9.0, std::string (m.name) + fmt (" default level at note %.0f: %.1f to %.1f dB", n, lo, hi)); }
    // every semitone C1 to C7, not only the Cs
    double lo = 99, hi = -99; int ln = 0, hn = 0;
    for (int n = 24; n <= 96; ++n) for (double sr : { 48000.0, 96000.0 }) for (int s = 0; s < 2; ++s)
    {
        Rig r (m.e, sr, m.kind); r.note = n; r.hold = 9; r.go (1.5, (std::uint32_t) (n * 991 + s * 57 + 3)); const double p = db (r.peak);
        if (p < lo) { lo = p; ln = n; }
        if (p > hi) { hi = p; hn = n; }
        check (p >= -15.0 && p <= -9.0, std::string (m.name) + fmt (" default level at note %.0f, %.0f Hz: %.1f dB", n, sr, p));
    }
    std::printf ("\n%-8s every semitone C1 to C7: %.1f (note %d) to %.1f dB (note %d)", m.name, lo, ln, hi, hn);
    std::printf ("\n%-8s every dial, change against default at C4 (level dB lo/hi, spectrum difference dB lo/hi):", m.name);
    auto spec = [] (const Rig& r, std::vector<double>& s) { s.clear(); for (double f = 60; f < 16000; f *= 1.122) { double p = 0; for (int k = 0; k < 3; ++k) { const double g = f * (1.0 + 0.037 * k); p += std::pow (tone (r.L, r.sr, 0.0, 0.5, g), 2) + std::pow (tone (r.R, r.sr, 0.0, 0.5, g), 2) + std::pow (tone (r.L, r.sr, 0.5, 0.7, g), 2); } s.push_back (10 * std::log10 (p + 1e-10)); } };
    Rig ref (m.e, 48000, m.kind); ref.hold = 0.9; ref.go (1.4); std::vector<double> a, b, low; spec (ref, a);
    { Rig r (m.e, 48000, m.kind); r.hold = 0.9; r.note = 36; r.dial[0] = 100; if (m.e == eIron) r.go (1.4), spec (r, low); }     // Iron's Modes: at C2 with a hard hit, where there are more than eight to hear
    for (int d = 0; d < kDials; ++d)
    {
        const auto& o = dialInfo (m.e, d, m.kind); double lv[2], df[2];
        for (int v = 0; v < 2; ++v) { Rig r (m.e, 48000, m.kind); r.hold = 0.9; r.dial[d] = v ? o.hi : o.lo; const bool md = m.e == eIron && d == 5, atk = m.e == eBreath && d == 9 && m.kind == 2; if (md) { r.note = 36; r.dial[0] = 100; } r.go (1.4); spec (r, b); lv[v] = db (r.peak); df[v] = differ (md ? low : a, b); if (atk) { double x[2]; const Rig* q[2] = { &ref, &r }; for (int k = 0; k < 2; ++k) { double e = 0; for (int i = 0; i < 4800; ++i) e += q[k]->L[(size_t) i] * q[k]->L[(size_t) i]; x[k] = 10 * std::log10 (e / 4800 + 1e-12); } df[v] = std::abs (x[1] - x[0]); } }     // the chiff lives in the first 100 ms: compare the level there
        std::printf (" %s %.0f/%.0f %.1f/%.1f;", o.name, lv[0], lv[1], df[0], df[1]);
        check (std::max (df[0], df[1]) > 0.7, std::string (m.name) + " " + o.name + " does nothing audible");
    }
    std::printf ("\n%-8s options at C4 (peak dB, spectrum difference dB):", m.name);
    static const std::vector<std::pair<int, int>> list[3] = { { {0,1},{0,2},{0,3},{1,1},{1,2},{1,3},{1,4},{1,5},{1,6},{1,7},{2,1},{2,2},{2,3},{3,1},{4,10},{4,20} }, { {1,1},{1,2},{1,3},{2,1},{3,20},{4,1},{4,2},{5,1} }, { {1,1},{1,2},{2,1},{2,2},{2,3},{3,100},{4,100} } };
    for (auto p : list[m.e - eIron])
    {
        Rig r (m.e, 48000, m.kind); r.hold = 0.9; if (m.e == eStrings && p.first == 3) r.opt[2] = 1; r.opt[p.first] = (float) p.second; r.go (1.4); spec (r, b); const double q = differ (a, b);
        std::printf (" o%d=%d %.0f %.1f;", p.first + 1, p.second, db (r.peak), q);
    }
    std::printf ("\n");
}

// every dial thrown from one end to the other in one block, as a preset or an automation step does: is there a tick? The third
// difference picks out corners; it is set against the loudest the sound makes by itself before and after.
static void jump (const Mode& m)
{
    std::printf ("%-8s dials thrown end to end, corner over the sound's own, dB:", m.name);
    for (int d = 0; d < kDials; ++d)
    {
        const auto& o = dialInfo (m.e, d, m.kind); double worst = -99, tick = -99;
        for (int dir = 0; dir < 2; ++dir) for (int note : { 48, 72 })
        {
            Rig r (m.e, 48000, m.kind); r.note = note; r.hold = 9; const float a = dir ? o.hi : o.lo, z = dir ? o.lo : o.hi;
            r.hook = [=] (Rig&, int b, SpiritBlock& k) { k.dial[d] = b < 900 ? a : z; }; r.go (1.2); const int J = 900 * kBlock;
            auto most = [&] (int from, int to) { double v = 1.0e-5; for (int i = from; i < to; ++i) v = std::max (v, (double) std::abs (r.L[(size_t) i] - 3 * r.L[(size_t) i - 1] + 3 * r.L[(size_t) i - 2] - r.L[(size_t) i - 3])); return v; };
            const double at = most (J - 4, J + 2400), over = db (at) - db (std::max (most (J - 4800, J - 10), most (J + 4800, J + 14400)));
            if (over > worst) worst = over;
            if (over > 9.0 && db (at) > tick) tick = db (at);
        }
        std::printf (" %s %.0f", o.name, worst); if (tick > -99) std::printf (" (at %.0f dBFS)", tick);
        std::printf (";");
        check (tick < -35.0, std::string (m.name) + " " + o.name + fmt (" ticks: %.0f dB over the sound, at %.0f dBFS", worst, tick));
    }
    std::printf ("\n");
}

static void ties (const Mode& m)
{
    for (double sr : kRates) for (int n : { 24, 48, 72, 96 }) for (int kind = 0; kind < 6; ++kind)
    {
        Rig r (m.e, sr, m.kind); r.note = n; r.hold = 1.2; fgd::Rng g (9); float vo[kBlock], vi[kBlock]; bool vf = true; double vp = 0, vs = 0; int vn = 0; double ph = 0;
        r.hook = [&] (Rig& q, int b, SpiritBlock& k)
        {
            for (int i = 0; i < kBlock; ++i)
            {
                ph += noteHz (n) / sr; const double pulse = std::fmod (ph, 1.0) < 0.1 ? 1.0 : -0.1;
                const double x = kind == 1 || kind == 4 ? pulse : kind == 5 ? std::sin (6.283185 * ph) : g.sym(); q.exc[i] = q.fm[i] = vi[i] = (float) x;
            }
            const bool on = b * kBlock < (int) (sr * 1.2); if (on && kind < 2) k.excite = q.exc; if (on && kind == 5) k.excite = q.exc; if (on && (kind == 2 || kind == 4)) k.fm = q.fm; if (on && kind == 3 && b % 40 == 0) { k.strikeAt = b % 32; k.strikeVel = 0.8f; }
            if (on) { q.s->bodyFilter (vi, vo, kBlock); for (float v : vo) { if (! std::isfinite (v)) vf = false; vp = std::max (vp, (double) std::abs (v)); vs += v * v; ++vn; } }
        };
        r.go (4.2, 3, false); const std::string id = std::string (m.name) + fmt (" tie %.0f note %.0f at %.0f", kind, n, sr);
        check (r.finite && vf, id + " not finite"); check (r.peak < 1.995f && vp < 1.995, id + fmt (" peak %.1f body %.1f dB", db (r.peak), db (vp))); check (r.silentAt >= 0, id + " not silent after release");
        if (sr == 48000 && n == 48) std::printf ("%-8s tie %s: peak %.1f dB, body filter rms %.1f dB (in about %.0f)\n", m.name, (const char* const[]) { "excite, noise", "excite, pulses", "fm, noise", "strikes", "fm, pulses", "excite, own pitch" }[kind], db (r.peak), db (std::sqrt (vs / vn)), kind == 1 || kind == 4 ? -9.6 : kind == 5 ? -3.0 : -4.8);
    }
    // a tie at 0 % is no tie, sample for sample; and at half strength the note stays where it was (against the same note untied)
    static const char* const kTied[6] = { "excite, noise", "excite, 1.37 x", "excite, own pitch", "fm, noise", "fm, 1.37 x", "fm, own pitch" };
    for (int kind = 0; kind < 6; ++kind)
    {
        double worst = 0; int wn = 0, unheard = 0;
        for (int n : { 45, 57, 69, 81 })
        {
            Rig o (m.e, 48000, m.kind), z (m.e, 48000, m.kind), t (m.e, 48000, m.kind); double ph = 0; float depth = 0; fgd::Rng g (5);
            auto hook = [&] (Rig& q, int, SpiritBlock& k)
            {
                for (int i = 0; i < kBlock; ++i) { ph += noteHz (n) * (kind % 3 == 1 ? 1.37 : 1.0) / 48000; ph -= std::floor (ph); q.exc[i] = q.fm[i] = depth * (float) (kind % 3 == 0 ? g.sym() : std::sin (6.283185307 * ph)); }
                (kind < 3 ? k.excite : k.fm) = kind < 3 ? q.exc : q.fm;
            };
            for (Rig* r : { &o, &z, &t }) { r->note = n; r->hold = 9; if (m.e == eBreath) r->dial[1] = 0; }
            z.hook = t.hook = hook; o.go (2.2); z.go (2.2); depth = 0.5f; ph = 0; t.go (2.2);
            check (o.L == z.L && o.R == z.R, std::string (m.name) + " tied at 0 % (" + kTied[kind] + fmt (") note %.0f differs from no tie", n));
            double a, b; const double c0 = centsOff (o.L, 48000, 0.9, 0.7, noteHz (n), &a), c = centsOff (t.L, 48000, 0.9, 0.7, noteHz (n), &b) - c0; if (b < 0.2 * a) { ++unheard; continue; }
            if (std::getenv ("SHOW")) std::printf ("   %s n%d %.1f (%.0f dB)", kTied[kind], n, c, db (b / a));
            if (std::abs (c) > std::abs (worst)) { worst = c; wn = n; }
        }
        std::printf ("%-8s tied at 50 %%, %s: %.1f cents at worst (note %d)%s\n", m.name, kTied[kind], worst, wn, unheard ? fmt (", no clear pitch in %.0f of 4", unheard).c_str() : "");
        if (kind < 3 || m.e != eStrings || m.kind == 1)          // (a pluck has no ear, and a deep FM leaves it no pitch to hold)
            check (std::abs (worst) <= 5.0, std::string (m.name) + " tied, " + kTied[kind] + fmt (": %.1f cents", worst));
    }
    // choke: how fast is it gone
    Rig r (m.e, 48000, m.kind); r.hold = 9; r.hook = [&] (Rig& q, int b, SpiritBlock&) { if (b == 750) q.s->choke(); }; r.go (1.2);
    auto rms = [&] (double t) { double s = 0; for (int i = 0; i < 1440; ++i) s += std::pow (r.L[(size_t) (t * 48000 + i)], 2); return db (std::sqrt (s / 1440)); };
    std::printf ("%-8s choke at 0.5 s: rms %.1f dB before, %.1f after 60 ms, %.1f after 150 ms\n", m.name, rms (0.45), rms (0.56), rms (0.65)); check (rms (0.65) < rms (0.45) - 25, std::string (m.name) + " choke too slow");
}

static void repeat (const Mode& m)
{
    Rig a (m.e, 48000, m.kind), b (m.e, 48000, m.kind); b.note = 40; b.dial[1] = dialInfo (m.e, 1, m.kind).hi; b.go (0.7, 99); b.note = 60; b.dial[1] = a.dial[1];     // b is a used object
    a.go (2.0, 1234); b.go (2.0, 1234); check (a.L == b.L && a.R == b.R, std::string (m.name) + " same seed differs");
    b.go (2.0, 77); const bool other = a.L != b.L; std::printf ("%-8s same seed: %s; another seed %s\n", m.name, a.L == b.R || a.L.empty() ? "?" : "bit for bit", other ? "differs" : "is the same");
    SpiritView v; float bd[kBands]; a.s->view (v); a.s->bands (bd); bool ok = v.na >= 0 && v.na <= 256 && v.nb <= 256 && v.np <= 64; for (int i = 0; i < v.na; ++i) ok &= std::isfinite (v.a[(size_t) i]); for (int i = 0; i < v.nb; ++i) ok &= std::isfinite (v.b[(size_t) i]); for (float x : bd) ok &= std::isfinite (x); check (ok, std::string (m.name) + " view");
}

static void cpu (const Mode& m)
{
    std::printf ("%-8s load of one note at 48 kHz, %% of one core:", m.name);
    for (int heavy = 0; heavy < 3; ++heavy) for (int n : { 36, 60, 84 })
    {
        Rig r (m.e, 48000, m.kind); r.note = n; r.hold = 99; if (heavy) { if (m.e == eIron) { r.dial[5] = 64; r.dial[10] = 100; r.opt[0] = 1; } if (m.e == eStrings) { r.opt[2] = 1; r.dial[11] = 100; r.dial[9] = 50; } if (m.e == eBreath) { r.dial[1] = 50; r.dial[11] = 100; r.dial[5] = 7; } }
        if (heavy == 2) r.hook = [&] (Rig& q, int b, SpiritBlock&) { for (int i = 0; i < kBlock; ++i) q.hz[i] *= (float) (1.0 + 0.01 * std::sin (b * 0.03 + i * 0.001)); };
        double best = 1e9; for (int k = 0; k < 3; ++k) { const auto t = std::chrono::steady_clock::now(); r.go (2.0, 3, false); best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count()); }
        std::printf (" %s%.2f", n == 36 ? (heavy == 0 ? "default " : heavy == 1 ? "| all on " : "| all on, bending ") : "", best / 2.0 * 100);
    }
    std::printf ("\n");
}

static void clips (const Mode& m, const std::string& dir)
{
    struct Clip { const char* name; std::vector<int> notes; double hold, len; std::vector<std::pair<int, float>> dials, opts; };
    std::vector<Clip> c;
    if (m.e == eIron) c = { { "bar_steel", { 48, 60, 67, 72 }, 1.2, 1.5, {}, {} }, { "bar_wood_stick", { 60, 64, 67, 72 }, 0.4, 0.5, { { 9, -20.f } }, { { 1, 3 }, { 2, 1 } } }, { "plate_bronze_couple", { 36, 43 }, 3.5, 4, { { 10, 90.f }, { 5, 64.f }, { 3, 8.f } }, { { 0, 1 }, { 1, 1 } } }, { "drum_skin_hand", { 36, 36, 43, 48 }, 0.5, 0.6, { { 3, 4.f } }, { { 0, 2 }, { 1, 7 }, { 2, 3 } } }, { "bell_bronze_hammer", { 48, 55 }, 3.5, 4, { { 3, 10.f } }, { { 0, 3 }, { 1, 1 }, { 2, 2 } } } };
    else if (m.kind == 0 && m.e == eStrings) c = { { "gut", { 48, 55, 60, 64 }, 0.9, 1.0, {}, {} }, { "steel_two", { 48, 55, 60, 64 }, 0.9, 1.0, { { 7, 10.f } }, { { 1, 1 }, { 2, 1 }, { 3, 8 }, { 5, 1 } } }, { "nylon_bass", { 28, 33, 35, 40 }, 0.9, 1.0, {}, { { 1, 2 } } }, { "wire_buzz", { 41, 48, 53 }, 1.8, 2.0, { { 9, 60.f }, { 6, 10.f }, { 11, 80.f } }, { { 1, 3 }, { 5, 1 } } } };
    else if (m.e == eStrings) c = { { "gut", { 36, 48, 55, 60 }, 1.4, 1.6, {}, {} }, { "steel_near_bridge", { 48, 60, 72 }, 1.4, 1.6, { { 0, 6.f }, { 1, 70.f } }, { { 1, 1 } } }, { "far_soft", { 43, 50, 55 }, 1.8, 2.0, { { 0, 35.f }, { 1, 20.f }, { 2, 0.8f } }, {} }, { "two_strings", { 48, 55 }, 2.2, 2.5, {}, { { 2, 1 }, { 3, 12 } } } };
    else { c = { { "default", { 36, 48, 60, 72, 84 }, 1.0, 1.2, {}, {} }, { "vibrato_growl", { 48, 55, 60 }, 1.8, 2.0, { { 1, 40.f }, { 11, 60.f } }, {} }, { "cone_low_overblown", { 48, 60 }, 1.5, 1.8, { { 3, 5.f } }, { { 2, 1 } } }, { "loud_open", { 48, 60, 67 }, 1.4, 1.6, { { 0, 7.f }, { 5, 5.f }, { 4, 220.f } }, { { 1, 2 } } } }; }
    for (auto& k : c)
    {
        std::vector<float> L, R; for (size_t i = 0; i < k.notes.size(); ++i) { Rig r (m.e, 48000, m.kind); for (auto d : k.dials) r.dial[d.first] = d.second; for (auto o : k.opts) r.opt[o.first] = o.second; r.note = k.notes[i]; r.hold = k.hold; r.go (k.len + (i + 1 == k.notes.size() ? 1.5 : 0.0), (std::uint32_t) i + 1); L.insert (L.end(), r.L.begin(), r.L.end()); R.insert (R.end(), r.R.begin(), r.R.end()); }
        wav (dir + "/" + m.name + "_" + k.name + ".wav", L, R, 48000);
    }
}

int main (int argc, char** argv)
{
    const std::string which = argc > 1 ? argv[1] : "all", part = argc > 2 ? argv[2] : "all", dir = argc > 3 ? argv[3] : "";
    for (const auto& m : kModes)
    {
        const std::string en = m.e == eIron ? "iron" : m.e == eStrings ? "strings" : "breath"; if (which != "all" && which != en && which != m.name) continue;
        auto on = [&] (const char* p) { return part == "all" || part == p; };
        if (on ("safety")) safety (m);
        if (on ("pitch")) pitch (m);
        if (on ("level")) level (m);
        if (on ("jump")) jump (m);
        if (on ("ties")) ties (m);
        if (on ("repeat")) repeat (m);
        if (on ("cpu")) cpu (m);
        if (! dir.empty()) clips (m, dir);
        std::fflush (stdout);
    }
    std::printf (gFail ? "%d FAILED\n" : "all passed\n", gFail); return gFail ? 1 : 0;
}
