#pragma once

// SkRoom.h - the shared "room" description used by Masonry (early reflections)
// and Hollow (late tail), plus a small text file format for it.
// Plain C++17, header-only, no JUCE. Nothing here throws or allocates on the
// audio thread (toText/fromText allocate strings: call them off the audio thread).
//
// PLAN-VIEW AXES (metres), same as Masonry:
//   x : West -> East (x = 0 West wall), y : North -> South (y = 0 North wall),
//   z : floor -> ceiling. The listener faces North (-y).
// Material slots: 0 West, 1 East, 2 North, 3 South, 4 Floor, 5 Ceiling.
//
// FILE FORMAT (UTF-8 text, one `key=value` per line):
//   AudioSummonerRoom 1          <- first line (a UTF-8 BOM / leading blank lines are tolerated)
//   width=12                     <- floats use '.' as decimal point, any locale
//   ...
//   matWest=Plaster              <- materials are stored BY NAME (case-insensitive on read)
// Keys: width depth height srcX srcY srcZ lisX lisY lisZ sizeScale seed
//       matWest matEast matNorth matSouth matFloor matCeiling occupancy openness
// Unknown keys, blank lines and lines starting with '#' are ignored; a key
// whose value does not parse (or names an unknown material) keeps its value;
// every value is clamped to its legal range.

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <locale>
#include <sstream>
#include <string>

