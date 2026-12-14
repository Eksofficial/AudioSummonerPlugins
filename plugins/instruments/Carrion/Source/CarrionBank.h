#pragma once

// Carrion: the bodies, their kinds or surfaces and actions, the pad bank (16 pads of up to 4 layers), the factory
// pads, and the bank as text (saved with the session and as a .carrion file). The text is written and read with
// integer arithmetic only, so it does not depend on the computer's locale (no decimal commas).

#include <cstdio>
#include <cstring>
#include <string>
#include "CarrionCore.h"

namespace crn
{
    enum Body { bWings = 0, bClaws, bScales, bChitin, bBone, bFlesh, kNumBodies };
    constexpr int kLayers = 4, kPads = 16, kMaxKinds = 5, kMaxActions = 6;

    struct BodyInfo
    {
        const char* name; const char* kindLabel; int nKinds; const char* kinds[kMaxKinds];
        int nActions; const char* actions[kMaxActions]; unsigned loops; int release[kMaxActions];
        float size, effort, weight, wet;   // defaults
        const char* how;
    };

    inline const BodyInfo& bodyInfo (int b)
    {
        static const BodyInfo B[kNumBodies] = {
            { "Wings", "Kind", 5, { "Dragon", "Bat", "Great feather", "Crow", "Moth" },
              6, { "Flap", "Takeoff", "Hover", "Glide", "Land", "Fly-by" }, (1u << 2) | (1u << 3), { -1, -1, 4, 4, -1, -1 },
              0.6f, 0.6f, 0.5f, 0.0f,
              "The wing's motion is solved: the push it gives the air is the low whump, the flow past each strip of the wing sets its edge noise and whistles, a membrane is a stretched skin whose snap at each turn comes out of its tension, and feathers flutter and rub once the air is fast enough. The stroke rate follows the size: a dragon beats about once or twice a second, a crow four to six times." },
            { "Claws", "Surface", 5, { "Stone", "Wood", "Bone", "Metal", "Earth" },
              4, { "Step", "Scrape", "Scramble", "Slash" }, (1u << 2), { -1, -1, -1, -1, -1, -1 },
              0.5f, 0.5f, 0.5f, 0.0f,
              "A keratin claw strikes the surface's resonances, bending back as the surface gives, so faster and heavier claws come out brighter and louder. A scrape is the claw's tip riding the surface's grain under the paw's weight: it bounces over grit, catches on wood, squeals on metal and tears grains loose. A footpad lands soft and heavy; a slash pushes air, then the claws rake." },
            { "Scales", "Surface", 4, { "Stone", "Sand", "Leaves", "Water edge" },
              3, { "Slither", "Coil", "Strike" }, (1u << 0), { -1, -1, -1, -1, -1, -1 },
              0.55f, 0.45f, 0.5f, 0.0f,
              "A scaled belly dragged over the ground: pebbles and clumps under it ride the scale edges and ring the scales, sand grains knock together, dry leaves buckle through, and at a water edge the belly traps bubbles and pushes the water. The body moves in a wave, so coils press down in turn; a coil rubs scale on scale, a strike whips the head through the air and snaps the jaws." },
            { "Chitin", "Surface", 5, { "Stone", "Wood", "Bone", "Metal", "Earth" },
              4, { "Skitter", "Click", "Leg stab", "Mandible" }, (1u << 0), { -1, -1, -1, -1, -1, -1 },
              0.45f, 0.55f, 0.4f, 0.0f,
              "A stiff, light shell on jointed legs: each leg tip strikes the surface and bends, and the hit runs up the leg into the shell; tips often slip a little after landing. A click beetle's peg creaks under load, lets go into the shell and the body hops. A stab drives a leg in (in earth it sinks and is dragged out); mandibles clack shut and grind." },
            { "Bone", "Kind", 3, { "Dry", "Ancient", "Fresh" },
              4, { "Crack", "Snap", "Joint creak", "Rattle" }, (1u << 3), { -1, -1, -1, -1, -1, -1 },
              0.5f, 0.6f, 0.5f, 0.0f,
              "A bone is a tube of fibers sharing a load: the weakest gives, its load moves to the rest and breaks run on in bursts, each a crack into the bone's resonances, which sink as the bone weakens. A snap goes all the way and the two halves ring on, higher. A joint creaks by stick and slip; loose bones on cords swing into each other. Fresh bone is wet and dull, ancient bone crumbles." },
            { "Flesh", "Kind", 3, { "Raw", "Rotten", "Slime" },
              4, { "Squelch", "Tear", "Gore drip", "Wet impact" }, 0u, { -1, -1, -1, -1, -1, -1 },
              0.5f, 0.55f, 0.5f, 0.6f,
              "Soft wet tissue with air and fluid in it: a squeezed air pocket forces its wet lips open, the flow sucks them shut again, and it splutters out. A tear pulls fiber bundles apart one after another, popping liquid bridges. Drops land and trap bubbles that ring as they settle; a heavy wet mass lands, bubbles out and throws droplets that fall again." },
        };
        return B[clampv (b, 0, kNumBodies - 1)];
    }
    inline bool isLoop (int body, int action) { return action >= 0 && action < kMaxActions && ((bodyInfo (body).loops >> action) & 1u) != 0; }

