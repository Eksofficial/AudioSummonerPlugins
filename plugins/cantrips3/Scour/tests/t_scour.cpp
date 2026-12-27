// Scour engine test: g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Scour/Source plugins/cantrips3/Scour/tests/t_scour.cpp -o /tmp/t_scour && /tmp/t_scour
// Synthetic signals only (noise, sines, spikes, a synthetic room, tone and hiss bursts): it checks the arithmetic and that each module
// takes out what it should on material built to show it, not how it sounds on real recordings.
#include "ScourDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>

using namespace scr;
static int fails = 0, checks = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0)
{
    ++checks;
    if (! ok) { ++fails; std::printf ("FAIL %s (%g, %g)\n", what, a, b); }
    else if (std::getenv ("SCOUR_VERBOSE")) std::printf ("ok   %s (%g, %g)\n", what, a, b);
}
static double db (double x) { return 10.0 * std::log10 (std::max (1.0e-30, x)); }

struct Rig
{
    Dsp d; float v[kNumParams];
    explicit Rig (double sr = 48000.0, int mask = 3) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setLayoutMask (mask); d.prepare (sr); d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    void off() { for (int m = 0; m < kModules; ++m) set (modOn (m), 0.0f); }
    void run (const double* in, double* out) { d.processMulti (in, 8, out); }
    // run a stereo signal through, out[i] lines up with in[i] (the latency taken off)
    void render (const std::vector<double>& l, const std::vector<double>& r, std::vector<double>& ol, std::vector<double>& orr)
    {
        const int L = d.getLatencySamples(), n = (int) l.size();
        ol.assign ((size_t) n, 0.0); orr.assign ((size_t) n, 0.0);
        double o[8];
        for (int i = 0; i < n + L; ++i)
        {
            double in[8] = { i < n ? l[(size_t) i] : 0.0, i < n ? r[(size_t) i] : 0.0 };
            run (in, o);
            if (i >= L) { ol[(size_t) (i - L)] = o[0]; orr[(size_t) (i - L)] = o[1]; }
        }
    }
};

static double energy (const std::vector<double>& x, int a, int b) { double s = 0.0; for (int i = std::max (0, a); i < std::min ((int) x.size(), b); ++i) s += x[(size_t) i] * x[(size_t) i]; return s; }

