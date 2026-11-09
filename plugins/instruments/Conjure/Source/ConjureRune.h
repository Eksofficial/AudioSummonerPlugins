#pragma once

// Rune codes (plain C++): a sound as a short text you can paste, and a name that always makes the
// same sound.
//
//   encode (v, seed) -> "CNJ2-XXXXX-XXXXX-..."     decode (text, v, seed) -> false if damaged or not a rune
//   fromName ("Fireball of Doom", v, seed)         the same name gives the same sound everywhere
//
// A code holds only what differs from the defaults (sound parameters: layers, FX, master, macros, Era,
// variation, takes, gate, choke), each value in 16 bits, plus the seed and a checksum.
// Not in a code: mode, keys, trigger, ceiling, audio trigger, the switch positions (those belong to your
// setup, not the sound), and what is saved beside the parameters (routes, mods, switch overrides, your sample).

#include "ConjureParams.h"
#include <cstdint>
#include <string>

namespace conjure { namespace rune
{
    inline bool isSoundParam (int i)
    {
        return i != pMode && i != pKitLow && i != pRoot && i != pTrigger && i != pTrigVel && i != pCeiling
            && i != pAudioTrig && i != pTrigThresh && i != pSwitchA && i != pSwitchB;
    }

    //==========================================================================
    namespace detail3
    {
        inline const char* alphabet() { return "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; }

        inline uint16_t crc16 (const std::vector<uint8_t>& b)
        {
            uint16_t c = 0xFFFF;
            for (uint8_t x : b) { c ^= (uint16_t) (x << 8); for (int k = 0; k < 8; ++k) c = (c & 0x8000) ? (uint16_t) ((c << 1) ^ 0x1021) : (uint16_t) (c << 1); }
            return c;
        }
        inline void putVar (std::vector<uint8_t>& b, uint32_t x) { while (x >= 0x80) { b.push_back ((uint8_t) (x | 0x80)); x >>= 7; } b.push_back ((uint8_t) x); }
        inline bool getVar (const std::vector<uint8_t>& b, size_t& pos, uint32_t& x)
        {
            x = 0; int sh = 0;
            while (pos < b.size() && sh < 29) { const uint8_t c = b[pos++]; x |= (uint32_t) (c & 0x7f) << sh; if (! (c & 0x80)) return true; sh += 7; }
            return false;
        }
        inline uint16_t quant (int i, float v)
        {
            const auto& p = params()[i];
            if (p.kind != 0) return (uint16_t) std::lround (std::max (0.0f, v));
            const double t = (v - p.lo) / (double) (p.hi - p.lo);
            return (uint16_t) std::lround (std::max (0.0, std::min (1.0, t)) * 65535.0);
        }
        inline float dequant (int i, uint16_t q)
        {
            const auto& p = params()[i];
            if (p.kind != 0) return std::min (p.hi, (float) q);
            return p.lo + (float) (q / 65535.0) * (p.hi - p.lo);
        }
    }

    inline std::string encode (const float* v, uint32_t seed)
    {
        using namespace detail3;
        std::vector<uint8_t> b;
        b.push_back (1);
        for (int k = 0; k < 4; ++k) b.push_back ((uint8_t) (seed >> (8 * k)));
        std::vector<std::pair<int, uint16_t>> ch;
        for (int i = 0; i < kNumParams; ++i)
            if (isSoundParam (i) && std::abs (v[i] - params()[i].def) > 1.0e-6f) ch.push_back ({ i, quant (i, v[i]) });
        putVar (b, (uint32_t) ch.size());
        int prev = -1;
        for (auto& c : ch) { putVar (b, (uint32_t) (c.first - prev - 1)); prev = c.first; b.push_back ((uint8_t) (c.second & 0xff)); b.push_back ((uint8_t) (c.second >> 8)); }
        const uint16_t crc = crc16 (b);
        b.push_back ((uint8_t) (crc & 0xff)); b.push_back ((uint8_t) (crc >> 8));

        std::string out = "CNJ2-";
        uint32_t acc = 0; int bits = 0, n = 0;
        auto emit = [&] (int sym) { if (n > 0 && n % 5 == 0) out += '-'; out += alphabet()[sym]; ++n; };
        for (uint8_t x : b) { acc = (acc << 8) | x; bits += 8; while (bits >= 5) { emit ((int) ((acc >> (bits - 5)) & 31)); bits -= 5; } acc &= (1u << bits) - 1u; }
        if (bits > 0) emit ((int) ((acc << (5 - bits)) & 31));
        return out;
    }