    // the controls of a layer (all 0..1 unless said)
    struct Layer
    {
        int body = bWings, kind = 0, action = 0, rel = -1, move = 0;
        bool on = true;
        float size = 0.6f, effort = 0.6f, weight = 0.5f, wet = 0.0f, dist = 0.2f, vary = 0.3f;
        float lvl = 0.8f;      // 0..1.5
        float pitch = 0.0f;    // semitones, -12..12
        float dly = 0.0f;      // ms, 0..2000
        float az = 0.0f;       // degrees, -180..180
        void defaults()
        {
            const auto& B = bodyInfo (body);
            size = B.size; effort = B.effort; weight = B.weight; wet = B.wet;
            kind = clampv (kind, 0, B.nKinds - 1); action = clampv (action, 0, B.nActions - 1);
            rel = isLoop (body, action) ? B.release[action] : -1;
        }
        bool loop() const { return isLoop (body, action); }
    };

    struct Pad
    {
        char name[41] {};
        int n = 0;
        Layer L[kLayers];
        void setName (const char* s) { std::snprintf (name, sizeof (name), "%s", s); }
        bool hasLoop() const { for (int i = 0; i < n; ++i) if (L[i].on && L[i].loop()) return true; return false; }
    };

    struct Bank { Pad pads[kPads]; };

    // ---------- factory pads ----------
    struct LayerSpec
    {
        int body, kind, action;
        float size, effort, weight, wet = 0.0f, dist = 0.2f, lvl = 0.8f, dly = 0.0f, az = 0.0f, pitch = 0.0f, vary = 0.3f;
        int move = 0, rel = -2;   // -2: the body's default release
    };

    inline Layer makeLayer (const LayerSpec& s)
    {
        Layer L; L.body = s.body; L.kind = s.kind; L.action = s.action; L.defaults();
        L.size = s.size; L.effort = s.effort; L.weight = s.weight; L.wet = s.wet; L.dist = s.dist; L.lvl = s.lvl; L.dly = s.dly;
        L.az = s.az; L.pitch = s.pitch; L.vary = s.vary; L.move = s.move;
        if (s.rel != -2) L.rel = s.rel;
        return L;
    }

