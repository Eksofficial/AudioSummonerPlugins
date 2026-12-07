#pragma once

// Summoner Kit licensing: offline license keys.
//
// A key is   AS-<base64url of: product (1 byte) | serial (3 bytes) | Ed25519 signature (64 bytes)>
// The signature covers  "AS1" | product | serial  and is made with Audio
// Summoner's private key (kept off-line, never in this code). The plugin only
// holds the public key, so it can check a key without any internet or server,
// but nobody can make new keys without the private key.
//
// Keys live in one shared file (any host, any of the plugins):
//   Windows: %APPDATA%\Audio Summoner\License\keys.txt
//   macOS:   ~/Library/Application Support/Audio Summoner/License/keys.txt
// A key for a single plugin, the bundle of six, or everything unlocks it.

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>

namespace sk::lic
{
    enum Product : uint8_t
    {
        warband = 1, beastiary = 2, siegecraft = 3, haunt = 4, incant = 5, weathercaller = 6, hearth = 7, upmix = 8,
        aether = 9, apothecary = 10, castbound = 11, changeling = 12, conflux = 13, coven = 14, exorcist = 15, farcall = 16, temper = 17, goblingate = 18, grindstone = 19, hollow = 20, leyline = 21, lich = 22, liturgy = 23, loot = 24, masonry = 25, masquerade = 26, matterize = 27, mimic = 28, ono = 29, ouroboros = 30, pan71 = 31, penrose = 32, reaver = 33, revenant = 34, aeolus = 35, sieve = 36, sirlongbody = 37, slumber = 38, tongues = 39, undercroft = 40, vessel = 41, leviathan = 42, visage = 43, augur = 44, canopy = 45, cataclysm = 46, atlas = 47, legion = 48, portal = 49, rift = 50, shroom = 51, fracture = 52, dwindling = 53, conflagration = 54, prism = 55, vane = 56, chantry = 57, reckoner = 58, nimbus = 59, anvil = 60,
        bundleSix = 200,   // the six new plugins
        bundleVoice = 201, bundleSpace = 202, bundleCreatures = 203, bundleDesign = 204, bundleGame = 205,   // the themed bundles (2026-11-17)
        bundleConsole = 206,   // the seven slate consoles (2026-12-07)
        everything = 255
    };

    // Where people buy it (empty: no "Buy" button is shown).
    inline const char* buyUrl() { return ""; }

    inline const std::array<uint8_t, 32>& publicKey()
    {
        static const std::array<uint8_t, 32> k { 0x06, 0xd2, 0xff, 0xb9, 0x3b, 0x1b, 0x08, 0x83, 0x67, 0x85, 0x2d, 0xb3, 0x88, 0x2a, 0x5a, 0x5b, 0x16, 0x1c, 0x46, 0xe6, 0xa2, 0x66, 0x18, 0x34, 0x1c, 0xbc, 0x9c, 0xfb, 0xd5, 0x78, 0x69, 0x9f };
        return k;
    }

    //==========================================================================
    // SHA-512 (FIPS 180-4)
    struct Sha512
    {
        static void hash (const uint8_t* msg, size_t len, uint8_t out[64])
        {
            static const uint64_t K[80] = {
            0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
            0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
            0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
            0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
            0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
            0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
            0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
            0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull,
            0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
            0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
            0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
            0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
            0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
            0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
            0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
            0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
            0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
            0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull,
            0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
            0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull,
            };
            uint64_t h[8] = { 0x6a09e667f3bcc908ull,0xbb67ae8584caa73bull,0x3c6ef372fe94f82bull,0xa54ff53a5f1d36f1ull,0x510e527fade682d1ull,0x9b05688c2b3e6c1full,0x1f83d9abfb41bd6bull,0x5be0cd19137e2179ull };
            auto rotr = [] (uint64_t x, int n) { return (x >> n) | (x << (64 - n)); };
            const size_t total = ((len + 17 + 127) / 128) * 128;
            std::vector<uint8_t> m (total, 0);
            if (len > 0) std::memcpy (m.data(), msg, len);
            m[len] = 0x80;
            const uint64_t bits = (uint64_t) len * 8;
            for (int i = 0; i < 8; ++i) m[total - 1 - (size_t) i] = (uint8_t) (bits >> (8 * i));
            for (size_t blk = 0; blk < total; blk += 128)
            {
                uint64_t w[80];
                for (int t = 0; t < 16; ++t)
                {
                    uint64_t v = 0;
                    for (int b = 0; b < 8; ++b) v = (v << 8) | m[blk + (size_t) (t * 8 + b)];
                    w[t] = v;
                }
                for (int t = 16; t < 80; ++t)
                {
                    const uint64_t s0 = rotr (w[t - 15], 1) ^ rotr (w[t - 15], 8) ^ (w[t - 15] >> 7);
                    const uint64_t s1 = rotr (w[t - 2], 19) ^ rotr (w[t - 2], 61) ^ (w[t - 2] >> 6);
                    w[t] = w[t - 16] + s0 + w[t - 7] + s1;
                }
                uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
                for (int t = 0; t < 80; ++t)
                {
                    const uint64_t S1 = rotr (e, 14) ^ rotr (e, 18) ^ rotr (e, 41);
                    const uint64_t ch = (e & f) ^ (~e & g);
                    const uint64_t t1 = hh + S1 + ch + K[t] + w[t];
                    const uint64_t S0 = rotr (a, 28) ^ rotr (a, 34) ^ rotr (a, 39);
                    const uint64_t mj = (a & b) ^ (a & c) ^ (b & c);
                    const uint64_t t2 = S0 + mj;
                    hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
                }
                h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
            }
            for (int i = 0; i < 8; ++i)
                for (int b = 0; b < 8; ++b) out[i * 8 + b] = (uint8_t) (h[i] >> (56 - 8 * b));
        }
    };