namespace sk::room
{

enum Material { MatStone = 0, MatWood, MatPlaster, MatTapestry, MatGlass, MatFlagstone,
                MatVaultedStone, MatOpenAir, MatCarpet, MatMetal, MatEarth, MatWater, kNumMaterials };

enum Surface { West = 0, East = 1, North = 2, South = 3, Floor = 4, Ceiling = 5 };
enum Band { BandLow = 0, BandMid = 1, BandHigh = 2 };   // ~250 Hz, ~1 kHz, ~4 kHz

constexpr int kAlphaBands = 7;   // 125, 250, 500, 1k, 2k, 4k, 8k Hz
inline constexpr float kAlphaHz[kAlphaBands] = { 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f };

struct MaterialInfo
{
    const char* name;
    float reflectance;  // broadband pressure reflectance of Masonry's CLASSIC surfaces (0..1)
    float cutoffHz;     // Masonry's CLASSIC per-bounce low-pass cutoff
    float alpha[3];     // the absorption at ~250 Hz, ~1 kHz, ~4 kHz (kept for reference; the engines use alpha7)
    float alpha7[kAlphaBands];   // absorption coefficient per octave band: THE table both engines and Atlas use (2026-11-19)
};

// Order, names, reflectance and cutoff are identical to Masonry's table.
// (Hollow 1.7: Wood, Plaster and Water absorb more, mostly in the highs, so they stop ringing like metal; Masonry does not use the alphas.)
// Never reorder: append new materials at the end (files store names anyway).
inline const MaterialInfo& material (int i)
{
    static const MaterialInfo t[kNumMaterials] = {
        //  name            refl    cutoff     a250   a1k    a4k     alpha7 (125 .. 8k)
        { "Stone",          0.92f,  9000.f, { 0.02f, 0.03f, 0.05f }, { 0.02f, 0.02f, 0.03f, 0.03f, 0.04f, 0.05f, 0.07f } },  // dressed stone / brick
        { "Wood",           0.82f,  5000.f, { 0.25f, 0.18f, 0.20f }, { 0.28f, 0.25f, 0.20f, 0.18f, 0.17f, 0.20f, 0.22f } },  // panelling on battens
        { "Plaster",        0.88f,  7000.f, { 0.12f, 0.12f, 0.18f }, { 0.13f, 0.12f, 0.10f, 0.12f, 0.15f, 0.18f, 0.20f } },  // plaster on masonry / lath
        { "Tapestry",       0.45f,  1600.f, { 0.30f, 0.55f, 0.65f }, { 0.14f, 0.30f, 0.45f, 0.55f, 0.60f, 0.65f, 0.65f } },  // heavy hanging cloth
        { "Glass",          0.92f, 12000.f, { 0.25f, 0.12f, 0.04f }, { 0.35f, 0.25f, 0.18f, 0.12f, 0.07f, 0.04f, 0.03f } },  // window glass (panel resonance at low)
        { "Flagstone",      0.90f,  8000.f, { 0.02f, 0.03f, 0.04f }, { 0.01f, 0.02f, 0.02f, 0.03f, 0.03f, 0.04f, 0.05f } },  // stone floor
        { "Vaulted stone",  0.95f,  6500.f, { 0.015f,0.02f, 0.04f }, { 0.01f, 0.015f, 0.015f, 0.02f, 0.03f, 0.04f, 0.06f } },  // smooth sealed masonry vault
        { "Open air",       0.00f, 20000.f, { 1.00f, 1.00f, 1.00f }, { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f } },  // opening: nothing comes back
        { "Carpet",         0.35f,  1400.f, { 0.15f, 0.45f, 0.65f }, { 0.05f, 0.15f, 0.30f, 0.45f, 0.55f, 0.65f, 0.70f } },  // thick carpet on underlay
        { "Metal",          0.97f, 16000.f, { 0.03f, 0.02f, 0.03f }, { 0.04f, 0.03f, 0.03f, 0.02f, 0.03f, 0.03f, 0.04f } },  // sheet / plate metal
        { "Earth",          0.60f,  2500.f, { 0.15f, 0.35f, 0.55f }, { 0.10f, 0.15f, 0.25f, 0.35f, 0.45f, 0.55f, 0.60f } },  // packed soil
        { "Water",          0.95f, 11000.f, { 0.05f, 0.07f, 0.12f }, { 0.02f, 0.05f, 0.06f, 0.07f, 0.09f, 0.12f, 0.15f } },  // still water surface
    };
    return t[std::clamp (i, 0, (int) kNumMaterials - 1)];
}

inline int         numMaterials()                    { return kNumMaterials; }
inline const char* materialName (int i)              { return material (i).name; }
inline float       materialReflectance (int i)       { return material (i).reflectance; }
inline float       materialCutoffHz (int i)          { return material (i).cutoffHz; }
inline float       materialAlpha7 (int i, int b)     { return material (i).alpha7[std::clamp (b, 0, kAlphaBands - 1)]; }
// Hollow's three decay bands from the seven: low (below ~350 Hz: 125 and 250), mid (350 Hz to ~2.8 kHz: 500, 1k, 2k), high (above: 4k and 8k)
inline float       materialAlpha (int i, int band)
{
    const auto& a = material (i).alpha7;
    switch (std::clamp (band, 0, 2)) { case 0: return 0.5f * (a[0] + a[1]); case 1: return (a[2] + a[3] + a[4]) / 3.0f; default: return 0.5f * (a[5] + a[6]); }
}

// Masonry's PHYSICAL surface for a material: the pressure reflectance sqrt (1 - alpha) averaged over 500 Hz to 2 kHz, a one-pole low-pass that
// matches how much the 4 and 8 kHz reflection falls short of it, and a one-pole high-pass for what 125 and 250 Hz lose. One source of truth with Hollow.
struct PhysSurface { float reflectance, cutoffHz, hpHz; };
inline PhysSurface physicalSurface (int i)
{
    const auto& a = material (i).alpha7;
    auto r = [] (float al) { return std::sqrt (std::max (0.0f, 1.0f - al)); };
    const float mid = (r (a[2]) + r (a[3]) + r (a[4])) / 3.0f;
    const float hi = 0.5f * (r (a[5]) + r (a[6])), lo = 0.5f * (r (a[0]) + r (a[1]));
    PhysSurface s { mid, 20000.0f, 0.0f };
    if (mid > 1.0e-4f)
    {
        const float hr = std::clamp (hi / mid, 0.02f, 1.0f), lr = std::clamp (lo / mid, 0.02f, 1.0f);
        if (hr < 0.985f) s.cutoffHz = std::clamp (5000.0f / std::sqrt (1.0f / (hr * hr) - 1.0f), 700.0f, 20000.0f);
        if (lr < 0.985f) s.hpHz = std::clamp (180.0f * std::sqrt (1.0f / (lr * lr) - 1.0f), 0.0f, 400.0f);
    }
    return s;
}

namespace detail
{
    inline std::string lower (std::string s)
    {
        for (auto& ch : s) ch = (char) std::tolower ((unsigned char) ch);
        return s;
    }
    inline std::string trim (const std::string& s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace ((unsigned char) s[a])) ++a;
        while (b > a && std::isspace ((unsigned char) s[b - 1])) --b;
        return s.substr (a, b - a);
    }
    // whole-token, locale-independent, finite numbers only
    inline bool parseDouble (const std::string& s, double& out)
    {
        if (s.empty() || s.size() > 64) return false;
        std::istringstream is (s);
        is.imbue (std::locale::classic());
        double v = 0.0;
        is >> v;
        if (is.fail()) return false;
        is >> std::ws;
        if (! is.eof() || ! std::isfinite (v)) return false;
        out = v;
        return true;
    }
    inline void setF (float& f, const std::string& s)
    {
        double v;
        if (parseDouble (s, v)) f = (float) std::clamp (v, -1.0e9, 1.0e9);
    }
    inline float fin (float v, float def, float lo, float hi)
    {
        if (! std::isfinite (v)) v = def;
        return std::clamp (v, lo, hi);
    }
}

