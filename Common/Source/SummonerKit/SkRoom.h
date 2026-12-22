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
//       matWest matEast matNorth matSouth matFloor matCeiling occupancy openness distScale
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

// GAME CHARACTER (opt-in, 2026-12-22). Measured absorption leaves the hard materials within a decibel or so of each other; a game wants to hear what a wall is made of.
// A second table says how each material SOUNDS, and `character` (0 = the measured figures, 1 = this table) blends the two in what a bounce keeps.
//                                                      125     250     500     1k      2k      4k      8k
inline float materialAlphaGame (int i, int b)
{
    static const float t[kNumMaterials][kAlphaBands] = {
        { 0.050f, 0.050f, 0.055f, 0.065f, 0.080f, 0.100f, 0.130f },   // Stone: solid, a few seconds, a little dark at the top
        { 0.120f, 0.100f, 0.120f, 0.220f, 0.380f, 0.500f, 0.580f },   // Wood: warm
        { 0.140f, 0.130f, 0.130f, 0.140f, 0.180f, 0.240f, 0.300f },   // Plaster: the plain room
        { 0.200f, 0.400f, 0.650f, 0.820f, 0.900f, 0.940f, 0.950f },   // Tapestry: soft and dead
        { 0.500f, 0.350f, 0.200f, 0.110f, 0.065f, 0.048f, 0.045f },   // Glass: thin and bright
        { 0.040f, 0.040f, 0.045f, 0.050f, 0.055f, 0.065f, 0.085f },   // Flagstone: hard, a brighter slap than stone
        { 0.025f, 0.028f, 0.032f, 0.040f, 0.052f, 0.072f, 0.100f },   // Vaulted stone: the longest and deepest
        { 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f, 1.000f },   // Open air
        { 0.080f, 0.200f, 0.450f, 0.720f, 0.860f, 0.920f, 0.940f },   // Carpet: keeps the lows, kills the top
        { 0.120f, 0.085f, 0.055f, 0.035f, 0.026f, 0.026f, 0.030f },   // Metal: rings bright
        { 0.180f, 0.280f, 0.450f, 0.620f, 0.760f, 0.860f, 0.900f },   // Earth: muffled
        { 0.070f, 0.055f, 0.045f, 0.040f, 0.048f, 0.065f, 0.095f },   // Water: wet and clear
    };
    return t[std::clamp (i, 0, (int) kNumMaterials - 1)][std::clamp (b, 0, kAlphaBands - 1)];
}
inline float materialAlpha7 (int i, int b, float character)
{
    const float real = materialAlpha7 (i, b);
    if (character <= 0.0f) return real;
    const float c = std::min (character, 1.0f), a = 1.0f - real, g = 1.0f - materialAlphaGame (i, b);
    if (a <= 0.0f || g <= 0.0f) return (1.0f - c) * real + c * materialAlphaGame (i, b);
    return 1.0f - std::pow (a, 1.0f - c) * std::pow (g, c);
}
inline float materialAlpha (int i, int band, float character)
{
    if (character <= 0.0f) return materialAlpha (i, band);
    auto a = [i, character] (int b) { return materialAlpha7 (i, b, character); };
    switch (std::clamp (band, 0, 2)) { case 0: return 0.5f * (a (0) + a (1)); case 1: return (a (2) + a (3) + a (4)) / 3.0f; default: return 0.5f * (a (5) + a (6)); }
}