    inline Bank factoryBank()
    {
        Bank b;
        auto pad = [&] (int i, const char* name, std::initializer_list<LayerSpec> layers)
        {
            Pad& p = b.pads[i]; p.setName (name); p.n = 0;
            for (const auto& s : layers) if (p.n < kLayers) p.L[p.n++] = makeLayer (s);
        };
        //                   body     kind  action  size   effort weight wet    dist   lvl    dly   az     pitch  vary  move rel
        pad (0,  "Dragon takeoff",   { { bWings, 0, 1, 0.92f, 0.85f, 0.85f, 0.0f, 0.25f, 0.79f },
                                       { bClaws, 0, 0, 0.95f, 0.75f, 0.95f, 0.0f, 0.25f, 0.58f } });
        pad (1,  "Dragon hover",     { { bWings,  0, 2,  0.92f, 0.65f, 0.85f, 0.0f, 0.3f,  0.95f } });
        pad (2,  "Dragon land",      { { bWings,  0, 4,  0.92f, 0.75f, 0.9f,  0.0f, 0.25f, 0.78f } });
        pad (3,  "Bat swarm flap",   { { bWings, 1, 2, 0.22f, 0.7f, 0.3f, 0.0f, 0.3f, 1.16f, 0.0f, -45.0f, 0.0f, 0.5f },
                                       { bWings, 1, 2, 0.28f, 0.6f, 0.3f, 0.0f, 0.35f, 1.08f, 40.0f, 10.0f, 1.0f, 0.5f },
                                       { bWings, 1, 2, 0.18f, 0.75f, 0.3f, 0.0f, 0.4f, 1.01f, 85.0f, 55.0f, -1.0f, 0.5f } });
        pad (4,  "Crow flies off",   { { bWings, 3, 1, 0.32f, 0.7f, 0.4f, 0.0f, 0.2f, 1.19f },
                                       { bClaws, 1, 0, 0.25f, 0.5f, 0.3f, 0.0f, 0.2f, 0.70f } });
        pad (5,  "Griffin fly-by",   { { bWings, 2, 5, 0.82f, 0.8f, 0.75f, 0.0f, 0.3f, 1.05f, 0.0f, 0.0f, 0.0f, 0.3f, 1 } });
        pad (6,  "Claws on stone",   { { bClaws,  0, 1,  0.6f,  0.65f, 0.55f, 0.0f, 0.15f, 0.85f },
                                       { bClaws,  0, 0,  0.6f,  0.6f,  0.6f,  0.0f, 0.15f, 0.60f } });
        pad (7,  "Ghoul scramble",   { { bClaws,  0, 2,  0.5f,  0.75f, 0.5f,  0.15f, 0.2f, 0.85f, 0.0f, -20.0f },
                                       { bClaws,  4, 2,  0.5f,  0.7f,  0.45f, 0.25f, 0.25f, 0.70f, 0.0f, 25.0f } });
        pad (8,  "Serpent slither",  { { bScales, 0, 0, 0.65f, 0.6f, 0.6f, 0.0f, 0.2f, 1.50f } });
        pad (9,  "Giant spider skitter", { { bChitin, 0, 0, 0.8f, 0.6f,  0.6f,  0.0f, 0.2f,  0.75f, 0.0f, -15.0f },
                                       { bChitin, 0, 0,  0.78f, 0.55f, 0.55f, 0.0f, 0.25f, 0.58f, 0.0f, 20.0f, 0.5f } });
        pad (10, "Bone snap",        { { bBone, 0, 1, 0.6f, 0.9f, 0.55f, 0.0f, 0.15f, 1.50f },
                                       { bBone, 0, 0, 0.45f, 0.6f, 0.4f, 0.0f, 0.15f, 1.50f, 12.0f } });
        pad (11, "Skeleton rises",   { { bBone, 0, 3, 0.5f, 0.7f, 0.5f, 0.0f, 0.25f, 1.50f },
                                       { bBone, 1, 2, 0.6f, 0.65f, 0.6f, 0.0f, 0.2f, 1.40f },
                                       { bBone, 1, 2, 0.45f, 0.7f, 0.5f, 0.0f, 0.25f, 1.10f, 700.0f, 40.0f } });
        pad (12, "Wet tear",         { { bFlesh, 0, 1, 0.6f, 0.75f, 0.55f, 0.7f, 0.15f, 1.00f },
                                       { bBone, 2, 0, 0.4f, 0.4f, 0.4f, 0.5f, 0.15f, 0.42f, 180.0f } });
        pad (13, "Gore drop",        { { bFlesh,  0, 3,  0.5f,  0.6f,  0.6f,  0.75f, 0.15f, 0.9f },
                                       { bFlesh,  0, 2,  0.45f, 0.5f,  0.5f,  0.8f, 0.15f,  0.7f, 260.0f } });
        pad (14, "Wyrm coil",        { { bScales, 0, 1,  0.95f, 0.6f,  0.95f, 0.0f, 0.25f, 0.95f },
                                       { bScales, 1, 1,  0.9f,  0.5f,  0.9f,  0.0f, 0.3f,  0.55f, 120.0f, 35.0f } });
        pad (15, "Moth at the lantern", { { bWings, 4, 2, 0.1f, 0.6f, 0.1f, 0.0f, 0.1f, 0.85f },
                                       { bChitin, 3, 1, 0.1f, 0.5f, 0.1f, 0.0f, 0.1f, 0.52f, 350.0f, 20.0f },
                                       { bChitin, 3, 1, 0.1f, 0.6f, 0.1f, 0.0f, 0.1f, 0.48f, 950.0f, -15.0f } });
        return b;
    }