// -1 if unknown. Case-insensitive, surrounding spaces ignored.
inline int materialIndex (const std::string& name)
{
    const std::string n = detail::lower (detail::trim (name));
    for (int i = 0; i < kNumMaterials; ++i)
        if (n == detail::lower (materialName (i))) return i;
    return -1;
}

//==============================================================================
struct RoomData
{
    float w = 12.0f, d = 9.0f, h = 4.0f;          // m: 2..60 (x, W-E), 2..60 (y, N-S), 2..30 (z)
    float srcX = 6.0f, srcY = 3.0f, srcZ = 1.6f,   // m, inside [0, w] x [0, d] x [0, h] (nominal, before sizeScale)
          lisX = 6.0f, lisY = 6.0f, lisZ = 1.6f;
    float sizeScale = 1.0f;                        // 0.25..4: scales the whole scene
    int   seed = 1;                                // any int
    int   material[6] = { MatPlaster, MatPlaster, MatPlaster, MatPlaster, MatFlagstone, MatWood }; // W E N S Floor Ceiling
    float occupancy = 0.0f;                        // 0..1 people / furniture
    float openness  = 0.0f;                        // 0..1 doors / windows open
};

inline void clamp (RoomData& r)
{
    using detail::fin;
    const RoomData def;
    r.w = fin (r.w, def.w, 2.f, 60.f);
    r.d = fin (r.d, def.d, 2.f, 60.f);
    r.h = fin (r.h, def.h, 2.f, 30.f);
    r.srcX = fin (r.srcX, r.w * 0.5f, 0.f, r.w); r.srcY = fin (r.srcY, r.d * 0.33f, 0.f, r.d); r.srcZ = fin (r.srcZ, std::min (1.6f, r.h), 0.f, r.h);
    r.lisX = fin (r.lisX, r.w * 0.5f, 0.f, r.w); r.lisY = fin (r.lisY, r.d * 0.66f, 0.f, r.d); r.lisZ = fin (r.lisZ, std::min (1.6f, r.h), 0.f, r.h);
    r.sizeScale = fin (r.sizeScale, 1.f, 0.25f, 4.f);
    for (int& m : r.material) m = std::clamp (m, 0, (int) kNumMaterials - 1);
    r.occupancy = fin (r.occupancy, 0.f, 0.f, 1.f);
    r.openness  = fin (r.openness, 0.f, 0.f, 1.f);
}

inline const char* surfaceKey (int s)
{
    static const char* k[6] = { "matWest", "matEast", "matNorth", "matSouth", "matFloor", "matCeiling" };
    return k[std::clamp (s, 0, 5)];
}