    inline bool decode (const std::string& text, float* v, uint32_t& seed)
    {
        using namespace detail3;
        std::string s;
        for (char c : text) { if (c == '-' || c == ' ' || c == '\n' || c == '\r' || c == '\t') continue; s += (char) std::toupper ((unsigned char) c); }
        if (s.compare (0, 4, "CNJ2") != 0) return false;
        std::vector<uint8_t> b;
        uint32_t acc = 0; int bits = 0;
        for (size_t i = 4; i < s.size(); ++i)
        {
            char c = s[i];
            if (c == 'I' || c == 'L') c = '1'; else if (c == 'O') c = '0'; else if (c == 'U') return false;
            const char* p = std::strchr (alphabet(), c);
            if (! p || ! *p) return false;
            acc = (acc << 5) | (uint32_t) (p - alphabet()); bits += 5;
            if (bits >= 8) { b.push_back ((uint8_t) ((acc >> (bits - 8)) & 0xff)); bits -= 8; acc &= (1u << bits) - 1u; }
        }
        if (b.size() < 9) return false;
        const uint16_t crc = (uint16_t) (b[b.size() - 2] | (b[b.size() - 1] << 8));
        b.resize (b.size() - 2);
        if (crc16 (b) != crc || b[0] != 1) return false;
        seed = (uint32_t) b[1] | ((uint32_t) b[2] << 8) | ((uint32_t) b[3] << 16) | ((uint32_t) b[4] << 24);
        size_t pos = 5; uint32_t count = 0;
        if (! getVar (b, pos, count) || count > (uint32_t) kNumParams) return false;
        std::vector<float> out ((size_t) kNumParams);
        for (int i = 0; i < kNumParams; ++i) out[(size_t) i] = params()[i].def;
        int prev = -1;
        for (uint32_t k = 0; k < count; ++k)
        {
            uint32_t d = 0;
            if (! getVar (b, pos, d) || pos + 2 > b.size()) return false;
            const int i = prev + 1 + (int) d;
            if (i >= kNumParams || ! isSoundParam (i)) return false;
            prev = i;
            out[(size_t) i] = dequant (i, (uint16_t) (b[pos] | (b[pos + 1] << 8))); pos += 2;
        }
        if (pos != b.size()) return false;
        for (int i = 0; i < kNumParams; ++i) v[i] = out[(size_t) i];
        return true;
    }

    //==========================================================================
    // Name -> sound. The same name always gives the same sound: keywords pick the kind of sound and its
    // character ("giant", "holy", "rusty"...), the rest of the name is a fingerprint for the details.
    inline uint64_t hashName (const std::string& s)
    {
        uint64_t h = 1469598103934665603ull;
        for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
        return h;
    }

    inline std::string normalise (const std::string& name)
    {
        std::string out;
        bool space = true;                    // collapses runs of other characters to one space and trims both ends
        for (unsigned char c : name)
        {
            if (std::isalnum (c)) { out += (char) std::tolower (c); space = false; }
            else if (! space) { out += ' '; space = true; }
        }
        if (! out.empty() && out.back() == ' ') out.pop_back();
        return out;
    }