    //==========================================================================
    // Ed25519 signature check (RFC 8032), written plainly with juce::BigInteger.
    // It only runs when a key is checked, so clarity beats speed here.
    class Ed25519
    {
    public:
        static bool verify (const uint8_t* msg, size_t len, const uint8_t sig[64], const uint8_t pub[32])
        {
            const Ed25519 e;
            Pt A, R;
            if (! e.decode (pub, A) || ! e.decode (sig, R)) return false;
            const BI S = fromLE (sig + 32, 32);
            if (S.compare (e.L) >= 0) return false;

            std::vector<uint8_t> buf (64 + len);
            std::memcpy (buf.data(), sig, 32);
            std::memcpy (buf.data() + 32, pub, 32);
            if (len > 0) std::memcpy (buf.data() + 64, msg, len);
            uint8_t hd[64];
            Sha512::hash (buf.data(), buf.size(), hd);
            BI h = fromLE (hd, 64);
            h = mod (h, e.L);

            const Pt sB = e.mul (S, e.B);
            const Pt hA = e.mul (h, A);
            const Pt rhs = e.add (R, hA);
            return e.equal (sB, rhs);
        }

    private:
        using BI = juce::BigInteger;
        struct Pt { BI X, Y, Z, T; };

        BI p, d, L, I;
        Pt B;

        Ed25519()
        {
            p.setBit (255); p -= BI (19);
            L.setBit (252); L += parseHex ("14def9dea2f79cd65812631a5cf5d3ed");
            d = mulm (neg (BI (121665)), inv (BI (121666)));
            BI e = p; e -= BI (1); e.shiftBits (-2, 0);       // (p-1)/4
            I = powm (BI (2), e);                               // sqrt(-1)
            BI by = mulm (BI (4), inv (BI (5)));
            BI bx; recoverX (by, 0, bx);
            B = { bx, by, BI (1), mulm (bx, by) };
        }

        static BI parseHex (const char* s) { BI b; b.parseString (s, 16); return b; }
        static BI fromLE (const uint8_t* b, int n)
        {
            BI r;
            for (int i = n - 1; i >= 0; --i) { r.shiftBits (8, 0); r += BI ((juce::uint32) b[i]); }
            return r;
        }
        static BI mod (BI a, const BI& m) { BI q, r; a.divideBy (m, r); if (r.isNegative()) r += m; return r; }
        BI addm (const BI& a, const BI& b) const { BI r = a; r += b; return mod (r, p); }
        BI subm (const BI& a, const BI& b) const { BI r = a; r += p; r -= mod (b, p); return mod (r, p); }
        BI mulm (const BI& a, const BI& b) const { BI r = a; r *= b; return mod (r, p); }
        BI neg (const BI& a) const { BI r = p; r -= mod (a, p); return mod (r, p); }
        BI powm (const BI& a, const BI& e) const { BI r = a; r.exponentModulo (e, p); return r; }
        BI inv (const BI& a) const { BI e = p; e -= BI (2); return powm (a, e); }