    // ---------- the bank as text: "carrion1;" then one line per pad, closed by ';' ----------
    // pad: name|layers|layer|layer...   layer: 16 integers separated by ',' (values in thousandths)
    namespace text
    {
        inline void putInt (std::string& s, long long v)
        {
            char buf[24]; int n = 0; const bool neg = v < 0; unsigned long long u = neg ? (unsigned long long) (-(v + 1)) + 1u : (unsigned long long) v;
            do { buf[n++] = (char) ('0' + (int) (u % 10u)); u /= 10u; } while (u && n < 22);
            if (neg) s += '-';
            while (n > 0) s += buf[--n];
        }
        inline long long milli (double v) { return std::isfinite (v) ? (long long) std::llround (clampv (v, -1.0e9, 1.0e9) * 1000.0) : 0; }
        // parses an optional '-' and up to 15 digits; false if there are none or anything else follows
        inline bool getInt (const std::string& s, long long& out)
        {
            size_t i = 0; bool neg = false;
            while (i < s.size() && s[i] == ' ') ++i;
            if (i < s.size() && (s[i] == '-' || s[i] == '+')) { neg = s[i] == '-'; ++i; }
            long long v = 0; int digits = 0;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') { if (digits < 15) v = v * 10 + (s[i] - '0'); ++digits; ++i; }
            while (i < s.size() && s[i] == ' ') ++i;
            if (digits == 0 || i != s.size()) return false;
            out = neg ? -v : v; return true;
        }
        // keeps printable text and UTF-8, drops the separators and control characters, at most 40 bytes on a character boundary
        inline std::string cleanName (const std::string& in)
        {
            std::string o;
            for (unsigned char c : in)
            {
                if (c == '|' || c == ';' || c == ',') o += ' ';
                else if (c < 32 || c == 127) o += ' ';
                else o += (char) c;
            }
            if (o.size() > 40)
            {
                size_t cut = 40;
                while (cut > 0 && (((unsigned char) o[cut]) & 0xC0) == 0x80) --cut;   // never split a UTF-8 character
                o.resize (cut);
            }
            // a stray UTF-8 continuation at the end of a cut is gone; trim spaces
            while (! o.empty() && o.back() == ' ') o.pop_back();
            size_t a = 0; while (a < o.size() && o[a] == ' ') ++a;
            return o.substr (a);
        }
        inline void split (const std::string& s, char sep, std::vector<std::string>& out, size_t maxParts)
        {
            out.clear(); size_t a = 0;
            while (out.size() < maxParts)
            {
                const size_t e = s.find (sep, a);
                out.push_back (s.substr (a, e == std::string::npos ? std::string::npos : e - a));
                if (e == std::string::npos) break;
                a = e + 1;
            }
        }
    }

    constexpr int kLayerFields = 16;

