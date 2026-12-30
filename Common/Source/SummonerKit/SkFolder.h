#pragma once

// SkFolder.h (opt-in, plain C++, no JUCE): "point a bank at a folder". Looks at
// a list of sound files (their names, the folders they sit in, and a quick
// analysis of the first seconds) and decides which file belongs in which slot
// of an engine's banks. The JUCE side (reading the folder, loading the picks)
// is SkFolderUI.h.
//
//   analyze()   one sound -> Features (length, attack, decay, tone, brightness,
//               low end, steadiness, number of hits)
//   score()     how well a candidate fits a Category (name words + features)
//   assign()    the best candidates into each Target's free slots; seed 0 is
//               the best fit, another seed shuffles among the near-best, and
//               the same seed always gives the same picks
//   summary()   a one-line report
//
// A Category is a bank's idea of itself: words that appear in file or folder
// names ("clash, sword, steel"), words that rule a file out, and ranges of the
// features that a sound of that kind usually has. Each plugin writes its own
// table (LegionFolder.h, SiegecraftFolder.h). The ranges are first guesses
// from how such sounds usually look, not tuned on a real library.

#include <algorithm>
#include "SkUcs.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace sk::folder
{
    struct Features
    {
        float seconds = 0.0f;   // the whole file
        float peak = 0.0f;
        float attack = 0.0f;    // s from 10 % to 90 % of the loudest point
        float decay = 0.0f;     // s from the loudest point to -30 dB (to the end if it never gets there)
        float tonal = 0.0f;     // 0 noise .. 1 a clear pitch
        float bright = 0.0f;    // share of the energy above about 2 kHz
        float low = 0.0f;       // share of the energy below about 250 Hz
        float steady = 0.0f;    // mean level / loudest level: 1 = a drone, 0.1 = one sharp hit
        int hits = 0;           // separate attacks
    };

    // x: mono, at most a few seconds, leading silence already trimmed
    inline Features analyze (const float* x, int n, double sr, float fileSeconds)
    {
        Features f;
        f.seconds = fileSeconds;
        if (x == nullptr || n < 64 || sr < 1000.0) return f;

        const float aA = std::exp (-1.0f / (0.002f * (float) sr));
        const float aR = std::exp (-1.0f / (0.030f * (float) sr));
        const float cLow = 1.0f - std::exp (-6.2831853f * 250.0f / (float) sr);
        const float cMid = 1.0f - std::exp (-6.2831853f * 2000.0f / (float) sr);

        std::vector<float> env ((size_t) n);
        double E = 0.0, ELow = 0.0, EMid = 0.0;
        float e = 0.0f, l1 = 0.0f, l2 = 0.0f, m1 = 0.0f, m2 = 0.0f, pk = 0.0f, emax = 0.0f;
        int emaxAt = 0;
        double sumEnv = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float v = x[i], a = std::fabs (v);
            pk = std::max (pk, a);
            e = a > e ? a + aA * (e - a) : a + aR * (e - a);
            env[(size_t) i] = e;
            sumEnv += e;
            if (e > emax) { emax = e; emaxAt = i; }
            l1 += cLow * (v - l1); l2 += cLow * (l1 - l2);
            m1 += cMid * (v - m1); m2 += cMid * (m1 - m2);
            E += (double) v * v; ELow += (double) l2 * l2; EMid += (double) m2 * m2;
        }
        f.peak = pk;
        if (emax < 1.0e-6f || E <= 1.0e-12) return f;
        f.low = (float) std::min (1.0, ELow / E);
        f.bright = (float) std::max (0.0, 1.0 - std::min (1.0, EMid / E));
        f.steady = (float) (sumEnv / n) / emax;

        int t10 = 0, t90 = emaxAt;
        for (int i = 0; i < n; ++i) if (env[(size_t) i] > 0.1f * emax) { t10 = i; break; }
        for (int i = t10; i < n; ++i) if (env[(size_t) i] >= 0.9f * emax) { t90 = i; break; }
        f.attack = (float) (t90 - t10) / (float) sr;
        int tEnd = n;
        for (int i = emaxAt; i < n; ++i) if (env[(size_t) i] < emax * 0.0316f) { tEnd = i; break; }
        f.decay = (float) (tEnd - emaxAt) / (float) sr;

        // separate attacks: up through 35 % after having been below 15 %, at least 50 ms apart
        {
            bool below = true;
            int last = -(int) sr;
            for (int i = 0; i < n; ++i)
            {
                const float v = env[(size_t) i];
                if (v < 0.15f * emax) below = true;
                else if (below && v > 0.35f * emax && i - last > (int) (0.05 * sr)) { ++f.hits; below = false; last = i; }
            }
            f.hits = std::max (1, f.hits);
        }

        // tone: autocorrelation of a window after the attack, 8 kHz or so, lags for 70 Hz to 1 kHz;
        // the first dip below zero must come first (a low-passed noise has no peak after it)
        {
            const int D = std::max (1, (int) std::lround (sr / 8000.0));
            const int dn = n / D;
            const int W = std::min (2048, dn);
            if (W >= 256)
            {
                int start = std::min (dn - W, (emaxAt + (int) (0.03 * sr)) / D);
                start = std::max (0, start);
                std::vector<float> d ((size_t) W);
                double mean = 0.0;
                for (int i = 0; i < W; ++i)
                {
                    double s = 0.0;
                    for (int k = 0; k < D; ++k) s += x[(size_t) ((start + i) * D + k)];
                    d[(size_t) i] = (float) (s / D);
                    mean += d[(size_t) i];
                }
                mean /= W;
                double e0 = 0.0;
                for (auto& v : d) { v -= (float) mean; e0 += (double) v * v; }
                if (e0 > 1.0e-10)
                {
                    const int maxLag = std::min (120, W / 3);
                    bool dipped = false;
                    float best = 0.0f;
                    for (int lag = 1; lag <= maxLag; ++lag)
                    {
                        double c = 0.0, ea = 0.0, eb = 0.0;
                        for (int i = 0; i + lag < W; ++i)
                        {
                            c += (double) d[(size_t) i] * d[(size_t) (i + lag)];
                            ea += (double) d[(size_t) i] * d[(size_t) i];
                            eb += (double) d[(size_t) (i + lag)] * d[(size_t) (i + lag)];
                        }
                        const float r = (float) (c / std::sqrt (ea * eb + 1.0e-20));
                        if (! dipped) { if (r < 0.0f) dipped = true; }
                        else if (lag >= 8) best = std::max (best, r);
                    }
                    f.tonal = std::min (1.0f, std::max (0.0f, best));
                }
            }
        }
        return f;
    }

    //==========================================================================
    struct Range
    {
        float lo = 0.0f, hi = 1.0e9f;
        bool any() const { return lo <= 0.0f && hi >= 1.0e8f; }   // unconstrained
    };

    // what a sound of this kind usually looks like (unset = anything)
    struct Profile { Range seconds, attack, decay, tonal, bright, low, steady, hits; };

    // Prof().sec (0.2, 3).attack (0, 0.03).tonal (0, 0.5): a Profile written a field at a time
    struct Prof
    {
        Profile p;
        Prof& sec (float a, float b = 1.0e9f) { p.seconds = { a, b }; return *this; }
        Prof& attack (float a, float b) { p.attack = { a, b }; return *this; }
        Prof& decay (float a, float b) { p.decay = { a, b }; return *this; }
        Prof& tonal (float a, float b) { p.tonal = { a, b }; return *this; }
        Prof& bright (float a, float b) { p.bright = { a, b }; return *this; }
        Prof& low (float a, float b) { p.low = { a, b }; return *this; }
        Prof& steady (float a, float b) { p.steady = { a, b }; return *this; }
        Prof& hits (float a, float b) { p.hits = { a, b }; return *this; }
        operator Profile() const { return p; }
    };

    struct Category
    {
        const char* name;       // shown in the report
        const char* keywords;   // comma separated, matched at the start of a word in the file and folder names
        const char* avoid;      // same; a match makes the category unlikely (may be "")
        Profile profile;
        const char* ucs = "";   // UCS CatID prefixes ("CRWDWalla" = category CRWD + sub-category Walla), comma separated, matched case-insensitively at the start of a CatID
    };

    // `count` slots from `first` belong to this category
    struct Target { int first; int count; Category cat; };

    struct Candidate
    {
        std::string path;
        std::string name;      // normalizeName() of the file name without its extension
        std::string folders;   // normalizeName() of the folders above it (nearest first, up to 3, joined by a space)
        Features f;
        bool ucs = false;      // the file name starts with a UCS CatID (see parseUcs)
        std::string catId;     // that CatID, lower case ("crwdwalla")
        bool hasTake = false;  // (opt-in) the file holds several sounds: `take` is what the best of them is like
        Features take;
    };

    // UCS (Universal Category System) file names: CatID_FXName_CreatorID_SourceID_..., where the CatID is a category
    // short code and a sub-category short code run together (CRWDWalla_Busy Tavern_ABC_Lib.wav, DSGNStngr_Brass Hit_...),
    // optionally followed by "-UserCategory" before the first underscore. `stem` is the file name without its extension.
    // It is UCS only if the text before the first underscore or hyphen is a CatID of the official list (SkUcs.h, v8.2.1,
    // ignoring case) and there is an underscore after it, so SWORD_clash_01 and Sword_Clash_01 are not UCS but WIND_Gentle is.
    // On success catId is the CatID in lower case and rest is everything after it.
    inline bool parseUcs (const std::string& stem, std::string& catId, std::string& rest)
    {
        const size_t e = stem.find_first_of ("_-");
        if (e == std::string::npos || e < 2 || stem.find ('_') == std::string::npos) return false;
        const std::string id = stem.substr (0, e);
        if (sk::ucs::find (id) < 0) return false;
        catId = id;
        for (auto& ch : catId) if (ch >= 'A' && ch <= 'Z') ch = (char) (ch - 'A' + 'a');
        rest = stem.substr (e + 1);
        return true;
    }

    // "Sword_Clash-03.wav" and "SwordClash03" -> "sword clash 03": words split at punctuation and at
    // capitals, lower case. Keywords match at the start of such a word, with an ending or as the first half of a
    // compound ("hit" finds "hits", "sword" finds "swordclash"; "horn" no longer finds "hornet", "wind" "window").
    inline std::string normalizeName (const std::string& in)
    {
        std::string o;
        for (size_t i = 0; i < in.size(); ++i)
        {
            const char c = in[i];
            const bool up = c >= 'A' && c <= 'Z', lo = c >= 'a' && c <= 'z', dg = c >= '0' && c <= '9';
            if (! (up || lo || dg)) { if (! o.empty() && o.back() != ' ') o += ' '; continue; }
            if (up && i > 0)
            {
                const char p = in[i - 1];
                if ((p >= 'a' && p <= 'z') || (p >= '0' && p <= '9')) { if (! o.empty() && o.back() != ' ') o += ' '; }
            }
            o += up ? (char) (c - 'A' + 'a') : c;
        }
        while (! o.empty() && o.back() == ' ') o.pop_back();
        return o;
    }

    // may `rest` follow the keyword `w` inside one word? An ending (hits, clashes, dripping, windy, rattling), digits,
    // the second half of a compound (waterfall, hoofbeats), or another keyword of the same list (swordclash)
    inline bool wordEnds (const std::string& w, const std::string& rest, const char* words)
    {
        if (rest.empty() || (rest[0] >= '0' && rest[0] <= '9')) return true;
        if (w == "bear" && rest == "ing") return false;
        static const char* const tails[] = { "s", "es", "ing", "ings", "ed", "er", "ers", "y", "fall", "falls", "drop", "drops", "hit", "hits", "clap", "claps", "beat", "beats",
                                             "step", "steps", "fight", "fights", "shot", "shots", "blow", "blows", "clash", "crash", "swing", "loop", "song", "songs", "bed",
                                             "call", "calls", "fire", "place", "wood", "work", "slam", "chime", "chimes", "amb", "sfx" };
        for (const char* t : tails) if (rest == t) return true;
        const std::string twice = rest.substr (0, 1);                                  // drip -> dripping
        if (twice[0] == w.back() && (rest.substr (1) == "ing" || rest.substr (1) == "ed" || rest.substr (1) == "er")) return true;
        std::string k;                                                                 // another keyword (with its own ending)
        for (const char* p = words;; ++p)
        {
            if (*p == ',' || *p == 0)
            {
                if (k.size() >= 3 && rest.compare (0, k.size(), k) == 0)
                {
                    const std::string after = rest.substr (k.size());
                    if (after.empty() || after == "s" || after == "es" || after == "ing") return true;
                }
                k.clear();
                if (*p == 0) break;
            }
            else if (! (k.empty() && *p == ' ')) k += *p;
        }
        return false;
    }

    inline bool anyWord (const std::string& hay, const char* words)
    {
        if (words == nullptr) return false;
        std::string w;
        for (const char* p = words;; ++p)
        {
            if (*p == ',' || *p == 0)
            {
                while (! w.empty() && w.back() == ' ') w.pop_back();
                if (! w.empty())
                {
                    // as written, and without a last "e" before -ing and -ed (rattle -> rattling)
                    const bool dropE = w.size() >= 4 && w.back() == 'e';
                    const std::string stem = dropE ? w.substr (0, w.size() - 1) : w;
                    for (size_t at = hay.find (stem); at != std::string::npos; at = hay.find (stem, at + 1))
                    {
                        if (at != 0 && hay[at - 1] != ' ') continue;
                        const size_t end = std::min (hay.find (' ', at + stem.size()), hay.size());
                        const std::string word = hay.substr (at, end - at);
                        if (word.compare (0, w.size(), w) == 0 && wordEnds (w, word.substr (w.size()), words)) return true;
                        if (dropE) { const std::string r = word.substr (stem.size()); if (r == "ing" || r == "ed") return true; }
                    }
                }
                w.clear();
                if (*p == 0) break;
            }
            else if (! (w.empty() && *p == ' ')) w += *p;
        }
        return false;
    }

    inline float fit (float v, Range r, float minMargin)
    {
        if (v >= r.lo && v <= r.hi) return 1.0f;
        const float d = v < r.lo ? r.lo - v : v - r.hi;
        const float width = r.hi >= 1.0e8f ? std::max (r.lo, 0.1f) * 1.2f : r.hi - r.lo;
        const float m = std::max (minMargin, 0.5f * width);
        return std::max (0.0f, 1.0f - d / m);
    }

    // 0..1 how well the features fit the profile (1 when it constrains nothing)
    inline float profileFit (const Features& f, const Profile& p)
    {
        float sum = 0.0f; int n = 0;
        auto add = [&] (float v, Range r, float mm) { if (! r.any()) { sum += fit (v, r, mm); ++n; } };
        add (f.seconds, p.seconds, 0.2f);
        add (f.attack, p.attack, 0.03f);
        add (f.decay, p.decay, 0.25f);
        add (f.tonal, p.tonal, 0.2f);
        add (f.bright, p.bright, 0.2f);
        add (f.low, p.low, 0.2f);
        add (f.steady, p.steady, 0.2f);
        add ((float) f.hits, p.hits, 1.0f);
        return n > 0 ? sum / (float) n : 1.0f;
    }

    // 0..1: half from the words in the names (1 in the file's own name, 0.7 in a folder's), half from the features
    inline float wordsOf (const Candidate& c, const Category& cat)
    {
        if (anyWord (c.name, cat.keywords)) return 1.0f;
        return anyWord (c.folders, cat.keywords) ? 0.7f : 0.0f;
    }

    // does a UCS CatID (lower case) start with one of the category's CatID prefixes?
    inline bool ucsHit (const Candidate& c, const Category& cat)
    {
        if (! c.ucs || cat.ucs == nullptr) return false;
        std::string w;
        for (const char* p = cat.ucs;; ++p)
        {
            if (*p == ',' || *p == 0)
            {
                while (! w.empty() && w.back() == ' ') w.pop_back();
                if (w.size() >= 3 && c.catId.compare (0, w.size(), w) == 0) return true;
                w.clear();
                if (*p == 0) break;
            }
            else if (! (w.empty() && *p == ' ')) w += (*p >= 'A' && *p <= 'Z') ? (char) (*p - 'A' + 'a') : *p;
        }
        return false;
    }

    // a CatID that says little (a design sound, a miscellany, general foley): the words of the FXName may still place it
    inline bool genericUcs (const Candidate& c)
    {
        const auto& id = c.catId;
        return id.compare (0, 4, "dsgn") == 0 || id.compare (0, 4, "foly") == 0 || (id.size() >= 4 && id.compare (id.size() - 4, 4, "misc") == 0);
    }

    // UCS names first: a file named in the UCS style is placed by its CatID (0.7 to 1.0, the features only order them),
    // and a UCS file with another CatID stays out unless its CatID is generic (DSGN, MISC, FOLY) and the words of its
    // FXName fit. Any other file is judged as before: half from the words in its names, half from the features.
    inline float score (const Candidate& c, const Category& cat)
    {
        const float p = std::max (profileFit (c.f, cat.profile), c.hasTake ? profileFit (c.take, cat.profile) : 0.0f);
        float s;
        if (c.ucs)
        {
            if (ucsHit (c, cat)) s = 0.7f + 0.3f * p;
            else s = genericUcs (c) ? 0.5f * wordsOf (c, cat) + 0.1f * p : 0.1f * p;
        }
        else s = 0.5f * wordsOf (c, cat) + 0.5f * p;
        if (anyWord (c.name, cat.avoid) || anyWord (c.folders, cat.avoid)) s *= 0.2f;
        return s;
    }

    struct Pick { int cand; int slot; float score; };

    inline float jitterOf (uint32_t seed, int cand, int target)
    {
        uint64_t z = (uint64_t) seed * 0x9E3779B97F4A7C15ull + (uint64_t) cand * 0xBF58476D1CE4E5B9ull + (uint64_t) target * 0x94D049BB133111EBull;
        z ^= z >> 30; z *= 0xBF58476D1CE4E5B9ull; z ^= z >> 27; z *= 0x94D049BB133111EBull; z ^= z >> 31;
        return (float) (z >> 40) / 16777216.0f;   // 0..1
    }

    // freeSlot[s] says slot s may be filled (a sound the user loaded by hand is not). Seed 0: the best fits;
    // another seed shuffles among the near-best. minScore keeps out files that do not belong anywhere.
    inline std::vector<Pick> assign (const std::vector<Candidate>& cands, const std::vector<Target>& targets,
                                     const std::vector<bool>& freeSlot, uint32_t seed, float minScore = 0.4f,
                                     const std::vector<bool>* avoid = nullptr)
    {
        struct Opt { float key, score; int cand, target; };
        std::vector<Opt> opts;
        std::vector<float> sc (targets.size());
        for (int c = 0; c < (int) cands.size(); ++c)
        {
            float best = 0.0f, second = 0.0f;
            for (int t = 0; t < (int) targets.size(); ++t)
            {
                sc[(size_t) t] = score (cands[(size_t) c], targets[(size_t) t].cat);
                if (sc[(size_t) t] > best) { second = best; best = sc[(size_t) t]; }
                else second = std::max (second, sc[(size_t) t]);
            }
            for (int t = 0; t < (int) targets.size(); ++t)
            {
                const float s = sc[(size_t) t];
                if (s < minScore) continue;
                // no word of the names backs it: the sound has to look like
                // this kind and clearly more than any other, or it stays out
                if (wordsOf (cands[(size_t) c], targets[(size_t) t].cat) == 0.0f && ! ucsHit (cands[(size_t) c], targets[(size_t) t].cat) && (s < minScore + 0.06f || s < best || s - second < 0.15f)) continue;
                // a UCS CatID match wins a tie against a lookalike that is only judged by its words and sound
                opts.push_back ({ s + (ucsHit (cands[(size_t) c], targets[(size_t) t].cat) ? 0.02f : 0.0f) + (seed == 0 ? 0.0f : 0.25f * (jitterOf (seed, c, t) - 0.5f) * 2.0f)
                                 - (avoid != nullptr && (size_t) c < avoid->size() && (*avoid)[(size_t) c] ? 2.0f : 0.0f), s, c, t });   // (a file picked before comes last: it is only used again when nothing new fits)
            }
        }
        std::stable_sort (opts.begin(), opts.end(), [] (const Opt& a, const Opt& b) { return a.key > b.key; });

        std::vector<bool> used (cands.size(), false);
        std::vector<int> fill (targets.size(), 0);
        std::vector<Pick> out;
        for (const auto& o : opts)
        {
            if (used[(size_t) o.cand]) continue;
            const auto& tg = targets[(size_t) o.target];
            int slot = -1;
            for (int k = fill[(size_t) o.target]; k < tg.count; ++k)
            {
                const int s = tg.first + k;
                fill[(size_t) o.target] = k + 1;
                if ((size_t) s < freeSlot.size() && freeSlot[(size_t) s]) { slot = s; break; }
            }
            if (slot < 0) continue;
            used[(size_t) o.cand] = true;
            out.push_back ({ o.cand, slot, o.score });
        }
        std::sort (out.begin(), out.end(), [] (const Pick& a, const Pick& b) { return a.slot < b.slot; });
        return out;
    }

    // "17 of 24 slots filled from 312 files. Nothing for: Horns, Beds: fire."
    inline std::string summary (const std::vector<Pick>& picks, const std::vector<Target>& targets,
                                const std::vector<bool>& freeSlot, int numFiles)
    {
        int open = 0;
        std::string missing;
        for (const auto& t : targets)
        {
            int free = 0, got = 0;
            for (int k = 0; k < t.count; ++k)
            {
                const int s = t.first + k;
                if ((size_t) s < freeSlot.size() && freeSlot[(size_t) s]) ++free;
            }
            for (const auto& p : picks) if (p.slot >= t.first && p.slot < t.first + t.count) ++got;
            open += free;
            if (free > 0 && got == 0) missing += (missing.empty() ? "" : ", ") + std::string (t.cat.name);
        }
        std::string s = std::to_string (picks.size()) + " of " + std::to_string (open) + " slots filled from " + std::to_string (numFiles) + " files.";
        if (! missing.empty()) s += " Nothing for: " + missing + ".";
        return s;
    }
}