        bool recoverX (const BI& y, int sign, BI& x) const
        {
            if (y.compare (p) >= 0) return false;
            const BI y2 = mulm (y, y);
            const BI x2 = mulm (subm (y2, BI (1)), inv (addm (mulm (d, y2), BI (1))));
            if (x2.isZero()) { if (sign != 0) return false; x = BI(); return true; }
            BI e = p; e += BI (3); e.shiftBits (-3, 0);           // (p+3)/8
            x = powm (x2, e);
            if (subm (mulm (x, x), x2).isZero() == false) x = mulm (x, I);
            if (subm (mulm (x, x), x2).isZero() == false) return false;
            if ((x[0] ? 1 : 0) != sign) x = subm (p, x);
            return true;
        }

        bool decode (const uint8_t* s, Pt& out) const
        {
            uint8_t c[32];
            std::memcpy (c, s, 32);
            const int sign = c[31] >> 7;
            c[31] &= 0x7f;
            const BI y = fromLE (c, 32);
            BI x;
            if (! recoverX (y, sign, x)) return false;
            out = { x, y, BI (1), mulm (x, y) };
            return true;
        }

        Pt add (const Pt& P, const Pt& Q) const
        {
            const BI A = mulm (subm (P.Y, P.X), subm (Q.Y, Q.X));
            const BI Bv = mulm (addm (P.Y, P.X), addm (Q.Y, Q.X));
            const BI C = mulm (mulm (mulm (BI (2), P.T), Q.T), d);
            const BI D = mulm (mulm (BI (2), P.Z), Q.Z);
            const BI E = subm (Bv, A), F = subm (D, C), G = addm (D, C), H = addm (Bv, A);
            return { mulm (E, F), mulm (G, H), mulm (F, G), mulm (E, H) };
        }

        Pt mul (const BI& s, const Pt& P) const
        {
            Pt Q { BI(), BI (1), BI (1), BI() };
            for (int i = s.getHighestBit(); i >= 0; --i)
            {
                Q = add (Q, Q);
                if (s[i]) Q = add (Q, P);
            }
            return Q;
        }

        bool equal (const Pt& P, const Pt& Q) const
        {
            return subm (mulm (P.X, Q.Z), mulm (Q.X, P.Z)).isZero() && subm (mulm (P.Y, Q.Z), mulm (Q.Y, P.Z)).isZero();
        }
    };

    //==========================================================================
    // base64url (no padding) decoding
    inline bool decodeB64Url (const juce::String& s, std::vector<uint8_t>& out)
    {
        out.clear();
        uint32_t acc = 0; int bits = 0;
        for (auto ch : s)
        {
            int v;
            if (ch >= 'A' && ch <= 'Z') v = ch - 'A';
            else if (ch >= 'a' && ch <= 'z') v = ch - 'a' + 26;
            else if (ch >= '0' && ch <= '9') v = ch - '0' + 52;
            else if (ch == '-') v = 62;
            else if (ch == '_') v = 63;
            else return false;
            acc = (acc << 6) | (uint32_t) v; bits += 6;
            if (bits >= 8) { bits -= 8; out.push_back ((uint8_t) (acc >> bits)); }
        }
        return true;
    }

    inline int keyProductUncached (juce::String key);

    // The product a key unlocks, or -1 if the key is not genuine. (Checking
    // takes some milliseconds, so results are remembered for the session.)
    inline int keyProduct (juce::String key)
    {
        key = key.trim().removeCharacters (" \t\r\n");
        static juce::CriticalSection lock;
        static std::map<juce::String, int> seen;
        {
            const juce::ScopedLock sl (lock);
            if (auto it = seen.find (key); it != seen.end()) return it->second;
        }
        const int r = keyProductUncached (key);
        const juce::ScopedLock sl (lock);
        seen[key] = r;
        return r;
    }

    inline int keyProductUncached (juce::String key)
    {
        if (! key.startsWith ("AS-")) return -1;
        std::vector<uint8_t> raw;
        if (! decodeB64Url (key.substring (3), raw) || raw.size() != 68) return -1;
        const uint8_t msg[7] = { 'A', 'S', '1', raw[0], raw[1], raw[2], raw[3] };
        if (! Ed25519::verify (msg, sizeof (msg), raw.data() + 4, publicKey().data())) return -1;
        return raw[0];
    }