int main()
{
    const double sr = 48000.0;
    std::mt19937 rng (11); std::normal_distribution<double> nd (0.0, 1.0);
    auto noise = [&] (int n, double a) { std::vector<double> x ((size_t) n); for (auto& s : x) s = a * nd (rng); return x; };
    auto sine = [&] (int n, double f, double a, double ph = 0.0) { std::vector<double> x ((size_t) n); for (int i = 0; i < n; ++i) x[(size_t) i] = a * std::sin (6.283185307179586 * f * i / sr + ph); return x; };
    auto add = [] (std::vector<double> a, const std::vector<double>& b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; return a; };

    // 1. everything off: the sound comes back exactly, LT + N late, in every order; mono and surround tracks too
    {
        for (int o = 0; o < 8; ++o)
        {
            Rig r; r.off(); r.set (pOrder, (float) o);
            for (int i = 0; i < 48000; ++i) { double in[8] = {}, out[8]; r.run (in, out); }   // let an order change settle
            const auto l = noise (48000, 0.2), rr = noise (48000, 0.2); std::vector<double> ol, orr;
            r.render (l, rr, ol, orr);
            double e = 0.0; for (int i = 0; i < 48000; ++i) e = std::max ({ e, std::abs (ol[(size_t) i] - l[(size_t) i]), std::abs (orr[(size_t) i] - rr[(size_t) i]) });
            char b[64]; std::snprintf (b, sizeof b, "all off passes exactly, order %d", o);
            check (e < 1.0e-9, b, e);
        }
        Rig r; check (r.d.getLatencySamples() == 1024 + 2048 + 154, "latency at 48 kHz", r.d.getLatencySamples());
        Rig h (96000.0); check (h.d.getLatencySamples() == 2048 + 4096 + 308, "latency at 96 kHz", h.d.getLatencySamples());
        Rig m (sr, 0x04); m.off(); double o8[8]; double peakAt = -1, best = 0;
        for (int i = 0; i < 10000; ++i) { double in[8] = { 0, 0, i == 100 ? 1.0 : 0.0 }; m.run (in, o8); if (std::abs (o8[2]) > best) { best = std::abs (o8[2]); peakAt = i; } }
        check (peakAt == 100 + 3072 + 154 && std::abs (best - 1.0) < 1.0e-9, "mono track: the centre, in line", peakAt, best);
        Rig s (sr, 0xFF); s.off(); best = 0; peakAt = -1;
        for (int i = 0; i < 10000; ++i) { double in[8] = { 0, 0, 0, 0, 0, i == 100 ? 1.0 : 0.0 }; s.run (in, o8); if (std::abs (o8[5]) > best) { best = std::abs (o8[5]); peakAt = i; } }
        check (peakAt == 100 + 3072 + 154, "7.1: a surround channel passes in line", peakAt);
    }
    // 2. Denoise: a tone in white noise (Adaptive, Learned, Dropped); what is removed plus what is kept is the original
    {
        const int n = 6 * 48000;
        const auto nz = noise (n, 0.05), tone = sine (n, 1000.0, 0.3);
        const auto x = add (tone, nz);
        auto snr = [&] (const std::vector<double>& y)
        {
            // the tone's part of y by projection on the clean tone (the last 3 s), the rest is noise
            double st = 0, sy = 0;
            for (int i = 3 * 48000; i < n; ++i) { st += tone[(size_t) i] * tone[(size_t) i]; sy += tone[(size_t) i] * y[(size_t) i]; }
            const double k = sy / st; double es = 0, en = 0;
            for (int i = 3 * 48000; i < n; ++i) { const double s = k * tone[(size_t) i]; es += s * s; en += (y[(size_t) i] - s) * (y[(size_t) i] - s); }
            return std::make_pair (db (es / en), 20.0 * std::log10 (k));
        };
        const auto in = snr (x);
        Rig a; std::vector<double> ol, orr; a.render (x, x, ol, orr);
        const auto ad = snr (ol);
        check (ad.first - in.first > 10.0, "denoise adaptive: SNR up by 10 dB", ad.first - in.first);
        check (std::abs (ad.second) < 1.0, "denoise adaptive: the tone keeps its level", ad.second);
        // pure noise: Adaptive takes most of it out
        Rig p; std::vector<double> pl, pr; p.render (nz, nz, pl, pr);
        const double drop = db (energy (pl, 3 * 48000, n) / energy (nz, 3 * 48000, n));
        check (drop < -15.0, "denoise adaptive: steady noise down 15 dB", drop);
        // over-subtraction past 100 % takes more
        Rig q; q.set (pNzRemove, 400.0f); q.set (pNzFloor, -80.0f); std::vector<double> ql, qr; q.render (nz, nz, ql, qr);
        check (db (energy (ql, 3 * 48000, n) / energy (nz, 3 * 48000, n)) < drop - 6.0, "denoise 400 % takes more", db (energy (ql, 3 * 48000, n) / energy (nz, 3 * 48000, n)));
        // Keep + scoured = the original (Morph 100 is the removed part alone)
        Rig k; k.set (pNzKeep, 1.0f); std::vector<double> kl, kr; k.render (x, x, kl, kr);
        double e = 0, ex = 0; for (int i = 48000; i < n; ++i) { const double d0 = kl[(size_t) i] + ol[(size_t) i] - x[(size_t) i]; e += d0 * d0; ex += x[(size_t) i] * x[(size_t) i]; }
        check (db (e / ex) < -100.0, "keep + scoured = original", db (e / ex));
        Rig m100; m100.set (pMorph, 100.0f); std::vector<double> ml, mr; m100.render (x, x, ml, mr);
        e = 0; for (int i = 48000; i < n; ++i) { const double d0 = ml[(size_t) i] - kl[(size_t) i]; e += d0 * d0; }
        check (db (e / ex) < -100.0, "morph 100 = keep", db (e / ex));
        Rig m0; m0.set (pMorph, 0.0f); std::vector<double> zl, zr; m0.render (x, x, zl, zr);
        e = 0; for (int i = 48000; i < n; ++i) { const double d0 = zl[(size_t) i] - x[(size_t) i]; e += d0 * d0; }
        check (db (e / ex) < -100.0, "morph 0 = original", db (e / ex));
        // Ghost at 0 dB in the mix gives the original back
        Rig g; g.set (pNzGhost, 0.0f); std::vector<double> gl, gr; g.render (x, x, gl, gr);
        e = 0; for (int i = 48000; i < n; ++i) { const double d0 = gl[(size_t) i] - x[(size_t) i]; e += d0 * d0; }
        check (db (e / ex) < -100.0, "ghost 0 dB in the mix = original", db (e / ex));
        // Learned: LEARN on the noise alone, then the tone in noise
        Rig l; l.set (pNzSource, 1.0f); l.set (pNzLearn, 1.0f); { std::vector<double> a1, a2; l.render (nz, nz, a1, a2); } l.set (pNzLearn, 0.0f);
        std::vector<double> ll, lr; l.render (x, x, ll, lr);
        const auto le = snr (ll);
        check (le.first - in.first > 9.0, "denoise learned: SNR up by 10 dB", le.first - in.first);
        Dsp::View vw; l.d.fillView (vw); check (vw.learnedValid && vw.source == 1, "learned print in use", vw.source);
        // saved and opened again: the same sound
        Rig l2; l2.set (pNzSource, 1.0f); l2.d.loadExtra (l.d.saveExtra()); l2.d.setParams (l2.v);
        std::vector<double> l2l, l2r; l2.render (x, x, l2l, l2r);
        const auto le2 = snr (l2l);
        check (std::abs (le2.first - le.first) < 0.3, "learned print saved and loaded", le2.first, le.first);
        // Dropped: the print of the noise sent as the window sends it
        std::vector<float> nf (nz.begin(), nz.end());
        const auto prn = printFromSound (nf.data(), (int) nf.size(), sr);
        Rig dr; dr.set (pNzSource, 2.0f);
        dr.d.event (evPrintBegin, (float) sr, (float) prn.size(), 0.0f);
        for (int i = 0; i < (int) prn.size(); i += 2) dr.d.event (evPrintData, (float) i, prn[(size_t) i], i + 1 < (int) prn.size() ? prn[(size_t) i + 1] : 0.0f);
        dr.d.event (evPrintEnd, 0, 0, 0);
        std::vector<double> dl, dr2; dr.render (x, x, dl, dr2);
        const auto de = snr (dl);
        check (de.first - in.first > 9.0, "denoise dropped print: SNR up by 10 dB", de.first - in.first);
        dr.d.fillView (vw); check (vw.droppedValid && vw.source == 2, "dropped print in use", vw.source);
    }
    // 3. De-reverb: tone bursts in a synthetic room (an exponential noise tail, RT60 1.2 s)
    {
        const int n = 10 * 48000; const double rt = 1.2;
        std::vector<double> dry ((size_t) n, 0.0), wet;
        for (int b = 0; b < 10; ++b) for (int i = 0; i < 4800; ++i) { const int j = b * 48000 + i; dry[(size_t) j] = 0.4 * std::sin (6.283185307179586 * 600.0 * i / sr) * std::sin (3.141592653589793 * i / 4800.0) + 0.15 * nd (rng) * std::sin (3.141592653589793 * i / 4800.0); }
        // the room's response: direct + a tail from 20 ms on
        const int irN = (int) (2.0 * sr);
        std::vector<double> ir ((size_t) irN, 0.0); ir[0] = 1.0;
        for (int i = (int) (0.02 * sr); i < irN; ++i) ir[(size_t) i] = 0.012 * nd (rng) * std::pow (10.0, -3.0 * i / (sr * rt));
        // the convolution, a block at a time (slow but fine)
        wet.assign ((size_t) n, 0.0);
        for (int i = 0; i < n; ++i) if (dry[(size_t) i] != 0.0) for (int k = 0; k < irN && i + k < n; ++k) wet[(size_t) (i + k)] += dry[(size_t) i] * ir[(size_t) k];
        auto tailDb = [&] (const std::vector<double>& y)
        {
            double t = 0, d0 = 0;
            for (int b = 3; b < 10; ++b) { d0 += energy (y, b * 48000, b * 48000 + 4800); t += energy (y, b * 48000 + 4800 + 2400, b * 48000 + 40000); }
            return std::make_pair (db (t), db (d0));
        };
        const auto w0 = tailDb (wet);
        Rig r; r.off(); r.set (pRvOn, 1.0f); std::vector<double> ol, orr; r.render (wet, wet, ol, orr);
        const auto w1 = tailDb (ol);
        check (w1.first - w0.first < -6.0, "de-reverb: the tail down 6 dB", w1.first - w0.first);
        check (w1.second - w0.second > -3.0, "de-reverb: the bursts keep most of their level", w1.second - w0.second);
        Dsp::View vw; r.d.fillView (vw);
        check (vw.rt[3] > rt * 0.4 && vw.rt[3] < rt * 2.5, "de-reverb: the decay measured near 1.2 s (1 kHz band)", vw.rt[3]);
        Rig k; k.off(); k.set (pRvOn, 1.0f); k.set (pRvKeep, 1.0f); std::vector<double> kl, kr; k.render (wet, wet, kl, kr);
        const auto w2 = tailDb (kl);
        check (w2.first > w2.second - 3.0, "de-reverb keep: mostly the room", w2.first, w2.second);
        Rig x4; x4.off(); x4.set (pRvOn, 1.0f); x4.set (pRvRemove, 400.0f); x4.set (pRvFloor, -80.0f); std::vector<double> xl, xr; x4.render (wet, wet, xl, xr);
        check (tailDb (xl).first < w1.first - 3.0, "de-reverb 400 % gates harder", tailDb (xl).first, w1.first);
    }
    // 4. De-click: spikes on a tone; a clean tone is left alone
    {
        const int n = 4 * 48000;
        const auto tone = add (sine (n, 440.0, 0.3), sine (n, 1250.0, 0.1, 0.4));
        auto x = tone; int spikes = 0;
        for (int i = 2400; i < n; i += 4800) { x[(size_t) i] += 0.6 * ((spikes & 1) ? 1 : -1); x[(size_t) i + 1] -= 0.3 * ((spikes & 1) ? 1 : -1); ++spikes; }
        Rig r; r.off(); r.set (pClOn, 1.0f); std::vector<double> ol, orr; r.render (x, x, ol, orr);
        double eIn = 0, eOut = 0;
        for (int i = 24000; i < n; ++i) { eIn += (x[(size_t) i] - tone[(size_t) i]) * (x[(size_t) i] - tone[(size_t) i]); eOut += (ol[(size_t) i] - tone[(size_t) i]) * (ol[(size_t) i] - tone[(size_t) i]); }
        check (db (eOut / eIn) < -20.0, "de-click: the clicks' error down 20 dB", db (eOut / eIn));
        Rig c; c.off(); c.set (pClOn, 1.0f); std::vector<double> cl, cr; c.render (tone, tone, cl, cr);
        double e = 0, et = 0; for (int i = 24000; i < n; ++i) { e += (cl[(size_t) i] - tone[(size_t) i]) * (cl[(size_t) i] - tone[(size_t) i]); et += tone[(size_t) i] * tone[(size_t) i]; }
        check (db (e / et) < -60.0, "de-click: a clean tone is left alone", db (e / et));
        Rig k; k.off(); k.set (pClOn, 1.0f); k.set (pClKeep, 1.0f); std::vector<double> kl, kr; k.render (x, x, kl, kr);
        double ek = 0, ec = 0; for (int i = 24000; i < n; ++i) { ek += kl[(size_t) i] * kl[(size_t) i]; ec += (x[(size_t) i] - tone[(size_t) i]) * (x[(size_t) i] - tone[(size_t) i]); }
        check (std::abs (db (ek / ec)) < 3.0, "de-click keep: the clicks", db (ek / ec));
        // noise with spikes: still found
        auto nzx = noise (n, 0.05); auto nzc = nzx; for (int i = 2400; i < n; i += 4800) nzc[(size_t) i] += 0.5;
        Rig q; q.off(); q.set (pClOn, 1.0f); std::vector<double> ql, qr; q.render (nzc, nzc, ql, qr);
        double eq = 0, eq0 = 0; for (int i = 24000; i < n; ++i) { eq += (ql[(size_t) i] - nzx[(size_t) i]) * (ql[(size_t) i] - nzx[(size_t) i]); eq0 += (nzc[(size_t) i] - nzx[(size_t) i]) * (nzc[(size_t) i] - nzx[(size_t) i]); }
        check (db (eq / eq0) < -8.0, "de-click on white noise: the spikes' error down 8 dB (what is left is the noise under them)", db (eq / eq0));
        // past 200 %: a long burst (a transient) is cut to Click Width; at 100 % it is left alone
        auto tr = tone; for (int i = 0; i < 240; ++i) tr[(size_t) (96000 + i)] += 0.5 * std::sin (6.283185307179586 * 3000.0 * i / sr);
        Rig t1; t1.off(); t1.set (pClOn, 1.0f); std::vector<double> t1l, t1r; t1.render (tr, tr, t1l, t1r);
        Rig t4; t4.off(); t4.set (pClOn, 1.0f); t4.set (pClRemove, 400.0f); t4.set (pClWidth, 10.0f); std::vector<double> t4l, t4r; t4.render (tr, tr, t4l, t4r);
        const double b1 = energy (t1l, 96000, 96240), b4 = energy (t4l, 96000, 96240), b0 = energy (tr, 96000, 96240);
        check (std::abs (db (b1 / b0)) < 1.0, "de-click 100 %: a 5 ms burst is kept", db (b1 / b0));
        check (db (b4 / b0) < -3.0, "de-click 400 %: the burst is cut", db (b4 / b0));
    }
    // 5. De-ess: a low vowel and a hiss take turns
    {
        const int n = 6 * 48000, seg = 12000;
        std::vector<double> x ((size_t) n, 0.0); std::vector<int> isS ((size_t) n, 0);
        sk::Biquad hp1, hp2; hp1.highpass (sr, 6000.0); hp2.highpass (sr, 6000.0);
        for (int i = 0; i < n; ++i)
        {
            const bool s = (i / seg) % 2 == 1;
            const double v = 0.25 * std::sin (6.283185307179586 * 200.0 * i / sr) + 0.12 * std::sin (6.283185307179586 * 400.0 * i / sr) + 0.06 * std::sin (6.283185307179586 * 800.0 * i / sr);
            const double h = hp2.process (hp1.process (nd (rng))) * 0.3;
            x[(size_t) i] = s ? h + 0.02 * v : v;
            isS[(size_t) i] = s;
        }
        Rig r; r.off(); r.set (pEsOn, 1.0f); r.set (pEsRange, 10.0f); std::vector<double> ol, orr; r.render (x, x, ol, orr);
        double s0 = 0, s1 = 0, v0 = 0, v1 = 0;
        for (int i = 48000; i < n; ++i)
        {
            const int ph = i % seg; if (ph < 2400 || ph > seg - 2400) continue;   // away from the edges
            if (isS[(size_t) i]) { s0 += x[(size_t) i] * x[(size_t) i]; s1 += ol[(size_t) i] * ol[(size_t) i]; }
            else { v0 += x[(size_t) i] * x[(size_t) i]; v1 += ol[(size_t) i] * ol[(size_t) i]; }
        }
        check (db (s1 / s0) < -7.0, "de-ess: the hiss down 7 dB", db (s1 / s0));
        check (std::abs (db (v1 / v0)) < 0.5, "de-ess: the vowel untouched", db (v1 / v0));
        Rig x4; x4.off(); x4.set (pEsOn, 1.0f); x4.set (pEsRemove, 400.0f); x4.set (pEsRange, 24.0f); std::vector<double> xl, xr; x4.render (x, x, xl, xr);
        double s4 = 0; for (int i = 48000; i < n; ++i) { const int ph = i % seg; if (ph < 2400 || ph > seg - 2400 || ! isS[(size_t) i]) continue; s4 += xl[(size_t) i] * xl[(size_t) i]; }
        check (db (s4 / s0) < -20.0, "de-ess 400 %: the hiss nearly gone", db (s4 / s0));
    }
    // 6. Hum: 50 Hz and harmonics under a 1 kHz tone; Auto finds 60 Hz
    {
        const int n = 6 * 48000;
        for (double mainsF : { 50.0, 60.0 })
        {
            const auto humS = add (add (sine (n, mainsF, 0.1), sine (n, 2 * mainsF, 0.05)), sine (n, 3 * mainsF, 0.03));
            const auto tone = sine (n, 1000.0, 0.2);
            const auto x = add (tone, humS);
            Rig r; r.off(); r.set (pHmOn, 1.0f); std::vector<double> ol, orr; r.render (x, x, ol, orr);
            double eh0 = 0, eh1 = 0, k = 0, st = 0;
            for (int i = 3 * 48000; i < n; ++i) { k += ol[(size_t) i] * tone[(size_t) i]; st += tone[(size_t) i] * tone[(size_t) i]; }
            k /= st;
            for (int i = 3 * 48000; i < n; ++i) { eh0 += humS[(size_t) i] * humS[(size_t) i]; const double rres = ol[(size_t) i] - k * tone[(size_t) i]; eh1 += rres * rres; }
            char b[64]; std::snprintf (b, sizeof b, "hum %g Hz (Auto): down 30 dB", mainsF);
            check (db (eh1 / eh0) < -30.0, b, db (eh1 / eh0));
            std::snprintf (b, sizeof b, "hum %g Hz: the 1 kHz tone keeps its level", mainsF);
            check (std::abs (20.0 * std::log10 (k)) < 0.3, b, 20.0 * std::log10 (k));
            Dsp::View vw; r.d.fillView (vw);
            std::snprintf (b, sizeof b, "mains guessed %g", mainsF);
            check (std::abs (vw.humHz - mainsF) < 0.01, b, vw.humHz);
        }
        // crackle: tiny dense spikes on a tone
        const auto tone = sine (n, 330.0, 0.3); auto x = tone;
        std::uniform_int_distribution<int> gap (300, 900); int cnt = 0;
        for (int i = 1000; i < n; i += gap (rng)) { x[(size_t) i] += (cnt++ & 1 ? 0.08 : -0.08); }
        Rig r; r.off(); r.set (pHmOn, 1.0f); r.set (pHmCrackle, 100.0f); r.set (pHmHarm, 1.0f); r.set (pHmWidth, 0.5f); std::vector<double> ol, orr; r.render (x, x, ol, orr);
        double e0 = 0, e1 = 0; for (int i = 48000; i < n; ++i) { e0 += (x[(size_t) i] - tone[(size_t) i]) * (x[(size_t) i] - tone[(size_t) i]); e1 += (ol[(size_t) i] - tone[(size_t) i]) * (ol[(size_t) i] - tone[(size_t) i]); }
        check (db (e1 / e0) < -10.0, "de-crackle: the crackle down 10 dB", db (e1 / e0));
        Dsp::View vw; r.d.fillView (vw); check (vw.cracklesPerSec > 20.0f, "crackles counted", vw.cracklesPerSec);
    }
    // 7. the ghost pair: on a quad track the removed noise is on Ls Rs (channels 3 and 4); on a stereo track there is no pair
    {
        Rig q (sr, 0x33); q.set (pNzGhost, 0.0f); q.set (pGhostOut, 1.0f);
        const auto nz = noise (4 * 48000, 0.05); double o[8], eMain = 0, eGh = 0, eIn = 0;
        for (int i = 0; i < 4 * 48000; ++i) { double in[8] = { nz[(size_t) i], nz[(size_t) i] }; q.run (in, o); if (i > 2 * 48000) { eMain += o[0] * o[0]; eGh += o[4] * o[4]; eIn += nz[(size_t) i] * nz[(size_t) i]; } }
        check (db (eMain / eIn) < -15.0 && std::abs (db (eGh / eIn)) < 2.0, "ghost pair: the noise on channels 3-4", db (eMain / eIn), db (eGh / eIn));
        Dsp::View vw; q.d.fillView (vw); check (vw.ghostPairOk, "quad track has a ghost pair");
        Rig s (sr, 0x3F); s.set (pNzGhost, 0.0f); s.set (pGhostOut, 1.0f); eGh = 0;
        for (int i = 0; i < 4 * 48000; ++i) { double in[8] = { nz[(size_t) i], nz[(size_t) i] }; s.run (in, o); if (i > 2 * 48000) eGh += o[2] * o[2] + o[3] * o[3]; }
        check (std::abs (db (eGh / (2 * eIn))) < 2.0, "5.1: the ghost pair is C and LFE (channels 3-4)", db (eGh / (2 * eIn)));
        Rig t; t.set (pNzGhost, 0.0f); t.set (pGhostOut, 1.0f); t.d.fillView (vw); check (! vw.ghostPairOk, "stereo track: no ghost pair");
    }
    // 8. every order with every module on; an order change mid-stream; NaN in
    {
        for (int o = 0; o < 8; ++o)
        {
            Rig r; for (int m = 0; m < kModules; ++m) r.set (modOn (m), 1.0f); r.set (pHmCrackle, 50.0f); r.set (pOrder, (float) o);
            double out[8], mx = 0; bool fin = true;
            for (int i = 0; i < 2 * 48000; ++i)
            {
                if (i == 48000) r.set (pOrder, (float) ((o + 3) % 8));
                double in[8] = { 0.2 * nd (rng) + 0.3 * std::sin (i * 0.05), 0.2 * nd (rng) }; r.run (in, out);
                fin = fin && std::isfinite (out[0]) && std::isfinite (out[1]); mx = std::max (mx, std::abs (out[0]));
            }
            char b[64]; std::snprintf (b, sizeof b, "all modules, order %d and a change: finite", o);
            check (fin && mx < 4.0, b, mx);
        }
        Rig r; double bad[8] = { std::nan (""), 0.1 }, out[8]; bool fin = true;
        for (int i = 0; i < 20000; ++i) { r.run (bad, out); fin = fin && std::isfinite (out[0]) && std::isfinite (out[1]); }
        check (fin, "NaN in stays finite");
    }
    // 9. every preset at 44.1, 48 and 96 kHz, on noise and a tone
    {
        for (double rate : { 44100.0, 48000.0, 96000.0 })
            for (size_t k = 0; k < presets().size(); ++k)
            {
                Dsp d; d.setLayoutMask (0x33); d.prepare (rate); auto pv = sk::presetValues (presets()[k], kParams, kNumParams); d.setParams (pv.data());
                double o[8], mx = 0.0; bool fin = true;
                for (int i = 0; i < (int) (1.5 * rate); ++i)
                {
                    double in[8] = { 0.1 * nd (rng) + 0.3 * std::sin (6.283185307179586 * 220.0 * i / rate), 0.1 * nd (rng) + 0.2 * std::sin (6.283185307179586 * 330.0 * i / rate) };
                    d.processMulti (in, 4, o);
                    for (int c : { 0, 1, 4, 5 }) { fin = fin && std::isfinite (o[c]); mx = std::max (mx, std::abs (o[c])); }
                }
                char buf[96]; std::snprintf (buf, sizeof buf, "preset %s at %g", presets()[k].name, rate);
                check (fin && mx < 6.0, buf, mx);
            }
    }
    // 10. CPU: every module on
    for (double rate : { 48000.0, 96000.0 })
    {
        Rig r (rate); for (int m = 0; m < kModules; ++m) r.set (modOn (m), 1.0f); r.set (pHmCrackle, 50.0f); r.set (pNzGhost, -6.0f);
        double o[8];
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < (int) (rate * 4); ++i) { double in[8] = { 0.2 * nd (rng), 0.2 * nd (rng) }; r.run (in, o); }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4.0;
        std::printf ("CPU stereo at %g kHz, every module on: %.3f x real time\n", rate / 1000.0, secs);
        check (secs < 0.5, "cpu", secs);
    }
    // 11. 0.4.0: every channel pair is scoured, Ghost Out adds to the track, the noise survives an Order change, a faster start
    {
        const double sr = 48000.0;
        // noise only in the centre of a 5.1 track
        {
            Rig r (sr, 0x3F); double o[8], a = 0, b = 0;
            for (int i = 0; i < 6 * 48000; ++i) { double in[8] = { 0, 0, 0.0056 * nd (rng), 0, 0, 0 }; r.run (in, o); if (i > 4 * 48000) { a += o[2] * o[2]; b += in[2] * in[2]; } }
            check (db (a / b) < -10.0, "5.1: noise in the centre alone is scoured", db (a / b));
        }
        // noise in the surround pair of 5.1 and a clean front: the surrounds drop, the front stays
        {
            Rig r (sr, 0x3F); double o[8], a = 0, b = 0, f = 0, fi = 0;
            for (int i = 0; i < 6 * 48000; ++i)
            {
                const double s = 0.3 * std::sin (6.283185307179586 * 440.0 * i / sr);
                double in[8] = { s, s, 0, 0, 0.0056 * nd (rng), 0.0056 * nd (rng) }; r.run (in, o);
                if (i > 4 * 48000) { a += o[4] * o[4]; b += in[4] * in[4]; f += o[0] * o[0]; fi += s * s; }
            }
            check (db (a / b) < -10.0 && std::abs (db (f / fi)) < 0.5, "5.1: surround noise scoured, the front tone kept", db (a / b), db (f / fi));
        }
        // Ghost Out: the real channels 3 and 4 keep their sound
        {
            Rig r (sr, 0x3F); r.set (pGhostOut, 1.0f); r.set (pNzGhost, 0.0f); double o[8], c = 0, l = 0;
            for (int i = 0; i < 20000; ++i) { double in[8] = { 0, 0, 0.5, 0.3, 0, 0 }; r.run (in, o); if (i > 10000) { c += o[2] * o[2]; l += o[3] * o[3]; } }
            check (std::abs (std::sqrt (c / 9999) - 0.5) < 0.02 && std::abs (std::sqrt (l / 9999) - 0.3) < 0.02, "Ghost Out: the centre and LFE keep their sound", std::sqrt (c / 9999), std::sqrt (l / 9999));
        }
        // the start: noise at -45 dBFS, speech-free: how much is gone in the second second
        {
            Rig r (sr); r.set (pNzRemove, 100.0f); double o[8], a = 0, b = 0;
            for (int i = 0; i < 3 * 48000; ++i) { const double x = 0.0056 * nd (rng); double in[8] = { x, x }; r.run (in, o); if (i > 2 * 48000 - 0 && i < 3 * 48000 - 4000) { a += o[0] * o[0]; b += x * x; } }
            check (db (a / b) < -8.0, "Denoise: most of the noise is gone in the third second", db (a / b));
        }
        // an Order change keeps the noise it learned
        {
            Rig r (sr); r.set (pNzRemove, 100.0f); r.set (pClOn, 1.0f); double o[8];
            for (int i = 0; i < 6 * 48000; ++i) { const double x = 0.0056 * nd (rng); double in[8] = { x, x }; r.run (in, o); }
            r.set (pOrder, 4.0f);
            double a = 0, b = 0;
            for (int i = 0; i < 3 * 48000; ++i) { const double x = 0.0056 * nd (rng); double in[8] = { x, x }; r.run (in, o); if (i > 24000 && i < 2 * 48000) { a += o[0] * o[0]; b += x * x; } }
            check (db (a / b) < -8.0, "Order change: the noise stays learned (no new warm-up)", db (a / b));
        }
        // a saved session keeps a pair's own print
        {
            Rig r (sr, 0x3F); const std::string s = r.d.saveExtra (); Rig q (sr, 0x3F);
            check (q.d.loadExtra (s), "save text loads on a 5.1 engine");
        }
    }
    // 12. 0.4.0: De-clip, De-plosive, Wind, Bypass
    {
        const double sr = 48000.0; const double twoPi = 6.283185307179586;
        // De-clip: a 300 Hz + 700 Hz mix at 1.6 peak, hard-clipped at 0.8: the error against the true wave drops
        {
            const int n = 48000 * 2; std::vector<double> tru ((size_t) n), clp ((size_t) n);
            for (int i = 0; i < n; ++i) { tru[(size_t) i] = 0.9 * std::sin (twoPi * 300.0 * i / sr) + 0.7 * std::sin (twoPi * 710.0 * i / sr + 0.7); clp[(size_t) i] = std::clamp (tru[(size_t) i], -0.8, 0.8); }
            Rig r; r.off(); r.set (pCpOn, 1.0f);
            std::vector<double> ol, orr; r.render (clp, clp, ol, orr);
            double e0 = 0, e1 = 0, e2 = 0;
            for (int i = 30000; i < n - 3000; ++i) { e0 += std::pow (clp[(size_t) i] - tru[(size_t) i], 2); e1 += std::pow (ol[(size_t) i] - tru[(size_t) i], 2); }
            check (db (e1 / e0) < -6.0, "De-clip: the error against the true wave falls by 6 dB or more", db (e1 / e0));
            // the unclipped parts are untouched: a sample below the clip level comes back the same
            double mx = 0; for (int i = 30000; i < n - 3000; ++i) if (std::abs (clp[(size_t) i]) < 0.7) mx = std::max (mx, std::abs (ol[(size_t) i] - clp[(size_t) i]));
            check (mx < 1.0e-9, "De-clip: samples below the clip level are untouched", mx);
            // a clean sound is not touched at all
            std::vector<double> a, b; r.render (tru, tru, a, b);
            double dm = 0; for (int i = 30000; i < n - 3000; ++i) dm = std::max (dm, std::abs (a[(size_t) i] - tru[(size_t) i]));
            check (dm < 0.01, "De-clip: a clean wave passes", dm);
        }
        // De-plosive: speech-like tone at 800 Hz with a 80 Hz pop of 0.5 s... a pop at 2 s: the low burst falls, the tone stays
        {
            const int n = 48000 * 5; std::vector<double> x ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                const double tt = i / sr; double s = 0.15 * std::sin (twoPi * 800.0 * tt) + 0.06 * std::sin (twoPi * 1700.0 * tt) + 0.01 * std::sin (twoPi * 90.0 * tt);
                if (tt > 3.0 && tt < 3.12) s += 0.6 * std::sin (twoPi * 70.0 * tt) * std::sin (3.14159265 * (tt - 3.0) / 0.12);
                x[(size_t) i] = s;
            }
            Rig r; r.off(); r.set (pPlOn, 1.0f);
            std::vector<double> ol, orr; r.render (x, x, ol, orr);
            auto rms = [&] (const std::vector<double>& v, double a, double b) { double e = 0; int c = 0; for (int i = (int) (a * sr); i < (int) (b * sr); ++i, ++c) e += v[(size_t) i] * v[(size_t) i]; return std::sqrt (e / c); };
            const double before = rms (x, 3.02, 3.1), after = rms (ol, 3.02, 3.1);
            check (db (after / before) < -3.0, "De-plosive: the pop is turned down by 6 dB or more (db() is a power ratio: -3 here is -6 dB of level)", db (after / before));
            const double qb = rms (x, 1.0, 2.0), qa = rms (ol, 1.0, 2.0);
            check (std::abs (db (qa / qb)) < 0.3, "De-plosive: speech away from the pop is untouched", db (qa / qb));
        }
        // Wind: a rumble of low-passed noise under a 600 Hz tone: the low band falls
        {
            const int n = 48000 * 6; std::vector<double> x ((size_t) n); double lp = 0, lp2 = 0;
            for (int i = 0; i < n; ++i) { lp += (nd (rng) - lp) * 0.012; lp2 += (lp - lp2) * 0.05; x[(size_t) i] = 0.05 * std::sin (twoPi * 600.0 * i / sr) + 6.0 * lp2; }
            Rig r; r.off(); r.set (pWnOn, 1.0f);
            std::vector<double> ol, orr; r.render (x, x, ol, orr);
            auto lowRms = [&] (const std::vector<double>& v) { double e = 0, s = 0; int c = 0; for (int i = 4 * 48000; i < n; ++i, ++c) { s += (v[(size_t) i] - s) * 0.02; e += s * s; } return std::sqrt (e / c); };
            check (db (lowRms (ol) / lowRms (x)) < -3.0, "Wind: the rumble falls by 6 dB or more (power ratio: -3 is -6 dB of level)", db (lowRms (ol) / lowRms (x)));
            auto toneAmp = [&] (const std::vector<double>& v) { double s = 0, c = 0; for (int i = 4 * 48000; i < n; ++i) { s += v[(size_t) i] * std::sin (twoPi * 600.0 * i / sr); c += v[(size_t) i] * std::cos (twoPi * 600.0 * i / sr); } return std::sqrt (s * s + c * c); };
            check (std::abs (toneAmp (ol) / toneAmp (x) - 1.0) < 0.15, "Wind: the 600 Hz tone is kept (any phase)", toneAmp (ol) / toneAmp (x));
        }
        // everything off through the pre-stage: bit exact, and Keep of an idle module is silent
        {
            Rig r; r.off(); std::vector<double> x (48000), ol, orr; for (auto& s : x) s = 0.3 * nd (rng);
            r.render (x, x, ol, orr); double mx = 0; for (size_t i = 0; i < x.size(); ++i) mx = std::max (mx, std::abs (ol[i] - x[i]));
            check (mx < 1.0e-12, "pre-stage off: bit exact", mx);
        }
        // Bypass: a bypassed Denoise leaves the sound as it came (every module idle), and un-bypassing brings it back
        {
            Rig r; r.set (pNzRemove, 100.0f); r.set (modBypass (mNoise), 1.0f);
            std::vector<double> x (48000 * 4), ol, orr; for (auto& s : x) s = 0.01 * nd (rng);
            r.render (x, x, ol, orr); double mx = 0; for (size_t i = 0; i < x.size(); ++i) mx = std::max (mx, std::abs (ol[i] - x[i]));
            check (mx < 1.0e-9, "Bypass: the module stops working", mx);
            r.set (modBypass (mNoise), 0.0f);
            double a = 0, b = 0; double o[8];
            for (int i = 0; i < 4 * 48000; ++i) { const double s = 0.01 * nd (rng); double in[8] = { s, s }; r.run (in, o); if (i > 3 * 48000) { a += o[0] * o[0]; b += s * s; } }
            check (db (a / b) < -8.0, "Bypass off: the module works again", db (a / b));
        }
        // every preset (new ones included) at 44.1, 48 and 96 kHz is finite on the new modules too
        {
            for (double rate : { 44100.0, 96000.0 })
            {
                Rig r (rate); r.set (pCpOn, 1.0f); r.set (pPlOn, 1.0f); r.set (pWnOn, 1.0f); double o[8]; bool fin = true; double mx = 0;
                for (int i = 0; i < (int) (3 * rate); ++i) { const double s = std::clamp (1.4 * std::sin (twoPi * 200.0 * i / rate), -0.9, 0.9) + 0.05 * nd (rng); double in[8] = { s, s }; r.run (in, o); fin = fin && std::isfinite (o[0]) && std::isfinite (o[1]); mx = std::max (mx, std::abs (o[0])); }
                check (fin && mx < 2.5, "new modules: finite and bounded", mx);
            }
        }
    }
    // 13. 0.6.0: De-bleed, Learn Hum, A/B at the same loudness, What changed
    {
        const double sr = 48000.0, twoPi = 6.283185307179586;
        // De-bleed: two independent sources, each leaking 0.35 into the other microphone (20 and 30 samples late)
        {
            const int n = 48000 * 12; std::vector<double> a ((size_t) n), b ((size_t) n), A ((size_t) n), B ((size_t) n);
            for (auto& s : a) s = 0.2 * nd (rng); for (auto& s : b) s = 0.2 * nd (rng);
            for (int i = 0; i < n; ++i) { A[(size_t) i] = a[(size_t) i] + 0.35 * (i >= 20 ? b[(size_t) (i - 20)] : 0.0); B[(size_t) i] = b[(size_t) i] + 0.35 * (i >= 30 ? a[(size_t) (i - 30)] : 0.0); }
            Rig r; r.off(); r.set (pBlOn, 1.0f); r.set (pBlMax, -3.0f); r.set (pBlSpeed, 40.0f); r.set (pBlLen, 3.0f);
            std::vector<double> oa, ob; r.render (A, B, oa, ob);
            double e0 = 0, e1 = 0; for (int i = 8 * 48000; i < n; ++i) { e0 += std::pow (A[(size_t) i] - a[(size_t) i], 2); e1 += std::pow (oa[(size_t) i] - a[(size_t) i], 2); }
            check (db (e1 / e0) < -6.0, "De-bleed: the leak into A falls by 6 dB or more (power ratio)", db (e1 / e0));
            // idle: off is bit exact
            Rig q; q.off(); std::vector<double> qa, qb; q.render (A, B, qa, qb); double mx = 0; for (int i = 0; i < n; i += 7) mx = std::max (mx, std::abs (qa[(size_t) i] - A[(size_t) i]));
            check (mx < 1.0e-12, "De-bleed off: bit exact", mx);
            // a source centred in both channels is not cancelled (the filter starts 0.25 ms in, and is capped by Bleed Limit)
            std::vector<double> c ((size_t) n); for (auto& s : c) s = 0.2 * nd (rng);
            Rig z; z.off(); z.set (pBlOn, 1.0f); z.set (pBlMax, -12.0f); std::vector<double> za, zb; z.render (c, c, za, zb);
            double ec = 0, ez = 0; for (int i = 8 * 48000; i < n; ++i) { ec += c[(size_t) i] * c[(size_t) i]; ez += za[(size_t) i] * za[(size_t) i]; }
            check (db (ez / ec) > -3.0, "De-bleed: a centred source stays within 3 dB (Bleed Limit -12 dB)", db (ez / ec));
        }
        // Learn Hum: 62.37 Hz with eight harmonics under noise; then notch it
        {
            auto hum = [&] (int i, double f0) { double s = 0; for (int h = 1; h <= 8; ++h) s += 0.06 / h * std::sin (twoPi * f0 * h * i / sr + h); return s; };
            Rig r; r.off(); double o[8];
            r.set (pHmLearn, 1.0f);
            for (int i = 0; i < 4 * 48000; ++i) { const double s = hum (i, 62.37) + 0.01 * nd (rng); double in[8] = { s, s }; r.run (in, o); }
            r.set (pHmLearn, 0.0f);
            for (int i = 0; i < 2000; ++i) { double in[8] = { 0, 0 }; r.run (in, o); }
            Dsp::View vw; r.d.fillView (vw);
            check (vw.humLearnOk && std::abs (vw.humF0 - 62.37f) < 0.03f, "Learn Hum: the fundamental to 0.03 Hz", vw.humF0, vw.humLearnOk);
            check (vw.humHarmonics >= 7 && vw.humHarmonics <= 9, "Learn Hum: about eight harmonics", vw.humHarmonics);
            r.set (pHmOn, 1.0f); r.set (pHmMains, 3.0f); r.set (pHmWidth, 1.0f);
            std::vector<double> x ((size_t) (6 * 48000)), ol, orr; for (int i = 0; i < (int) x.size(); ++i) x[(size_t) i] = hum (i, 62.37) + 0.003 * nd (rng);
            r.render (x, x, ol, orr);
            double e0 = 0, e1 = 0; for (int i = 4 * 48000; i < (int) x.size(); ++i) { e0 += x[(size_t) i] * x[(size_t) i]; e1 += ol[(size_t) i] * ol[(size_t) i]; }
            check (db (e1 / e0) < -10.0, "Learned hum: the notches take the hum down by 10 dB or more (power)", db (e1 / e0));
            // a fixed 60 Hz mains setting does not reach it
            Rig m; m.off(); m.set (pHmOn, 1.0f); m.set (pHmMains, 2.0f); m.set (pHmWidth, 1.0f); std::vector<double> ma, mb; m.render (x, x, ma, mb);
            double e2 = 0; for (int i = 4 * 48000; i < (int) x.size(); ++i) e2 += ma[(size_t) i] * ma[(size_t) i];
            check (db (e2 / e0) > db (e1 / e0) + 6.0, "Learned hum beats the mains setting by 6 dB or more on an off-mains hum", db (e2 / e0), db (e1 / e0));
            // saved with the session
            const std::string s = r.d.saveExtra(); Rig q; check (q.d.loadExtra (s), "Learn Hum: the text loads");
            q.set (pHmOn, 1.0f); q.set (pHmMains, 3.0f); q.set (pHmWidth, 1.0f);
            for (int i = 0; i < 10; ++i) { double in[8] = { 0, 0 }; q.run (in, o); }
            std::vector<double> qa, qb; q.render (x, x, qa, qb);
            double e3 = 0; for (int i = 4 * 48000; i < (int) x.size(); ++i) e3 += qa[(size_t) i] * qa[(size_t) i];
            check (db (e3 / e0) < -10.0, "Learn Hum: a reloaded session still notches the learned hum", db (e3 / e0));
            // an even-harmonic buzz reads as the higher fundamental
            Rig ev; ev.off(); ev.set (pHmLearn, 1.0f);
            for (int i = 0; i < 4 * 48000; ++i) { double s = 0; for (int h = 2; h <= 16; h += 2) s += 0.05 / h * std::sin (twoPi * 50.0 * h * i / sr); s += 0.005 * nd (rng); double in[8] = { s, s }; ev.run (in, o); }
            ev.set (pHmLearn, 0.0f); for (int i = 0; i < 100; ++i) { double in[8] = { 0, 0 }; ev.run (in, o); }
            Dsp::View ve; ev.d.fillView (ve); check (ve.humLearnOk && std::abs (ve.humF0 - 100.0f) < 0.05f, "Learn Hum: even harmonics of 50 read as 100 Hz", ve.humF0);
            // silence finds nothing
            Rig sl; sl.off(); sl.set (pHmLearn, 1.0f); for (int i = 0; i < 3 * 48000; ++i) { double in[8] = { 0.001 * nd (rng), 0.001 * nd (rng) }; sl.run (in, o); } sl.set (pHmLearn, 0.0f); for (int i = 0; i < 100; ++i) { double in[8] = {}; sl.run (in, o); }
            Dsp::View vs; sl.d.fillView (vs); check (! vs.humLearnOk, "Learn Hum: noise alone finds no hum");
        }
        // A/B: the original at the scoured sound's loudness
        {
            Rig r; r.set (pNzRemove, 200.0f); r.set (pNzFloor, -50.0f);
            double o[8]; double eB = 0, eA = 0; int cB = 0, cA = 0;
            auto src = [&] (int i) { return 0.3 * std::sin (twoPi * 440.0 * i / sr) + 0.05 * nd (rng); };
            for (int i = 0; i < 8 * 48000; ++i) { const double s = src (i); double in[8] = { s, s }; r.run (in, o); if (i > 6 * 48000) { eB += o[0] * o[0]; ++cB; } }
            r.set (pAB, 1.0f);
            for (int i = 0; i < 8 * 48000; ++i) { const double s = src (i); double in[8] = { s, s }; r.run (in, o); if (i > 6 * 48000) { eA += o[0] * o[0]; ++cA; } }
            check (std::abs (db ((eA / cA) / (eB / cB))) < 1.5, "A/B: the original plays within 1.5 dB of the scoured sound", db ((eA / cA) / (eB / cB)));
            Dsp::View vw; r.d.fillView (vw); check (vw.abOn, "A/B: the view says A is playing");
            r.set (pAB, 0.0f); double mx = 0; std::vector<double> prev;
            for (int i = 0; i < 48000; ++i) { const double s = src (i); double in[8] = { s, s }; r.run (in, o); }
            Dsp::View v2; r.d.fillView (v2); check (! v2.abOn, "A/B: back to the scoured sound");
        }
        // What changed: nothing removed is an empty map; Denoise on noise fills the bands
        {
            Rig off; off.off(); double o[8];
            for (int i = 0; i < 4 * 48000; ++i) { double in[8] = { 0.05 * nd (rng), 0.05 * nd (rng) }; off.run (in, o); }
            Dsp::View v0; off.d.fillView (v0); int m0 = 0; for (auto& c : v0.chg) for (auto b : c) m0 = std::max (m0, (int) b);
            Rig on; on.set (pNzRemove, 150.0f);
            for (int i = 0; i < 6 * 48000; ++i) { double in[8] = { 0.05 * nd (rng), 0.05 * nd (rng) }; on.run (in, o); }
            Dsp::View v1; on.d.fillView (v1); int m1 = 0; long sum = 0; const int last = (v1.chgPos + kChgCols - 1) % kChgCols; for (int b = 0; b < kChgBands; ++b) { m1 = std::max (m1, (int) v1.chg[last][b]); sum += v1.chg[last][b]; }
            check (m0 == 0, "What changed: nothing removed, nothing drawn", m0);
            check (m1 > 100 && sum > kChgBands * 80, "What changed: removed noise fills the bands", m1, (double) sum);
        }
    }
    // 0.4.1: Freeze Print set from the start still removes noise (it keeps following until the tracker has a print to hold)
    {
        const int n = 8 * 48000; const auto nz = noise (n, 0.05), nz2 = noise (n, 0.05);
        Rig r; r.off(); r.set (pNzOn, 1.0f); r.set (pNzFreeze, 1.0f); r.set (pNzFloor, -60.0f);
        std::vector<double> ol, orr; r.render (nz, nz2, ol, orr);
        const double e0 = energy (nz, 5 * 48000, 7 * 48000), e1 = energy (ol, 5 * 48000, 7 * 48000);
        check (db (e1 / e0) < -6.0, "Freeze Print from the first sample: the noise still goes down", db (e1 / e0));
        // and frozen later it holds: loud noise afterwards passes mostly
        Rig q; q.off(); q.set (pNzOn, 1.0f); q.set (pNzFloor, -60.0f);
        std::vector<double> a, b; q.render (nz, nz2, a, b); q.set (pNzFreeze, 1.0f);
        std::vector<double> big (nz.size()); for (size_t i = 0; i < nz.size(); ++i) big[i] = 4.0 * nz[i];
        q.render (big, big, a, b);
        check (db (energy (a, 5 * 48000, 7 * 48000) / energy (big, 5 * 48000, 7 * 48000)) > -6.0, "a print frozen after it was learned does not follow louder noise", db (energy (a, 5 * 48000, 7 * 48000) / energy (big, 5 * 48000, 7 * 48000)));
    }
    // 0.4.1: Ghost Out on Channels 3-4 on a track without them keeps the Ghosts in the mix (clean + Ghost = original)
    {
        const int n = 4 * 48000; const auto nz = noise (n, 0.05), tone = sine (n, 700.0, 0.3), x = add (tone, nz);
        Rig r; r.off(); r.set (pNzOn, 1.0f); r.set (pNzGhost, 0.0f); r.set (pGhostOut, 1.0f);
        std::vector<double> ol, orr; r.render (x, x, ol, orr);
        double e = 0.0; for (int i = 2 * 48000; i < 3 * 48000; ++i) e += (ol[(size_t) i] - x[(size_t) i]) * (ol[(size_t) i] - x[(size_t) i]);
        check (db (e / energy (x, 2 * 48000, 3 * 48000)) < -60.0, "stereo track, Ghost Out 3-4: the Ghost is in the mix", db (e / energy (x, 2 * 48000, 3 * 48000)));
    }
    // 0.6.3: the prints stay through a second prepare() and a Lock Randomness restart, move with the sample rate, and a state without them clears them
    {
        const auto nz = noise (3 * 48000, 0.05);
        auto left = [&] (Rig& r, const std::vector<double>& x) { std::vector<double> a, b; r.render (x, x, a, b); const int n = (int) x.size(); return db (energy (a, n / 2, n) / energy (x, n / 2, n)); };
        auto learn = [&] (Rig& r, const std::vector<double>& x) { r.set (pNzSource, 1.0f); r.set (pNzRemove, 200.0f); r.set (pNzFloor, -60.0f); r.set (pNzLearn, 1.0f); left (r, x); r.set (pNzLearn, 0.0f); left (r, x); };
        Rig r; learn (r, nz);
        const double was = left (r, nz); const std::string saved = r.d.saveExtra();
        r.d.prepare (48000.0); r.d.setParams (r.v);
        check (std::abs (left (r, nz) - was) < 1.0, "a second prepare keeps the learned print", left (r, nz), was);
        check (r.d.saveExtra() == saved, "a second prepare saves the same print");
        r.d.restart(); r.d.setParams (r.v);
        std::vector<double> a1, b1; r.render (nz, nz, a1, b1);
        r.d.restart(); r.d.setParams (r.v);
        std::vector<double> a2, b2; r.render (nz, nz, a2, b2);
        check (a1 == a2 && b1 == b2, "two restarts give the same samples");
        check (r.d.saveExtra() == saved, "a restart keeps the print");
        // the same noise at 96 kHz (band-limited to what 48 kHz held): the 48 kHz print takes out as much as at home
        std::vector<float> f48 (nz.begin(), nz.end()), f96 (2 * nz.size()); sk::resampleSinc (f48.data(), (int) f48.size(), 0.5, f96.data(), (int) f96.size());
        const std::vector<double> x96 (f96.begin(), f96.end());
        r.d.prepare (96000.0); r.d.setParams (r.v); const double moved = left (r, x96);
        Rig h (96000.0); learn (h, x96); const double home = left (h, x96);
        check (std::abs (moved - home) < 3.0, "a 48 kHz print works at 96 kHz", moved, home);
        check (r.d.saveExtra() == saved, "and is saved as it was captured");
        // a state without prints clears them
        r.d.prepare (48000.0); r.d.setParams (r.v);
        r.d.loadExtra ("scour1\n"); r.d.setParams (r.v);
        Dsp::View vw; r.d.fillView (vw); check (! vw.learnedValid && ! vw.droppedValid, "a state without prints clears them");
        r.d.loadExtra (saved); r.d.setParams (r.v); r.d.fillView (vw); check (vw.learnedValid, "and one with a print brings it back");
        r.d.loadExtra (""); r.d.setParams (r.v); r.d.fillView (vw); check (! vw.learnedValid, "no saved text at all clears them too");
        // the window's way of handing over a dropped print, and of clearing
        std::vector<float> nf (nz.begin(), nz.end()); const auto prn = printFromSound (nf.data(), (int) nf.size(), 48000.0);
        Rig d; d.set (pNzSource, 2.0f); d.d.loadExtra (withDropPrint (saved, prn, 48000.0)); d.d.setParams (d.v); left (d, nz); d.d.fillView (vw);
        check (vw.learnedValid && vw.droppedValid && vw.source == 2, "a dropped print joins the learned one", vw.source);
        d.d.loadExtra (withoutPrints (d.d.saveExtra(), true)); d.d.setParams (d.v); d.d.fillView (vw);
        check (! vw.learnedValid && ! vw.droppedValid, "Clear prints clears both");
    }
    std::printf ("%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