    inline std::string bankToText (const Bank& b)
    {
        std::string s = "carrion1;";
        for (int i = 0; i < kPads; ++i)
        {
            const Pad& p = b.pads[i];
            s += text::cleanName (p.name); s += '|';
            text::putInt (s, p.n);
            for (int l = 0; l < p.n && l < kLayers; ++l)
            {
                const Layer& L = p.L[l];
                const long long v[kLayerFields] = { L.body, L.kind, L.action, L.rel, L.move, L.on ? 1 : 0,
                                                    text::milli (L.size), text::milli (L.effort), text::milli (L.weight), text::milli (L.wet),
                                                    text::milli (L.dist), text::milli (L.vary), text::milli (L.lvl), text::milli (L.pitch),
                                                    text::milli (L.dly), text::milli (L.az) };
                s += '|';
                for (int k = 0; k < kLayerFields; ++k) { if (k) s += ','; text::putInt (s, v[k]); }
            }
            s += ';';
        }
        return s;
    }

    // a layer from its 16 integers, every value clamped to its range
    inline Layer layerFromInts (const long long* v)
    {
        Layer L;
        L.body = (int) clampv<long long> (v[0], 0, kNumBodies - 1);
        const auto& B = bodyInfo (L.body);
        L.kind = (int) clampv<long long> (v[1], 0, B.nKinds - 1);
        L.action = (int) clampv<long long> (v[2], 0, B.nActions - 1);
        L.rel = isLoop (L.body, L.action) ? (int) clampv<long long> (v[3], -1, B.nActions - 1) : -1;
        if (L.rel >= 0 && isLoop (L.body, L.rel)) L.rel = -1;     // a release is a one-shot
        L.move = (int) clampv<long long> (v[4], 0, kNumMoves - 1);
        L.on = v[5] != 0;
        auto f = [] (long long x, double lo, double hi) { return (float) clampv ((double) x / 1000.0, lo, hi); };
        L.size = f (v[6], 0, 1); L.effort = f (v[7], 0, 1); L.weight = f (v[8], 0, 1); L.wet = f (v[9], 0, 1);
        L.dist = f (v[10], 0, 1); L.vary = f (v[11], 0, 1); L.lvl = f (v[12], 0, 1.5); L.pitch = f (v[13], -12, 12);
        L.dly = f (v[14], 0, 2000); L.az = (float) wrapDeg ((double) clampv<long long> (v[15], -1000000000LL, 1000000000LL) / 1000.0);
        return L;
    }

    // false if the text is not a Carrion bank; otherwise every pad it holds (pads it lacks are the factory ones)
    inline bool bankFromText (const std::string& s, Bank& out)
    {
        if (s.rfind ("carrion1;", 0) != 0) return false;
        Bank b = factoryBank();
        size_t at = 9;
        std::vector<std::string> f, nums;
        for (int i = 0; i < kPads && at < s.size(); ++i)
        {
            const size_t end = s.find (';', at);
            const std::string line = s.substr (at, end == std::string::npos ? std::string::npos : end - at);
            at = end == std::string::npos ? s.size() : end + 1;
            text::split (line, '|', f, 2 + kLayers);
            if (f.size() < 2) continue;
            long long n = 0;
            if (! text::getInt (f[1], n)) continue;
            Pad p; p.setName (text::cleanName (f[0]).c_str()); p.n = 0;
            n = clampv<long long> (n, 0, kLayers);
            for (int l = 0; l < (int) n && (size_t) (2 + l) < f.size(); ++l)
            {
                text::split (f[(size_t) (2 + l)], ',', nums, kLayerFields + 1);
                if ((int) nums.size() != kLayerFields) continue;
                long long v[kLayerFields] {}; bool ok = true;
                for (int k = 0; k < kLayerFields && ok; ++k) ok = text::getInt (nums[(size_t) k], v[k]);
                if (ok) p.L[p.n++] = layerFromInts (v);
            }
            if (p.n == 0) { p.n = 1; p.L[0] = Layer(); p.L[0].defaults(); }   // a pad always has a layer
            b.pads[i] = p;
        }
        out = b;
        return true;
    }
}