    inline void fromName (const std::string& name, float* v, uint32_t& seed)
    {
        const std::string n = normalise (name);
        const uint64_t h = hashName (n);
        seed = (uint32_t) (h >> 32) | 1u;
        Rng r; r.seed ((uint32_t) h);

        struct Kw { const char* word; int event; };
        static const Kw events[] = {
            { "boom", evExplosion }, { "explo", evExplosion }, { "bomb", evExplosion }, { "fireball", evExplosion }, { "blast", evExplosion },
            { "grenade", evExplosion }, { "detonat", evExplosion },
            { "coin", evPickup }, { "pickup", evPickup }, { "gem", evPickup }, { "loot", evPickup }, { "treasure", evPickup },
            { "level", evPowerup }, { "power", evPowerup }, { "buff", evPowerup }, { "upgrade", evPowerup }, { "heal", evPowerup },
            { "fail", evFail }, { "death", evFail }, { "die", evFail }, { "game over", evFail }, { "miss", evFail }, { "defeat", evFail },
            { "growl", evCreature }, { "roar", evCreature }, { "goblin", evCreature }, { "dragon", evCreature }, { "orc", evCreature },
            { "monster", evCreature }, { "scream", evCreature }, { "beast", evCreature },
            { "door", evDoor }, { "chest", evDoor }, { "gate", evDoor }, { "lever", evDoor }, { "latch", evDoor }, { "creak", evDoor },
            { "whoosh", evWhoosh }, { "swing", evWhoosh }, { "dash", evWhoosh }, { "wind", evWhoosh }, { "swish", evWhoosh },
            { "click", evUI }, { "menu", evUI }, { "select", evUI }, { "button", evUI }, { "cursor", evUI }, { "hover", evUI },
            { "spell", evCast }, { "cast", evCast }, { "magic", evCast }, { "bolt", evCast }, { "fire", evCast }, { "ice", evCast }, { "summon", evCast },
            { "hit", evHit }, { "slash", evHit }, { "sword", evHit }, { "punch", evHit }, { "smash", evHit }, { "strike", evHit }, { "impact", evHit },
        };
        int ev = (int) ((h >> 8) % (uint64_t) evCount);
        for (const auto& k : events) if (n.find (k.word) != std::string::npos) { ev = k.event; break; }

        struct Adj { const char* word; float weight, sparkle, grit, size, decay, magic; };
        static const Adj adjs[] = {
            { "heavy", 60, 0, 0, 30, 0, 0 }, { "giant", 50, 0, 0, 60, 20, 0 }, { "huge", 40, 0, 0, 60, 20, 0 }, { "big", 30, 0, 0, 40, 0, 0 },
            { "massive", 60, 0, 0, 60, 20, 0 }, { "deep", 50, -20, 0, 20, 0, 0 }, { "doom", 40, -30, 20, 30, 20, 20 },
            { "tiny", -40, 20, 0, -60, -20, 0 }, { "small", -30, 10, 0, -50, -10, 0 }, { "little", -30, 10, 0, -40, 0, 0 }, { "mini", -40, 20, 0, -60, -20, 0 },
            { "dark", 30, -40, 0, 0, 10, 10 }, { "evil", 30, -30, 20, 0, 10, 20 }, { "shadow", 20, -40, 0, 10, 20, 30 }, { "cursed", 20, -30, 30, 0, 20, 40 },
            { "bright", 0, 60, 0, 0, 0, 20 }, { "holy", 0, 50, 0, 20, 20, 60 }, { "shiny", 0, 60, 0, 0, 0, 30 }, { "golden", 0, 50, 0, 0, 10, 30 }, { "angel", 0, 50, 0, 20, 30, 60 },
            { "dirty", 0, -10, 60, 0, 0, 0 }, { "rusty", -10, -20, 50, 0, 0, 0 }, { "burning", 0, 10, 40, 0, 10, 0 }, { "hell", 30, -20, 50, 20, 20, 20 },
            { "angry", 20, 0, 50, 0, 0, 0 }, { "rage", 30, 0, 60, 10, 0, 0 },
            { "ancient", 20, -10, 0, 30, 40, 20 }, { "cave", 20, -20, 0, 30, 40, 0 }, { "echo", 0, 0, 0, 20, 50, 10 }, { "temple", 10, 0, 0, 30, 40, 20 },
            { "fast", 0, 10, 0, -10, -50, 0 }, { "quick", 0, 10, 0, -10, -50, 0 }, { "short", 0, 0, 0, -10, -50, 0 }, { "snap", 0, 20, 0, -20, -50, 0 }, { "swift", 0, 20, 0, -10, -40, 0 },
            { "arcane", 0, 20, 0, 10, 10, 60 }, { "mystic", 0, 20, 0, 10, 20, 60 }, { "mystical", 0, 20, 0, 10, 20, 60 },
        };
        float m[6] = { (float) r.range (-25, 25), (float) r.range (-25, 25), (float) r.range (-15, 15), (float) r.range (-20, 20), (float) r.range (-20, 20), (float) r.range (-15, 15) };
        for (const auto& a : adjs)
            if (n.find (a.word) != std::string::npos)
            { m[0] += a.weight; m[1] += a.sparkle; m[2] += a.grit; m[3] += a.size; m[4] += a.decay; m[5] += a.magic; }

        Patch p = makeEvent (ev);
        const float off = (float) r.range (-4.0, 4.0);
        for (auto& y : p.layer)
        {
            if (y.gen == gOff) continue;
            if (roleOf (y.gen) == rBody || roleOf (y.gen) == rTail) y.pitch += off;
            y.lengthMs = std::max (10.0f, y.lengthMs * (float) std::exp2 (r.range (-0.35, 0.35)));
            y.p1 = (float) std::max (0.0, std::min (1.0, y.p1 + r.range (-0.25, 0.25)));
            y.p2 = (float) std::max (0.0, std::min (1.0, y.p2 + r.range (-0.25, 0.25)));
        }
        if (r.chance (0.5))     // one layer plays a cousin of its generator
        {
            Layer& y = p.layer[r.below (kLayers)];
            if (y.gen != gOff)
            {
                int cand[gCount], c = 0;
                for (int g = 1; g < gSynthCount; ++g) if (roleOf (g) == roleOf (y.gen) && g != y.gen) cand[c++] = g;
                if (c > 0) y.gen = cand[r.below (c)];
            }
        }
        if (r.chance (0.5))     // and one layer gets an FX
        {
            Layer& y = p.layer[r.below (kLayers)];
            static const int fx[] = { fxDrive, fxCrush, fxRing, fxComb, fxChop, fxSmear };
            if (y.gen != gOff)
                for (auto& f : y.fx) if (f.type == fxOff) { f.type = fx[r.below (6)]; f.a = (float) r.range (0.2, 0.8); f.b = (float) r.range (0.2, 0.8); f.mix = (float) r.range (0.3, 0.8); break; }
        }
        p.space = (float) std::max (0.0, std::min (1.0, p.space + r.range (-0.1, 0.2)));

        for (int i = 0; i < kNumParams; ++i) v[i] = params()[i].def;
        paramsFromPatch (p, v);
        const int mi[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic };
        for (int k = 0; k < 6; ++k) v[mi[k]] = std::max (-100.0f, std::min (100.0f, m[k]));
    }
}}