    inline bool unlocks (int keyProd, Product mine)
    {
        if (keyProd < 0) return false;
        if (keyProd == everything || keyProd == (int) mine) return true;
        if (keyProd == bundleSix) return mine >= beastiary && mine <= hearth;
        switch (keyProd)
        {
            case bundleVoice:     return mine == aether || mine == exorcist || mine == masquerade || mine == leyline || mine == changeling;
            case bundleSpace:     return mine == hollow || mine == masonry || mine == pan71 || mine == farcall || mine == revenant;
            case bundleCreatures: return mine == beastiary || mine == lich || mine == leviathan || mine == aeolus || mine == reaver;
            case bundleDesign:    return mine == temper || mine == grindstone || mine == slumber || mine == vessel || mine == sieve || mine == conflux;
            case bundleGame:      return mine == coven || mine == castbound || mine == liturgy || mine == loot || mine == goblingate || mine == mimic || mine == sirlongbody || mine == undercroft;
            case bundleConsole:   return mine == temper || mine == prism || mine == vane || mine == chantry || mine == reckoner || mine == nimbus || mine == anvil;
            default:              return false;
        }
    }

    inline juce::File keyFile()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");
       #endif
        return dir.getChildFile ("Audio Summoner").getChildFile ("License").getChildFile ("keys.txt");
    }

    // Is this plugin unlocked on this computer? (reads the shared key file)
    inline bool isLicensed (Product mine)
    {
        juce::StringArray lines;
        keyFile().readLines (lines);
        for (auto& l : lines)
            if (l.trim().isNotEmpty() && unlocks (keyProduct (l), mine)) return true;
        return false;
    }

    // Checks a key someone typed in and, if it unlocks this plugin, saves it.
    // Returns an empty string on success, or what went wrong.
    inline juce::String activate (const juce::String& typed, Product mine)
    {
        const auto key = typed.trim().removeCharacters (" \t\r\n");
        const int prod = keyProduct (key);
        if (prod < 0) return "That key isn't valid. Copy it exactly as it appears in your purchase email.";
        if (! unlocks (prod, mine)) return "That key is for a different Audio Summoner plugin.";
        auto f = keyFile();
        f.getParentDirectory().createDirectory();
        juce::StringArray lines;
        f.readLines (lines);
        if (! lines.contains (key)) lines.add (key);
        lines.removeEmptyStrings();
        if (! f.replaceWithText (lines.joinIntoString ("\n") + "\n")) return "The key is valid, but it couldn't be saved to " + f.getFullPathName();
        return {};
    }

    //==========================================================================
    // What an unlicensed copy does: it works fully, but every 50 seconds the
    // output goes silent for 5 seconds (45 s of sound, then 5 s of silence).
    class Nag
    {
    public:
        static constexpr double period = 50.0, start = 45.0, fade = 0.05, mute = 5.0;

        void prepare (double sampleRate) { sr = sampleRate; pos = 0; }
        inline float next (bool licensed)
        {
            if (licensed) return 1.0f;
            const double t = (double) (pos++ % (int64_t) (period * sr)) / sr;
            if (t < start) return 1.0f;
            const double u = t - start;                       // 0 .. 5 s
            if (u < fade) return (float) (1.0 - u / fade);    // fade out
            if (u < mute - fade) return 0.0f;                 // silent
            return (float) ((u - (mute - fade)) / fade);      // fade back in
        }
    private:
        double sr = 48000.0;
        int64_t pos = 0;
    };

    //==========================================================================
    // Drop-in licence check for plugins that do not use the kit's processor:
    // a member `sk::lic::Gate gate { sk::lic::xxx };`, then call
    // `gate.apply (buffer, getSampleRate())` at the end of processBlock.
    struct Gate
    {
        explicit Gate (Product p) : prod (p) { licensed.store (isLicensed (p)); }
        template <class Buf> void apply (Buf& b, double sampleRate)
        {
            if (licensed.load (std::memory_order_relaxed)) return;
            if (sampleRate != sr) { sr = sampleRate; nag.prepare (sr); }
            const int n = b.getNumSamples(), ch = b.getNumChannels();
            for (int i = 0; i < n; ++i)
            {
                const float g = nag.next (false);
                if (g < 1.0f) for (int c = 0; c < ch; ++c) b.getWritePointer (c)[i] *= g;
            }
        }
        juce::String activateKey (const juce::String& key)
        {
            auto err = activate (key, prod);
            if (err.isEmpty()) licensed.store (true);
            return err;
        }
        void recheck() { licensed.store (isLicensed (prod)); }
        bool isOk() const { return licensed.load(); }
        std::atomic<bool> licensed { false };
    private:
        Product prod; Nag nag; double sr = 0.0;
    };
}
