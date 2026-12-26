#pragma once
// Cabal: a swell made from the sound's own hit. Plain C++, no JUCE; runs on a worker thread.
//
// The hit is rendered, sent through a reverb, turned round and kept as a recording of its own (State::swellSound, played by CabalSwellPlay.h, so it
// takes no layer), and everything else comes later by its length: the layers, the envelopes and LFOs the matrix uses, the gesture, the sub boom and
// the letting go of a key (g_swellwait). The sound after the swell is the sound as it was. Making it again replaces it; one step of undo.
#include "CabalVary.h"
#include "CabalMarks.h"

namespace cnc::swell
{
    inline constexpr const char* kName = "Swell from the hit";
    inline constexpr float kLengths[] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f };
    inline constexpr float kUnderHit = 6.0f;          // the swell's loudest moment sits this far under the hit's, in LU
    inline constexpr int kRoot = 60;

    inline bool has (const vary::Sound& s) { return s.st.swellSound != 0; }

    inline float tidy (float v) { return (float) (std::round ((double) v * 1.0e4) / 1.0e4); }      // later and back again is where it was, to the sample

    inline bool moves (const vary::Sound& s, int source) { for (const auto& r : s.st.row) if (r.used() && (r.source == source || r.via == source)) return true; return false; }

    // a curve over `was` seconds becomes one over `now` = was + by: what it held at the start stands for the swell (by > 0), or the swell's part goes (by < 0)
    template <int N> bool shiftCurve (Curve<N>& c, float was, float now, float by, float held)
    {
        if (c.n <= 0) return true;
        Curve<N> o; auto put = [&o] (float x, float y, float bend) { if (o.n >= N) return false; o.p[(size_t) o.n++] = { std::min (1.0f, std::max (0.0f, x)), y, bend }; return true; };
        bool fit = true;
        if (by > 0) fit = put (0, held, 0) && put (by / now - 0.0005f, held, 0);
        for (int i = 0; i < c.n; ++i) { const float t = c.p[(size_t) i].x * was + by; if (by < 0 && t < -0.0002f * was) continue; fit = put (t / now, c.p[(size_t) i].y, c.p[(size_t) i].bend) && fit; }      // taking a swell out drops its two points
        c = o; return fit;
    }

    // everything comes `by` seconds later (earlier when negative). false: something cannot move that far; `why` says what
    inline bool shift (vary::Sound& s, float by, double bpm, std::string& why)
    {
        const float beats = (float) (by * (bpm > 1 ? bpm : 120.0) / 60.0);
        auto later = [&] (int c, bool synced) { const float v = s.get (c) + (synced ? beats : by); if (v > control (c).hi + 1.0e-3f) return false; s.set (c, std::max (control (c).lo, tidy (v))); return true; };
        bool fit = true;
        for (int l = 0; l < kLayers; ++l) if (s.used (l)) fit = later (layerS (l, sDelay), s.geti (layerS (l, sAmpSync)) != 0) && fit;
        for (int e = 1; e <= 3; ++e) if (moves (s, mEnv1 + e)) fit = later (envP (e, nDelay), s.geti (envS (e, 0)) != 0) && fit;
        for (int n = 0; n < 6; ++n) if (moves (s, mLfo1 + n)) fit = later (lfoS (n, hDelay), false) && fit;
        if (! fit) { why = "A delay would go past its end: pick a shorter swell."; return false; }
        later (glob (uSwellWait), false);
        if (s.st.gesture.on)
        {
            auto& g = s.st.gesture; const float was = g.seconds, now = tidy (was + by);
            if (now > 60.0f || now < 0.05f) { why = "The gesture would be too long with this swell."; return false; }
            bool ok = shiftCurve (g.pitch, was, now, by, 0.5f) && shiftCurve (g.level, was, now, by, 1.0f);
            for (auto& c : g.lane) ok = shiftCurve (c, was, now, by, c.n > 0 ? c.p[0].y : 0.0f) && ok;
            if (! ok) { why = "A gesture curve has no room for two more points."; return false; }
            g.seconds = now;
        }
        return true;
    }

    // takes an earlier swell out and puts everything back where it was
    inline bool remove (vary::Sound& s, double bpm)
    {
        if (! has (s)) return false;
        const float by = s.get (glob (uSwellWait)); s.st.swellSound = 0; std::string why; shift (s, -by, bpm, why); s.st.set (glob (uSwellWait), 0); s.st.set (glob (uSwellLevel), 0); return true;
    }

    // why no swell can be made, "" when one can
    inline std::string refusal (const vary::Sound& s)
    {
        if (s.st.get (glob (uArpOn)) > 0.5f || s.st.get (glob (uStepOn)) > 0.5f) return "Turn the arpeggiator and the hand-set steps off first: a swell goes before one hit.";
        if (s.st.flight.on && s.st.flight.n > 0) return "Turn the flight off first: it is timed from the key.";
        if (s.st.gesture.on && s.st.gesture.ends == 1) return "This gesture loops: set it to play once or to hold, then make the swell.";
        for (int l = 0; l < kLayers; ++l) if (s.used (l)) return {};
        return "There is no sound yet.";
    }

    // a dark, wide reverb of eight lines, into two sides: only for the swell
    inline void reverb (const std::vector<float>& inL, const std::vector<float>& inR, std::vector<float>& L, std::vector<float>& R, double sr, size_t n, float seconds)
    {
        static constexpr float ms[8] = { 31.3f, 37.9f, 44.3f, 53.1f, 59.7f, 67.9f, 73.3f, 83.9f }, am[4] = { 4.1f, 6.7f, 9.3f, 13.9f };
        std::vector<float> line[8], ap[2][4]; size_t at[8] {}, aat[2][4] {}; float fb[8], lp[8] {}, low[2] {};
        const float t60 = 0.4f + 1.3f * seconds, damp = 1 - (float) std::exp (-6.283185307179586 * 5000 / sr), hp = 1 - (float) std::exp (-6.283185307179586 * 45 / sr);
        for (int k = 0; k < 8; ++k) { line[k].assign ((size_t) (ms[k] * 0.001 * sr) + 1, 0.0f); fb[k] = (float) std::pow (10.0, -3.0 * ms[k] * 0.001 / t60); }
        for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) ap[c][k].assign ((size_t) (am[k] * (c == 0 ? 1.0f : 1.13f) * 0.001 * sr) + 1, 0.0f);
        L.assign (n, 0.0f); R.assign (n, 0.0f);
        for (size_t i = 0; i < n; ++i)
        {
            float x[2] = { i < inL.size() ? inL[i] : 0.0f, i < inR.size() ? inR[i] : 0.0f };
            for (int c = 0; c < 2; ++c) { low[c] += (x[c] - low[c]) * hp; x[c] -= low[c]; for (int k = 0; k < 4; ++k) { float& d = ap[c][k][aat[c][k]]; const float y = d - 0.6f * x[c]; d = x[c] + 0.6f * y; x[c] = y; if (++aat[c][k] == ap[c][k].size()) aat[c][k] = 0; } }
            float v[8], sum = 0; for (int k = 0; k < 8; ++k) { lp[k] += (line[k][at[k]] - lp[k]) * damp; v[k] = lp[k] * fb[k]; sum += v[k]; }
            for (int k = 0; k < 8; ++k) { line[k][at[k]] = x[k & 1] + v[k] - 0.25f * sum + 1.0e-20f; if (++at[k] == line[k].size()) at[k] = 0; }
            L[i] = 0.5f * x[0] + 0.5f * (lp[0] - lp[2] + lp[4] - lp[6]); R[i] = 0.5f * x[1] + 0.5f * (lp[1] - lp[3] + lp[5] - lp[7]);
        }
    }

    struct Made { bool ok = false; std::string why; std::shared_ptr<Recording> rec; vary::Sound sound; float hitAt = 0; };

    // The sound with a swell of `seconds` before its hit. id: what names the recording (its content hash, worked out by the caller's `hash`)
    template <class Hash> Made make (vary::Renderer& r, const vary::Sound& from, float seconds, vary::Setup u, Hash&& hash)
    {
        Made m; vary::Sound s = from; remove (s, u.bpm);
        m.why = refusal (s); if (! m.why.empty()) return m;
        auto get = [&s] (int c) { return s.get (c); };
        const float h = (float) marks::hitSeconds (get, s.st, u.bpm); const int note = s.st.gesture.on ? s.st.gesture.note : kRoot;
        u.mode = sk::OutMode::stereo; u.hitAt = -1;

        // the hit alone: without what comes before it and without the stages that work on the whole sound
        vary::Sound dry = s; dry.st.gesture.on = false; dry.st.flight.on = false;
        for (int l = 0; l < kLayers; ++l) if (dry.used (l) && (float) ampEnvSet (get, l, s.st, u.bpm).delay < h - 0.03f) dry.host[(size_t) layerP (l, lMute)] = 1;
        for (int g : { uWeight, uRoom, uWidth, uEpic, uBass }) dry.st.set (glob (g), 0);
        vary::Clip hit; if (! r.render (dry, vary::Score::notes ({ note }, h + 1.0, 100, 0.5), u, hit)) { m.why = "The hit could not be rendered."; return m; }
        const size_t first = (size_t) (h * u.sr), slice = (size_t) (0.5 * u.sr), fade = (size_t) (0.05 * u.sr);
        std::vector<float> inL (slice, 0.0f), inR (slice, 0.0f); float peak = 0;
        for (size_t i = 0; i < slice && first + i < hit.size(); ++i)
        {
            const float g = i + fade > slice ? (float) (slice - i) / (float) fade : 1.0f; inL[i] = hit.ch[0][first + i] * g; inR[i] = hit.ch[1][first + i] * g; peak = std::max (peak, std::max (std::fabs (inL[i]), std::fabs (inR[i])));
        }
        if (peak < 1.0e-4f) { m.why = "The hit is silent: nothing to make a swell from."; return m; }

        // its reverb, turned round from its loudest moment on, so that it rises right into the hit; silence in front for whatever leads into the hit
        const size_t n = (size_t) std::lround (seconds * u.sr), lead = (size_t) std::lround (h * u.sr), most = (size_t) (0.6 * u.sr), window = (size_t) (0.01 * u.sr);
        std::vector<float> wetL, wetR; reverb (inL, inR, wetL, wetR, u.sr, n + most, seconds);
        size_t skip = 0; double loudest = 0;
        for (size_t at = 0; at + window <= most; at += window) { double e = 0; for (size_t i = at; i < at + window; ++i) e += wetL[i] * wetL[i] + wetR[i] * wetR[i]; if (e > loudest) { loudest = e; skip = at; } }
        auto rec = std::make_shared<Recording>(); rec->name = kName; rec->sr = u.sr; rec->L.assign (lead + n, 0.0f); rec->R.assign (lead + n, 0.0f); float top = 0;
        const size_t in = (size_t) (0.3 * (double) n), out = (size_t) (0.003 * u.sr);
        for (size_t i = 0; i < n; ++i)
        {
            float g = i < in ? (float) i / (float) in : 1.0f; g *= g; if (i + out > n) g *= (float) (n - i) / (float) out;
            auto& L = rec->L[lead + i]; auto& R = rec->R[lead + i]; L = wetL[skip + n - 1 - i] * g; R = wetR[skip + n - 1 - i] * g; top = std::max (top, std::max (std::fabs (L), std::fabs (R)));
        }
        if (top < 1.0e-6f) { m.why = "The hit is silent: nothing to make a swell from."; return m; }
        for (auto* c : { &rec->L, &rec->R }) for (auto& v : *c) v = (float) std::lround ((double) (v * 0.89f / top) * 8388607.0) / 8388607.0f;      // 24 bit, as the store keeps it
        rec->id = hash (rec->L, rec->R, rec->sr); rec->witnessAux = analyseWitness (*rec);

        // everything later, and the swell before it
        if (! shift (s, seconds, u.bpm, m.why)) return m;
        s.st.swellSound = rec->id; s.st.set (glob (uSwellLevel), 0);
        auto lib = std::make_shared<vary::Lib> (s.lib != nullptr ? *s.lib : vary::Lib {}); (*lib)[{ rec->id, eWitness }] = rec; s.lib = lib;

        // its level: heard alone (the layers muted) against the hit, so that it lands just under it
        vary::Sound alone = s; for (int i = 0; i < kLayers; ++i) { alone.host[(size_t) layerP (i, lMute)] = 1; alone.host[(size_t) layerP (i, lSolo)] = 0; }
        for (int g : { uWeight, uRoom, uWidth, uEpic, uBass }) alone.st.set (glob (g), 0); alone.st.gesture.on = false;
        vary::Clip sw; if (! r.render (alone, vary::Score::notes ({ note }, h + seconds, 100, 0.2), u, sw)) { m.why = "The swell could not be rendered."; return m; }
        const float want = vary::measure (hit, first, first + slice).moment - kUnderHit, got = vary::measure (sw).moment;
        if (got > -90 && want > -90) s.st.set (glob (uSwellLevel), std::max (control (glob (uSwellLevel)).lo, std::min (control (glob (uSwellLevel)).hi, want - got)));

        m.ok = true; m.rec = rec; m.sound = s; m.hitAt = h + seconds; return m;
    }
}