// Masonry's PHYSICAL surface for a material: the pressure reflectance sqrt (1 - alpha) averaged over 500 Hz to 2 kHz, a one-pole low-pass that
// matches how much the 4 and 8 kHz reflection falls short of it, and a one-pole high-pass for what 125 and 250 Hz lose. One source of truth with Hollow.
struct PhysSurface { float reflectance, cutoffHz, hpHz; };
inline PhysSurface physicalSurface (int i, float character = 0.0f)
{
    float a[kAlphaBands]; for (int b = 0; b < kAlphaBands; ++b) a[b] = materialAlpha7 (i, b, character);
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

//==============================================================================
// Two shelves in one step, for a reflection that has to follow the absorption table per octave (Masonry 1.23.0; the pair of one-pole filters
// physicalSurface() gives was up to 11 dB out in the bass after four bounces):
//     y = c[0] x + c[1] LP300 (x) + c[2] (x - LP2500 (x))
// fitShelves finds c for a target magnitude per band of kAlphaHz (weighted least squares on the relative error; the phase is the filter's own).
// One bounce off any material lands within about 0.3 dB, four within about 2 dB.
constexpr float kShelfLoHz = 300.0f, kShelfHiHz = 2500.0f;
inline float onePole (float hz, double sr) { return (float) (1.0 - std::exp (-2.0 * 3.14159265358979323846 * hz / sr)); }
inline void fitShelves (const float* target, double sr, float* c)
{
    double L[kAlphaBands][2], H[kAlphaBands][2], phr[kAlphaBands], phi[kAlphaBands];
    int nb = 0;
    const double al = onePole (kShelfLoHz, sr), ah = onePole (kShelfHiHz, sr);
    for (int b = 0; b < kAlphaBands; ++b)
    {
        if (kAlphaHz[b] > 0.42 * sr) break;
        const double w = 2.0 * 3.14159265358979323846 * kAlphaHz[b] / sr, zr = std::cos (w), zi = -std::sin (w);
        auto lp = [zr, zi] (double a, double* o) { const double dr = 1.0 - (1.0 - a) * zr, di = -(1.0 - a) * zi, m = dr * dr + di * di; o[0] = a * dr / m; o[1] = -a * di / m; };
        lp (al, L[nb]);
        double h[2]; lp (ah, h); H[nb][0] = 1.0 - h[0]; H[nb][1] = -h[1];
        phr[nb] = 1.0; phi[nb] = 0.0; ++nb;
    }
    double x[3] = { 1.0, 0.0, 0.0 };
    for (int it = 0; it < 8; ++it)
    {
        double A[3][4] = {};
        for (int b = 0; b < nb; ++b)
        {
            const double t = std::max (1.0e-4, (double) target[b]), q = 1.0 / (t * t);
            const double m[3][2] = { { 1.0, 0.0 }, { L[b][0], L[b][1] }, { H[b][0], H[b][1] } };
            for (int i = 0; i < 3; ++i)
            {
                for (int j = 0; j < 3; ++j) A[i][j] += q * (m[i][0] * m[j][0] + m[i][1] * m[j][1]);
                A[i][3] += q * t * (m[i][0] * phr[b] + m[i][1] * phi[b]);
            }
        }
        for (int i = 0; i < 3; ++i)   // Gauss with pivoting
        {
            int pv = i;
            for (int k = i + 1; k < 3; ++k) if (std::abs (A[k][i]) > std::abs (A[pv][i])) pv = k;
            for (int j = 0; j < 4; ++j) std::swap (A[i][j], A[pv][j]);
            if (std::abs (A[i][i]) < 1.0e-12) { c[0] = target[3]; c[1] = c[2] = 0.0f; return; }
            for (int k = 0; k < 3; ++k)
                if (k != i) { const double f = A[k][i] / A[i][i]; for (int j = i; j < 4; ++j) A[k][j] -= f * A[i][j]; }
        }
        for (int i = 0; i < 3; ++i) x[i] = A[i][3] / A[i][i];
        for (int b = 0; b < nb; ++b)
        {
            const double re = x[0] + x[1] * L[b][0] + x[2] * H[b][0], im = x[1] * L[b][1] + x[2] * H[b][1], m = std::sqrt (re * re + im * im);
            if (m > 1.0e-9) { phr[b] = re / m; phi[b] = im / m; }
        }
    }
    for (int i = 0; i < 3; ++i) c[i] = (float) x[i];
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
    float distScale = 1.0f;                        // 0.25..4: Masonry's Distance, the source's offset from the listener (2026-12-22)
};

// Where the source really is once Distance has moved it (nominal metres, before sizeScale), inside the room as Masonry keeps it.
inline void effectiveSource (const RoomData& r, float& x, float& y, float& z)
{
    if (r.distScale == 1.0f) { x = r.srcX; y = r.srcY; z = r.srcZ; return; }
    const float e = 0.05f / std::max (0.25f, r.sizeScale);
    x = std::clamp (r.lisX + (r.srcX - r.lisX) * r.distScale, e, r.w - e);
    y = std::clamp (r.lisY + (r.srcY - r.lisY) * r.distScale, e, r.d - e);
    z = std::clamp (r.lisZ + (r.srcZ - r.lisZ) * r.distScale, e, r.h - e);
}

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
    r.distScale = fin (r.distScale, 1.f, 0.25f, 4.f);
}

// The energy of the early reflections Masonry plays for this room, against the direct sound (1 = as loud as the dry sound): every image up to
// four bounces, by distance and by what the surfaces keep at 500 Hz to 2 kHz. Hollow's After Masonry uses it.
inline float earlyEnergy (const RoomData& in)
{
    RoomData r = in; clamp (r);
    float sx, sy, sz; effectiveSource (r, sx, sy, sz);
    const float S = r.sizeScale, src[3] = { sx * S, sy * S, sz * S }, lis[3] = { r.lisX * S, r.lisY * S, r.lisZ * S }, L[3] = { r.w * S, r.d * S, r.h * S };
    float keep[6];
    for (int i = 0; i < 6; ++i) keep[i] = 1.0f - materialAlpha (r.material[i], BandMid);
    const float d2 = std::max (0.09f, (src[0] - lis[0]) * (src[0] - lis[0]) + (src[1] - lis[1]) * (src[1] - lis[1]) + (src[2] - lis[2]) * (src[2] - lis[2]));
    float ax[3][9], g[3][9];   // per axis, image -4..4: the squared offset and the surfaces' share
    for (int a = 0; a < 3; ++a)
        for (int n = -4; n <= 4; ++n)
        {
            const float x = (n % 2 == 0 ? (float) n * L[a] + src[a] : (float) (n + 1) * L[a] - src[a]) - lis[a];
            const int an = std::abs (n), big = (an + 1) / 2, small = an / 2;
            ax[a][n + 4] = x * x;
            g[a][n + 4] = std::pow (keep[2 * a], (float) (n > 0 ? small : big)) * std::pow (keep[2 * a + 1], (float) (n > 0 ? big : small));
        }
    float e = 0.0f;
    for (int i = -4; i <= 4; ++i)
        for (int j = -4; j <= 4; ++j)
            for (int k = -4; k <= 4; ++k)
            {
                const int o = std::abs (i) + std::abs (j) + std::abs (k);
                if (o >= 1 && o <= 4)
                    e += std::min (1.0f, d2 / std::max (1.0e-4f, ax[0][i + 4] + ax[1][j + 4] + ax[2][k + 4])) * g[0][i + 4] * g[1][j + 4] * g[2][k + 4];
            }
    return e;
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
    if (r.distScale != 1.0f) os << "distScale=" << r.distScale << "\n";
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
            else if (key == "distScale") detail::setF (q.distScale, val);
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
