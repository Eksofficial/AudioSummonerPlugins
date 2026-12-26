#pragma once
// Cabal: the state as text, for the project, presets and the clipboard. Plain C++, no JUCE. Message thread (it allocates).
//
//   cabal=1;key=field,field,...;key=...
//
// Only what differs from the default is written: an item that is all default is left out, a default field inside an item is empty, and default fields at
// its end are cut. Controls are written by their id ("~l1s_engine", host values "^l1_level"), engines by their name, sounds by their hash in hex, so
// adding controls or engines later does not change old text. Unknown keys are skipped. clean() is the one place that knows every range: it runs on the
// way out and on the way in, so no text can give a value out of range, and save, load, save gives the same text.
#include "CabalState.h"
#include <limits>
#include <memory>
#include <string_view>
#include <type_traits>
#include <unordered_map>

namespace cnc::text
{
    constexpr std::size_t kMaxText = 8u << 20;

    // ---- numbers, the same on every system and in every language setting
    inline bool readNumber (std::string_view s, double& out)
    {
        std::size_t i = 0; bool neg = false, any = false; if (i < s.size() && (s[i] == '-' || s[i] == '+')) neg = s[i++] == '-';
        std::uint64_t m = 0; int ex = 0, digits = 0; auto take = [&] (char c, bool frac) { any = true; if (digits < 18) { m = m * 10 + (std::uint64_t) (c - '0'); if (m > 0) ++digits; if (frac) --ex; } else if (! frac && ex < 1000) ++ex; };
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') take (s[i++], false);
        if (i < s.size() && s[i] == '.') { ++i; while (i < s.size() && s[i] >= '0' && s[i] <= '9') take (s[i++], true); }
        if (! any) return false;
        if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) { ++i; bool en = false; if (i < s.size() && (s[i] == '-' || s[i] == '+')) en = s[i++] == '-'; int e = 0; bool d = false; while (i < s.size() && s[i] >= '0' && s[i] <= '9') { d = true; e = std::min (9999, e * 10 + (s[i++] - '0')); } if (! d) return false; ex += en ? -e : e; }
        if (i != s.size()) return false;
        double v = (double) m; ex = std::max (-60, std::min (60, ex)); static const double p10[] = { 1,1e1,1e2,1e3,1e4,1e5,1e6,1e7,1e8,1e9,1e10,1e11,1e12,1e13,1e14,1e15,1e16,1e17,1e18,1e19,1e20,1e21,1e22 };
        while (ex > 0) { const int k = std::min (22, ex); v *= p10[k]; ex -= k; } while (ex < 0) { const int k = std::min (22, -ex); v /= p10[k]; ex += k; }
        out = neg ? -v : v; return true;
    }
    template <class T> std::string writeNumber (T v)                                          // the shortest text that reads back as the same number
    {
        const double d = (double) v; if (d == std::floor (d) && std::fabs (d) < 1e9) return std::to_string ((long long) d);
        char b[48]; for (int p = std::is_same_v<T, float> ? 5 : 9; p <= 15; ++p) { std::snprintf (b, sizeof b, "%.*g", p, d); for (char* c = b; *c; ++c) if (*c == ',') *c = '.'; double q = 0; if (readNumber (b, q) && (T) q == v) break; } return b;
    }
    inline std::string hex (std::uint64_t v) { char b[20]; std::snprintf (b, sizeof b, "%llx", (unsigned long long) v); return b; }
    inline std::uint64_t unhex (std::string_view s) { std::uint64_t v = 0; if (s.empty() || s.size() > 16) return 0; for (char c : s) { const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return 0; v = v << 4 | (std::uint64_t) d; } return v; }

    // ---- words: whole UTF-8 characters without control characters, ended by 0, the rest of the field 0
    template <std::size_t N> void cleanWords (std::array<char, N>& a)
    {
        std::array<char, N> o {}; std::size_t n = 0; auto at = [&] (std::size_t i) { return i < N ? (unsigned char) a[i] : 0u; };
        for (std::size_t i = 0; i < N && a[i] != 0;)
        {
            const unsigned c = at (i); const std::size_t len = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0;
            bool ok = len > 0 && c != 0x7f && c >= 0x20; for (std::size_t k = 1; k < len; ++k) ok = ok && (at (i + k) & 0xc0) == 0x80;
            if (ok && len == 3) ok = ! (c == 0xe0 && at (i + 1) < 0xa0) && ! (c == 0xed && at (i + 1) >= 0xa0); if (ok && len == 4) ok = ! (c == 0xf0 && at (i + 1) < 0x90) && ! (c == 0xf4 && at (i + 1) >= 0x90);
            if (! ok) { ++i; continue; } if (n + len > N - 1) break; for (std::size_t k = 0; k < len; ++k) o[n++] = a[i + k]; i += len;
        }
        a = o;
    }
    template <std::size_t N> void setWords (std::array<char, N>& a, std::string_view s) { a.fill (0); for (std::size_t i = 0; i < s.size() && i < N; ++i) a[i] = s[i]; if (s.size() >= N) a[N - 1] = 0; cleanWords (a); }
    template <std::size_t N> std::string getWords (const std::array<char, N>& a) { std::size_t n = 0; while (n < N && a[n] != 0) ++n; return std::string (a.data(), n); }

    // ---- every range of the state
    template <class T> T lim (T v, double lo, double hi) { if (! ((double) v >= lo)) return (T) lo; return (double) v > hi ? (T) hi : v; }
    inline float limF (float v, float lo, float hi, float def) { return std::isfinite (v) ? std::max (lo, std::min (hi, v)) + 0.0f : def; }
    template <int N> void cleanCurve (Curve<N>& c)
    {
        c.n = lim (c.n, 0, N); float x = 0; for (int i = 0; i < N; ++i) { auto& p = c.p[(size_t) i]; if (i >= c.n) { p = CurvePt {}; continue; } p.x = x = std::max (x, limF (p.x, 0, 1, x)); p.y = limF (p.y, 0, 1, 0); p.bend = limF (p.bend, -1, 1, 0); }
    }
    inline float cleanValue (int c, float v) { const auto& p = control (c); v = limF (v, p.lo, p.hi, p.def); return p.step >= 1 ? std::round (v) + 0.0f : v; }
    inline void clean (State& s)
    {
        for (int i = 0; i < kNumSoft; ++i) s.soft[(size_t) i] = cleanValue (kNumParams + i, s.soft[(size_t) i]);
        for (auto& t : s.tie) { if (t.from >= kNodes || t.to >= kNodes) t = Tie {}; t.from = lim (t.from, -1, kNodes - 1); t.to = lim (t.to, -1, kNodes - 1); t.kind = lim (t.kind, 0, kTieKinds - 1); }
        for (auto& r : s.row)
        {
            r.source = lim (r.source, 0, kSources - 1); r.via = lim (r.via, 0, kSources - 1); r.dest = lim (r.dest, -1, kNumControls - 1); r.rise = limF (r.rise, 0, 60, 0); r.fall = limF (r.fall, 0, 60, 0); r.viaDepth = limF (r.viaDepth, 0, 100, 100);
            r.low = limF (r.low, -100, 100, 0); r.high = limF (r.high, -100, 100, 100); r.offset = limF (r.offset, -100, 100, 0); r.bend = limF (r.bend, -1, 1, 0); r.engine = lim (r.engine, -1, kEngines); cleanCurve (r.curve); cleanCurve (r.viaCurve);
        }
        for (auto& c : s.env) cleanCurve (c); for (auto& c : s.lfo) cleanCurve (c);
        for (auto& q : s.seq) for (auto& e : q) { e.value = limF (e.value, -1, 1, 0); e.chance = limF (e.chance, 0, 100, 100); e.length = limF (e.length, 0, 200, 100); }
        for (auto& p : s.pattern) { p.locks &= 0x7f; for (auto& n : p.laneLen) n = lim (n, 1, 64); for (auto& a : p.step) { a.note = lim (a.note, -1, 127); a.octave = lim (a.octave, -4, 4); a.layer = lim (a.layer, 0, kLayers); a.velocity = lim (a.velocity, 0, 127); a.chance = lim (a.chance, 0, 100); a.length = lim (a.length, 0, 200); } }
        for (auto& c : s.chain) c = lim (c, 0, kPatterns - 1); s.chainLen = lim (s.chainLen, 0, kChain);
        s.nPath = lim (s.nPath, 0, kPath); for (int i = 0; i < kPath; ++i) { auto& p = s.path[(size_t) i]; if (i >= s.nPath) p = CurvePt {}; else p = { limF (p.x, -1, 1, 0), limF (p.y, -1, 1, 0), limF (p.bend, -1, 1, 0) }; }
        { unsigned seen = 0; for (auto f : s.fxOrder) if (f < kFx) seen |= 1u << f; if (seen != (1u << kFx) - 1) for (int i = 0; i < kFx; ++i) s.fxOrder[(size_t) i] = (std::uint8_t) i; }
        for (auto* a : { &s.fxSendAt, &s.fxReturnAt }) for (auto& v : *a) v = lim (v, 0, kFx); s.fxSolo = lim (s.fxSolo, -1, kFx - 1);
        s.nStutter = lim (s.nStutter, 0, kStutters); for (int i = 0; i < kStutters; ++i) { auto& b = s.stutter[(size_t) i]; if (i >= s.nStutter) b = Block {}; else { b.lane = lim (b.lane, 0, 4); b.start = lim (b.start, 0, 4095); b.len = lim (b.len, 0, 4096); } }
        for (auto& r : s.customChord) for (auto& v : r) v = lim (v, -48, 48);
        s.tuningNotes = lim (s.tuningNotes, 1, 128); for (auto& t : s.tuning) t = std::isfinite (t) ? lim (t, -12800, 12800) + 0.0 : 0.0;
        for (size_t l = 0; l < kLayers; ++l)
        {
            s.nZones[l] = lim (s.nZones[l], 0, kZones); for (int i = 0; i < kZones; ++i) { auto& z = s.zone[l][(size_t) i]; if (i >= s.nZones[l]) { z = ZoneRef {}; continue; } z.keyLo = lim (z.keyLo, 0, 127); z.keyHi = lim (z.keyHi, 0, 127); z.velLo = lim (z.velLo, 1, 127); z.velHi = lim (z.velHi, 1, 127); z.root = lim (z.root, 0, 127); z.robin = lim (z.robin, 0, 2); if (z.keyLo > z.keyHi) std::swap (z.keyLo, z.keyHi); if (z.velLo > z.velHi) std::swap (z.velLo, z.velHi); }
            cleanCurve (s.layerCurve[l]); for (auto& c : s.opEnv[l]) cleanCurve (c); for (auto& f : s.drawn[l]) for (auto& v : f) v = limF (v, -1, 1, 0);
            s.nSlices[l] = lim (s.nSlices[l], 0, kSlices); for (auto& q : s.sliceFx[l]) { q.gain = limF (q.gain, -24.0f, 12.0f, 0.0f); q.tune = limF (q.tune, -24.0f, 24.0f, 0.0f); q.attack = limF (q.attack, 0.0f, 100.0f, 0.0f); q.release = limF (q.release, 0.0f, 100.0f, 0.0f); } float x = 0; for (int i = 0; i < kSlices; ++i) { auto& v = s.slice[l][(size_t) i]; if (i >= s.nSlices[l]) v = 0; else v = x = std::max (x, limF (v, 0, 1, x)); }
        }
        for (auto& c : s.mpeCurve) cleanCurve (c);
        for (auto& e : s.learn) { if (e.cc < 0 || e.cc > 119 || e.dest < 0 || e.dest >= kNumControls) e = State::Learn {}; else { e.channel = lim (e.channel, 0, 16); e.lo = limF (e.lo, 0, 1, 0); e.hi = limF (e.hi, 0, 1, 1); } }   // an entry still waiting for its controller is not saved
        for (auto& n : s.macroName) cleanWords (n); cleanWords (s.tags); cleanWords (s.author); s.settle = s.settle >= 0 ? limF (s.settle, 0, 600, -1) : -1.0f; s.presetType = lim (s.presetType, -1, 63); s.lockGroups &= (1u << kLockGroups) - 1; { auto& v = s.vary; v.reach = limF (v.reach, 0, 100, 30); v.hold = limF (v.hold, 0.05f, 30, 1); v.count = lim (v.count, 1, 64); v.note = lim (v.note, 0, 127); } if (kNumControls & 31) s.lockControl.back() &= (1u << (kNumControls & 31)) - 1;
        auto& g = s.gesture; g.ends = lim (g.ends, 0, 2); g.note = lim (g.note, 0, 127); g.seconds = limF (g.seconds, 0.05f, 60, 2); g.pitchRange = limF (g.pitchRange, 0, 96, 12); cleanCurve (g.pitch); cleanCurve (g.level); for (auto& c : g.lane) cleanCurve (c);
        {
            auto& f = s.flight; f.layers &= (1u << kLayers) - 1; f.hitLayers &= (1u << kLayers) - 1; f.hit = limF (f.hit, 0, 1, 1); f.seconds = limF (f.seconds, 0.05f, 60, 3); f.speed = limF (f.speed, 0.25f, 4, 1); f.distance = limF (f.distance, 0.1f, 4, 1); f.size = limF (f.size, 0, 1, 0.3f); f.wild = limF (f.wild, 0, 1, 0); f.tone = limF (f.tone, -1, 1, 0);
            auto path = [] (auto& p, int& n) { n = lim (n, 0, (int) p.size()); float t = 0; for (int i = 0; i < (int) p.size(); ++i) { auto& q = p[(size_t) i]; if (i >= n) { q = FlightPt {}; continue; } q.x = limF (q.x, -100, 100, 0); q.y = limF (q.y, -100, 100, 0); q.t = t = std::max (t, limF (q.t, 0, 1, t)); } };
            path (f.p, f.n); for (auto& y : f.layer) { y.time = limF (y.time, -30, 30, 0); y.angle = limF (y.angle, -180, 180, 0); y.distance = limF (y.distance, -100, 100, 0); path (y.p, y.n); }
        }
    }

    // What belongs to this set-up and not to a sound: MIDI learn, the locks and these controls. Presets neither hold nor change it.
    inline bool isSetup (int c) { for (int g : { (int) uMpe, (int) uMpeBend, (int) uMpeChannels, (int) uLive, (int) uRender, (int) uModFine, (int) uPartials, (int) uCpuLimit, (int) uSaveLink }) if (c == glob (g)) return true; return false; }
    inline void keepSetup (const State& from, State& to) { to.learn = from.learn; to.lockGroups = from.lockGroups; to.lockControl = from.lockControl; to.vary = from.vary; for (int c = kNumParams; c < kNumControls; ++c) if (isSetup (c)) to.set (c, from.get (c)); }

    inline const std::unordered_map<std::string_view, int>& ids() { static const auto m = [] { std::unordered_map<std::string_view, int> q; for (int i = 0; i < kNumControls; ++i) q.emplace (control (i).id, i); return q; }(); return m; }
    inline int engineByName (std::string_view s) { for (int e = 0; e <= kEngines; ++e) if (s == kEngineName[e]) return e; return -1; }
    inline bool isEngine (int c) { return c >= sLayers && c < sFilters && (c - sLayers) % kLayerS == sEngine; }

    // ---- the fields of an item, written and read by one description
    struct FieldsOut
    {
        std::vector<std::string> f;
        template <class T> void operator() (T& v) { if constexpr (std::is_same_v<T, bool>) f.push_back (v ? "1" : "0"); else f.push_back (writeNumber (v)); }
        void id (std::int16_t& c) { f.push_back (c >= 0 && c < kNumControls ? control (c).id : "-"); }
        void engine (std::int8_t& e) { f.push_back (e >= 0 && e <= kEngines ? kEngineName[(size_t) e] : "-"); }
        void hash (std::uint64_t& h) { f.push_back (hex (h)); }
        template <std::size_t N> void words (std::array<char, N>& a) { std::string o; for (char ch : getWords (a)) { const auto c = (unsigned char) ch; if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ' || c == '_' || c == '-' || c == '.') o += ch; else { char b[4]; std::snprintf (b, sizeof b, "%%%02x", c); o += b; } } f.push_back (o); }
    };
    struct FieldsIn
    {
        std::string_view s; bool done = false;
        std::string_view next() { if (done) return {}; const auto k = s.find (','); auto r = s.substr (0, k); if (k == std::string_view::npos) done = true; else s.remove_prefix (k + 1); return r; }
        template <class T> void operator() (T& v) { double d; if (! readNumber (next(), d)) return; if constexpr (std::is_same_v<T, bool>) v = d > 0.5; else if constexpr (std::is_integral_v<T>) v = (T) std::max ((double) std::numeric_limits<T>::lowest(), std::min ((double) std::numeric_limits<T>::max(), std::round (d))); else v = (T) std::max (-1e30, std::min (1e30, d)); }
        void id (std::int16_t& c) { const auto t = next(); if (t.empty()) return; const auto i = ids().find (t); c = i == ids().end() ? (std::int16_t) -1 : (std::int16_t) i->second; }
        void engine (std::int8_t& e) { const auto t = next(); if (! t.empty()) e = (std::int8_t) engineByName (t); }
        void hash (std::uint64_t& h) { const auto t = next(); if (! t.empty()) h = unhex (t); }
        template <std::size_t N> void words (std::array<char, N>& a) { const auto t = next(); if (t.empty()) return; std::string o; for (std::size_t i = 0; i < t.size(); ++i) { if (t[i] == '%' && i + 2 < t.size()) { o += (char) unhex (t.substr (i + 1, 2)); i += 2; } else o += t[i]; } setWords (a, o); }
    };
    template <class F, int N> void points (F& f, Curve<N>& c) { f (c.n); c.n = lim (c.n, 0, N); for (int i = 0; i < c.n; ++i) { auto& p = c.p[(size_t) i]; f (p.x); f (p.y); f (p.bend); } }

    template <class A> void describe (A& a, State& s, State& d, bool setup)
    {
        auto many = [&a] (const char* key, auto& x, auto& y, auto fn) { for (std::size_t i = 0; i < x.size(); ++i) a (key + std::to_string (i), x[i], y[i], fn); };
        auto curve = [] (auto& f, auto& c) { points (f, c); }; auto row = [] (auto& f, auto& r) { for (auto& v : r) f (v); };
        many ("tie", s.tie, d.tie, [] (auto& f, Tie& t) { f (t.from); f (t.to); f (t.kind); });
        many ("row", s.row, d.row, [] (auto& f, Row& r) { f (r.source); f.id (r.dest); f (r.on); f (r.both); f (r.via); f (r.viaDepth); f (r.rise); f (r.fall); f (r.low); f (r.high); f (r.offset); f (r.bend); f (r.drawn); f (r.shared); f.engine (r.engine); });
        many ("rowc", s.row, d.row, [] (auto& f, Row& r) { points (f, r.curve); }); many ("rowv", s.row, d.row, [] (auto& f, Row& r) { points (f, r.viaCurve); });
        many ("env", s.env, d.env, curve); many ("lfo", s.lfo, d.lfo, curve); many ("mpe", s.mpeCurve, d.mpeCurve, curve);
        for (std::size_t q = 0; q < s.seq.size(); ++q) many (("seq" + std::to_string (q) + ".").c_str(), s.seq[q], d.seq[q], [] (auto& f, SeqStep& e) { f (e.value); f (e.chance); f (e.length); f (e.slide); });
        for (std::size_t p = 0; p < s.pattern.size(); ++p)
        {
            many (("arp" + std::to_string (p) + ".").c_str(), s.pattern[p].step, d.pattern[p].step, [] (auto& f, ArpStep& e) { f (e.note); f (e.octave); f (e.layer); f (e.velocity); f (e.chance); f (e.length); f (e.slide); f (e.rest); });
            a ("lanes" + std::to_string (p), s.pattern[p], d.pattern[p], [] (auto& f, Pattern& x) { for (auto& n : x.laneLen) f (n); f (x.locks); });
        }
        a ("chain", s, d, [] (auto& f, State& x) { f (x.chainLen); for (auto& c : x.chain) f (c); });
        a ("path", s, d, [] (auto& f, State& x) { f (x.nPath); x.nPath = lim (x.nPath, 0, kPath); for (int i = 0; i < x.nPath; ++i) { auto& p = x.path[(size_t) i]; f (p.x); f (p.y); f (p.bend); } });
        a ("fx", s, d, [] (auto& f, State& x) { for (auto& o : x.fxOrder) f (o); for (auto& o : x.fxSendAt) f (o); for (auto& o : x.fxReturnAt) f (o); f (x.fxSolo); f (x.fxBypass); });
        a ("stutter", s, d, [] (auto& f, State& x) { f (x.nStutter); x.nStutter = lim (x.nStutter, 0, kStutters); for (int i = 0; i < x.nStutter; ++i) { auto& b = x.stutter[(size_t) i]; f (b.lane); f (b.start); f (b.len); f (b.arg); } });
        many ("chord", s.customChord, d.customChord, row); a ("tuning", s, d, [] (auto& f, State& x) { f (x.tuned); f (x.tuningNotes); for (auto& t : x.tuning) f (t); });
        many ("sound", s.sound, d.sound, [] (auto& f, std::uint64_t& h) { f.hash (h); }); a ("swell", s, d, [] (auto& f, State& x) { f.hash (x.swellSound); }); many ("curve", s.layerCurve, d.layerCurve, curve);
        for (std::size_t l = 0; l < kLayers; ++l)
        {
            const auto n = std::to_string (l); a ("zones" + n, s.nZones[l], d.nZones[l], [] (auto& f, int& x) { f (x); });
            many (("zone" + n + ".").c_str(), s.zone[l], d.zone[l], [] (auto& f, ZoneRef& z) { f.hash (z.sound); f (z.keyLo); f (z.keyHi); f (z.velLo); f (z.velHi); f (z.root); f (z.robin); });
            many (("openv" + n + ".").c_str(), s.opEnv[l], d.opEnv[l], curve); many (("drawn" + n + ".").c_str(), s.drawn[l], d.drawn[l], row);
            a ("slices" + n, s, d, [l] (auto& f, State& x) { f (x.nSlices[l]); x.nSlices[l] = lim (x.nSlices[l], 0, kSlices); for (int i = 0; i < x.nSlices[l]; ++i) f (x.slice[l][(size_t) i]); });
            a ("slfx" + n, s, d, [l] (auto& f, State& x) { int m = 0; for (int i = 0; i < kSlices; ++i) if (! x.sliceFx[l][(size_t) i].flat()) m = i + 1; f (m); m = lim (m, 0, kSlices); for (int i = 0; i < m; ++i) { auto& q = x.sliceFx[l][(size_t) i]; f (q.gain); f (q.tune); f (q.attack); f (q.release); f (q.reverse); } });
        }
        many ("macro", s.macroName, d.macroName, [] (auto& f, auto& w) { f.words (w); });
        a ("gesture", s.gesture, d.gesture, [] (auto& f, Gesture& g) { f (g.on); f (g.keys); f (g.follow); f (g.exact); f (g.ends); f (g.note); f (g.seconds); f (g.pitchRange); });
        a ("gpitch", s.gesture.pitch, d.gesture.pitch, curve); a ("glevel", s.gesture.level, d.gesture.level, curve); many ("glane", s.gesture.lane, d.gesture.lane, curve);
        {
            auto path = [] (auto& f, auto& p, int& n) { f (n); n = lim (n, 0, (int) p.size()); for (int i = 0; i < n; ++i) { auto& q = p[(size_t) i]; f (q.x); f (q.y); f (q.t); } };
            a ("flight", s.flight, d.flight, [] (auto& f, Flight& x) { f (x.on); f (x.keys); f (x.follow); f (x.reverse); f (x.loop); f (x.layers); f (x.hitLayers); f (x.hit); f (x.seconds); f (x.speed); f (x.distance); f (x.size); f (x.wild); f (x.tone); f (x.input); });
            a ("fpath", s.flight, d.flight, [path] (auto& f, Flight& x) { path (f, x.p, x.n); });
            many ("flayer", s.flight.layer, d.flight.layer, [path] (auto& f, FlightLayer& y) { f (y.time); f (y.angle); f (y.distance); path (f, y.p, y.n); });
        }
        a ("settle", s.settle, d.settle, [] (auto& f, float& v) { f (v); }); a ("about", s, d, [] (auto& f, State& x) { f (x.presetType); f.words (x.tags); f.words (x.author); });
        if (setup) { many ("learn", s.learn, d.learn, [] (auto& f, State::Learn& e) { f (e.cc); f (e.channel); f.id (e.dest); f (e.lo); f (e.hi); }); a ("lockgroups", s.lockGroups, d.lockGroups, [] (auto& f, std::uint32_t& v) { f (v); }); a ("vary", s.vary, d.vary, [] (auto& f, VarySet& v) { f (v.seed); f (v.reach); f (v.hold); f (v.count); f (v.note); f (v.time); f (v.pitch); f (v.gesture); for (auto& t : v.turn) f (t); f (v.hitFrame); }); }
    }

    struct Writer
    {
        std::string& o;
        template <class T, class F> void operator() (const std::string& key, T& x, T& def, F fn)
        {
            if constexpr (! std::is_same_v<T, State>) if (std::memcmp (&x, &def, sizeof (T)) == 0) return;
            FieldsOut a, b; fn (a, x); fn (b, def); std::size_t n = a.f.size(); while (n > 0 && n <= b.f.size() && a.f[n - 1] == b.f[n - 1]) --n; if (n == 0) return;
            o += key; o += '='; for (std::size_t i = 0; i < n; ++i) { if (i > 0) o += ','; if (i >= b.f.size() || a.f[i] != b.f[i]) o += a.f[i]; } o += ';';
        }
    };
    struct Reader
    {
        const std::unordered_map<std::string_view, std::string_view>& m;
        template <class T, class F> void operator() (const std::string& key, T& x, T&, F fn) { const auto i = m.find (key); if (i == m.end()) return; FieldsIn f { i->second }; fn (f, x); }
    };

    // host: kNumParams plain values, or null. setup: MIDI learn, locks and the set-up controls too (a project, not a preset).
    inline std::string write (const State& from, bool setup = true, const float* host = nullptr)
    {
        auto s = std::make_unique<State> (from), d = std::make_unique<State>(); clean (*s); std::string o = "cabal=" + std::to_string (kStateVersion) + ";"; o.reserve (4096);
        if (host != nullptr) for (int c = 0; c < kNumParams; ++c) { const float v = cleanValue (c, host[c]); if (v != control (c).def) { o += '^'; o += control (c).id; o += '='; o += writeNumber (v); o += ';'; } }
        for (int c = kNumParams; c < kNumControls; ++c) { if (! setup && isSetup (c)) continue; const float v = s->get (c); if (v == control (c).def) continue; o += '~'; o += control (c).id; o += '='; o += isEngine (c) ? std::string (kEngineName[(int) v]) : writeNumber (v); o += ';'; }
        Writer w { o }; describe (w, *s, *d, setup);
        if (setup) { std::string l; for (int c = 0; c < kNumControls; ++c) if (s->locked (c)) { l += l.empty() ? "" : ","; l += control (c).id; } if (! l.empty()) o += "locks=" + l + ";"; }
        return o;
    }
    // False, and nothing changed, when this is no state text at all. Damaged parts keep their default. A newer version is read as far as it is known.
    inline bool read (std::string_view t, State& into, float* host = nullptr)
    {
        while (! t.empty() && (unsigned char) t.front() <= ' ') t.remove_prefix (1);
        if (t.size() > kMaxText || t.substr (0, 6) != "cabal=") return false;
        std::unordered_map<std::string_view, std::string_view> m; while (! t.empty()) { const auto k = t.find (';'); const auto item = t.substr (0, k); if (const auto e = item.find ('='); e != std::string_view::npos && e > 0) m[item.substr (0, e)] = item.substr (e + 1); if (k == std::string_view::npos) break; t.remove_prefix (k + 1); }
        auto s = std::make_unique<State>(), d = std::make_unique<State>(); if (host != nullptr) for (int c = 0; c < kNumParams; ++c) host[c] = control (c).def;
        for (const auto& [key, v] : m) if (key[0] == '~' || key[0] == '^')
        {
            const auto i = ids().find (key.substr (1)); if (i == ids().end() || (key[0] == '~') != (i->second >= kNumParams)) continue; const int c = i->second; double x = 0;
            if (isEngine (c)) { const int e = engineByName (v); if (e >= 0) s->set (c, (float) e); continue; }
            if (! readNumber (v, x)) continue; const float y = cleanValue (c, (float) std::max (-1e30, std::min (1e30, x))); if (c >= kNumParams) s->set (c, y); else if (host != nullptr) host[c] = y;
        }
        Reader r { m }; describe (r, *s, *d, true);
        if (const auto i = m.find ("locks"); i != m.end()) { FieldsIn f { i->second }; while (! f.done) if (const auto q = ids().find (f.next()); q != ids().end()) s->lock (q->second, true); }
        clean (*s); into = *s; return true;
    }
}