// Values are clamped before writing; floats are written with 9 significant
// digits so a write/read round trip is bit-exact.
inline std::string toText (const RoomData& in)
{
    RoomData r = in;
    clamp (r);
    std::ostringstream os;
    os.imbue (std::locale::classic());
    os.precision (9);
    os << "AudioSummonerRoom 1\n";
    os << "width=" << r.w << "\n" << "depth=" << r.d << "\n" << "height=" << r.h << "\n";
    os << "srcX=" << r.srcX << "\n" << "srcY=" << r.srcY << "\n" << "srcZ=" << r.srcZ << "\n";
    os << "lisX=" << r.lisX << "\n" << "lisY=" << r.lisY << "\n" << "lisZ=" << r.lisZ << "\n";
    os << "sizeScale=" << r.sizeScale << "\n";
    os << "seed=" << r.seed << "\n";
    for (int s = 0; s < 6; ++s) os << surfaceKey (s) << "=" << materialName (r.material[s]) << "\n";
    os << "occupancy=" << r.occupancy << "\n";
    os << "openness=" << r.openness << "\n";
    return os.str();
}

// Returns false (and leaves `r` untouched) if the header line is missing or
// malformed. Otherwise starts from `r` as passed in (pass a default RoomData{}
// to get defaults for missing keys), applies every recognised key, clamps,
// writes `r` and returns true. Never throws.
inline bool fromText (const std::string& text, RoomData& r)
{
    try
    {
        if (text.size() > (1u << 20)) return false;   // 1 MB: not a room file
        size_t pos = 0;
        if (text.compare (0, 3, "\xEF\xBB\xBF") == 0) pos = 3;

        auto nextLine = [&] (std::string& line) -> bool
        {
            if (pos >= text.size()) return false;
            size_t e = text.find ('\n', pos);
            if (e == std::string::npos) e = text.size();
            line = text.substr (pos, e - pos);
            pos = e + 1;
            if (! line.empty() && line.back() == '\r') line.pop_back();
            return true;
        };

        std::string line;
        bool header = false;
        while (nextLine (line))
        {
            const std::string t = detail::trim (line);
            if (t.empty()) continue;
            // "AudioSummonerRoom <version>", version an integer >= 1
            const std::string tag = "AudioSummonerRoom";
            if (t.compare (0, tag.size(), tag) != 0) return false;
            double ver = 0;
            if (! detail::parseDouble (detail::trim (t.substr (tag.size())), ver) || ver < 1.0 || ver != std::floor (ver))
                return false;
            header = true;
            break;
        }
        if (! header) return false;

        RoomData q = r;
        while (nextLine (line))
        {
            const std::string t = detail::trim (line);
            if (t.empty() || t[0] == '#') continue;
            const size_t eq = t.find ('=');
            if (eq == std::string::npos) continue;
            const std::string key = detail::trim (t.substr (0, eq));
            const std::string val = detail::trim (t.substr (eq + 1));

            if      (key == "width")     detail::setF (q.w, val);
            else if (key == "depth")     detail::setF (q.d, val);
            else if (key == "height")    detail::setF (q.h, val);
            else if (key == "srcX")      detail::setF (q.srcX, val);
            else if (key == "srcY")      detail::setF (q.srcY, val);
            else if (key == "srcZ")      detail::setF (q.srcZ, val);
            else if (key == "lisX")      detail::setF (q.lisX, val);
            else if (key == "lisY")      detail::setF (q.lisY, val);
            else if (key == "lisZ")      detail::setF (q.lisZ, val);
            else if (key == "sizeScale") detail::setF (q.sizeScale, val);
            else if (key == "occupancy") detail::setF (q.occupancy, val);
            else if (key == "openness")  detail::setF (q.openness, val);
            else if (key == "seed")
            {
                double v;
                if (detail::parseDouble (val, v))
                    q.seed = (int) std::clamp (std::round (v), (double) INT_MIN, (double) INT_MAX);
            }
            else
            {
                for (int s = 0; s < 6; ++s)
                    if (key == surfaceKey (s))
                    {
                        const int m = materialIndex (val);
                        if (m >= 0) q.material[s] = m;
                    }
            }
        }
        clamp (q);
        r = q;
        return true;
    }
    catch (...)
    {
        return false;  // e.g. std::bad_alloc on absurd input
    }
}

} // namespace sk::room
