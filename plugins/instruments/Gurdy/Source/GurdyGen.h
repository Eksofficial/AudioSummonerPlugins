#pragma once

// Gurdy's pattern generator (0.5.0). Builds drum parts and melodies in a style, varies a pattern, and builds a whole
// song (four patterns and a chain) for the factory presets and the window's Generate menu. Everything is deterministic
// for a seed, allocates nothing and runs in well under a millisecond, so a preset can build its song on the audio
// thread.
//
// A drum style is a set of rules, one per kit row: how likely a hit is on the bar's first beat, its third beat, the
// other beats, the half beats and the steps between. The generator rolls one bar from the rules, repeats it through
// the pattern with a few changes per bar, ends the pattern with a fill, and adds accents, repeats (ratchets) and chances
// as the style's complexity asks. A melody is a one-bar motif in the style, moved through a progression bar by bar,
// varied a little, and brought home to the root at the end.

#include "GurdyEngine.h"

namespace gdy::gen
{
    enum DrumStyle { dMarch, dReel, dEstampie, dTavern, dBattle, dProcessional, dSparse, dGallop, dForge, dRitual, kDrumStyles };
    inline const char* const kDrumStyleNames[kDrumStyles] = { "March", "Reel", "Estampie", "Tavern", "Battle", "Processional", "Sparse", "Gallop", "Forge", "Ritual" };
    enum MelStyle { mSteady, mRunning, mLeaping, mCallAnswer, mOstinato, mChant, kMelStyles };
    inline const char* const kMelStyleNames[kMelStyles] = { "Steady", "Running", "Leaping", "Call and answer", "Ostinato", "Slow chant" };

    // kit rows (GurdyParams.h kKitNames)
    enum Row { rFrame, rSlap, rTom, rTabor, rTamb, rClapper, rHooves, rBell, rAnvil, rSword, rHuzzah, rDragon };

    struct RowRule { int row; float down, mid, weak, half, off, acc; };
    struct Style { RowRule r[7]; int n; int fillRow; };

    inline const Style& style (int s)
    {
        static const Style k[kDrumStyles] =
        {
            // March
            { { { rFrame, 1, 1, .25f, .1f, 0, .7f }, { rSlap, 0, 0, 1, 0, .06f, .3f }, { rTabor, .2f, .2f, .3f, .7f, .45f, .1f },
                { rTamb, 0, 0, 0, .9f, .15f, 0 }, { rBell, .5f, 0, 0, 0, 0, .5f } }, 5, rTabor },
            // Reel
            { { { rFrame, 1, .85f, .35f, .2f, .1f, .5f }, { rTamb, .9f, .9f, .9f, .9f, .75f, .2f }, { rSlap, 0, 0, .85f, .1f, .1f, .2f },
                { rClapper, 0, 0, 0, .55f, .2f, 0 } }, 4, rTabor },
            // Estampie
            { { { rFrame, 1, .5f, 0, .35f, .15f, .6f }, { rSlap, 0, 0, .9f, 0, .1f, .2f }, { rTamb, 0, 0, 0, .9f, .1f, 0 },
                { rClapper, 0, 0, 0, 0, .12f, 0 }, { rBell, .3f, 0, 0, 0, 0, .3f } }, 5, rTom },
            // Tavern
            { { { rFrame, 1, .9f, .2f, .35f, .25f, .6f }, { rSlap, 0, 0, 1, 0, .12f, .3f }, { rTamb, 0, 0, 0, 1, .3f, .1f },
                { rClapper, 0, 0, .35f, 0, .3f, 0 }, { rHooves, 0, 0, 0, 0, .12f, 0 } }, 5, rTabor },
            // Battle
            { { { rFrame, 1, 1, 1, .2f, .12f, .8f }, { rTom, 1, 1, .6f, .5f, .4f, .5f }, { rAnvil, 0, 0, .5f, 0, .05f, .3f },
                { rTabor, .3f, .3f, .4f, .6f, .5f, 0 }, { rSword, 0, 0, 0, 0, .06f, 0 } }, 5, rTom },
            // Processional
            { { { rFrame, 1, .7f, 0, 0, 0, .6f }, { rTabor, 0, 0, .8f, 0, .05f, 0 }, { rBell, 1, 0, 0, 0, 0, .3f },
                { rTom, 0, .4f, 0, 0, 0, .2f } }, 4, rTom },
            // Sparse
            { { { rFrame, 1, 0, 0, 0, .05f, .3f }, { rBell, .5f, 0, 0, 0, 0, .2f }, { rTamb, 0, 0, 0, .25f, .05f, 0 },
                { rClapper, 0, 0, .15f, 0, 0, 0 } }, 4, rTabor },
            // Gallop
            { { { rHooves, 1, 1, 1, 0, .6f, .4f }, { rFrame, 1, .8f, .2f, .1f, 0, .6f }, { rSlap, 0, 0, .7f, .2f, 0, .2f },
                { rTamb, 0, 0, 0, .6f, .1f, 0 } }, 4, rTom },
            // Forge
            { { { rAnvil, 1, .6f, .8f, .3f, .2f, .5f }, { rFrame, 1, 1, .2f, .3f, 0, .6f }, { rClapper, 0, 0, .9f, 0, .1f, .2f },
                { rSword, 0, 0, 0, 0, .08f, 0 }, { rTabor, 0, 0, 0, .3f, .3f, 0 } }, 5, rAnvil },
            // Ritual
            { { { rTom, 1, .8f, .5f, .3f, .1f, .6f }, { rFrame, 1, .3f, 0, 0, 0, .7f }, { rBell, .6f, .6f, 0, 0, 0, .3f },
                { rTabor, 0, 0, .3f, .4f, .35f, 0 }, { rClapper, 0, 0, 0, 0, .1f, 0 } }, 5, rTabor },
        };
        return k[std::clamp (s, 0, kDrumStyles - 1)];
    }

    struct Gen
    {
        Rng r;
        explicit Gen (std::uint32_t seed) { r.seed (seed * 2654435761u + 0x51f15eedu); r.next(); }
        bool roll (double p) { return r.next() < p; }
        int pick (int n) { return std::min (n - 1, (int) (r.next() * n)); }
    };

    // the place of a step: its beat in the bar (0 to 3) and its class: 0 on the beat, 1 the half beat (or a triplet's
    // other eighths), 2 between; `fine` marks the 32nds between the sixteenths
    struct Pos { int beat, cls; bool fine; };
    inline Pos posOf (int s, int spb)
    {
        const int ph = s % spb, beat = (s / spb) % 4;
        if (ph == 0) return { beat, 0, false };
        if (spb == 6) return { beat, ph % 2 == 0 ? 1 : 2, false };
        if (ph * 2 == spb) return { beat, 1, false };
        return { beat, 2, spb == 8 && ph % 2 == 1 };
    }

    inline double ruleProb (const RowRule& u, Pos p)
    {
        if (p.cls == 0) return p.beat == 0 ? u.down : p.beat == 2 ? u.mid : u.weak;
        if (p.cls == 1) return u.half;
        return u.off * (p.fine ? 0.35 : 1.0);
    }

    inline void clearDrums (Pattern& p) { for (auto& row : p.drums) for (auto& c : row) c = 0; for (auto& row : p.dx) for (auto& c : row) c = 0; }
    inline void clearMelody (Pattern& p) { for (int i = 0; i < kMaxSteps; ++i) { p.mel[i] = 0; p.macc[i] = 0; p.mx[i] = 0; } }

    // A drum part in a style. cx (0 to 1): how much is going on (ghost notes, repeats, chances, the fill).
    inline void drums (Pattern& p, int st, Gen& g, double cx)
    {
        clearDrums (p);
        const Style& S = style (st);
        const int len = p.length(), spb = stepsPerBeat (p.stepRate()), bar = std::min (len, 4 * spb);
        std::uint8_t tmpl[kKit][kMaxSteps] {};
        for (int k = 0; k < S.n; ++k)
        {
            const RowRule& u = S.r[k];
            for (int s = 0; s < bar; ++s)
            {
                const Pos ps = posOf (s, spb);
                double pr = ruleProb (u, ps);
                if (ps.cls == 2) pr *= 0.55 + 0.9 * cx;
                if (pr > 0 && g.roll (pr)) tmpl[u.row][s] = (ps.cls == 0 && g.roll (u.acc)) ? 2 : 1;
            }
        }
        if (! tmpl[S.r[0].row][0]) tmpl[S.r[0].row][0] = 2;   // the bar always starts
        for (int s = 0; s < len; ++s)
        {
            const int t = s % bar, barNo = s / bar;
            for (int k = 0; k < S.n; ++k)
            {
                const int row = S.r[k].row; std::uint8_t v = tmpl[row][t];
                const Pos ps = posOf (s, spb);
                // later bars: a few hits move (never the bar's first beat)
                if (barNo > 0 && ! (ps.cls == 0 && ps.beat == 0) && g.roll (0.04 + 0.1 * cx))
                    v = v ? 0 : (ruleProb (S.r[k], ps) > 0.05 ? 1 : 0);
                p.drums[row][s] = v;
                if (! v) continue;
                // ghosts may not play; the busier rows repeat now and then
                if (ps.cls == 2 && g.roll (0.45 * cx)) p.dx[row][s] = sx::make (1 + g.pick (2), 1, 0);
                const bool busy = row == rTabor || row == rTamb || row == rHooves || row == rClapper || row == rTom;
                if (busy && ps.cls != 0 && spb <= 6 && g.roll (0.16 * cx)) p.dx[row][s] = sx::make (sx::chance (p.dx[row][s]), g.roll (0.75) ? 2 : 3, 0);
            }
        }
        // the fill: the pattern's last beat, if it is long enough to have one
        if (len >= 2 * bar && g.roll (0.35 + 0.6 * cx))
        {
            const int from = len - spb, fr = S.fillRow;
            for (int s = from; s < len; ++s)
            {
                const Pos ps = posOf (s, spb);
                if (ps.fine) continue;
                if (ps.cls <= 1 || g.roll (0.5 + 0.4 * cx))
                {
                    p.drums[fr][s] = s == len - 1 || ps.cls == 0 ? 2 : 1;
                    if (s >= len - spb / 2 && spb <= 6 && g.roll (0.4 + 0.5 * cx)) p.dx[fr][s] = sx::make (0, 2 + g.pick (2), 0);
                }
            }
        }
        // the heralds: a cry or a roar to open a busy pattern
        if (st == dBattle && cx > 0.6 && g.roll (0.5)) p.drums[rHuzzah][0] = 1;
        if (st == dRitual && cx > 0.6 && g.roll (0.5)) p.drums[rDragon][0] = 1;
        if (st == dForge && cx > 0.5 && g.roll (0.5)) p.drums[rSword][len - spb] = 2;
    }

    // a degree folded into the melody row's ten
    inline int fold (int d) { while (d > 10) d -= 7; while (d < 1) d += 7; return d; }

    // One bar of melody in a style, into m (degree, -1 hold, 0 rest), acc and ext. Returns the bar's length.
    inline void motif (int style, int spb, int bar, Gen& g, double cx, std::int8_t* m, std::uint8_t* acc, std::uint8_t* ext)
    {
        int d = 1 + 2 * g.pick (3);   // 1, 3 or 5
        int dir = g.roll (0.5) ? 1 : -1;
        std::int8_t cell[16] {}; int cl = 0;
        if (style == mOstinato)
        {
            cl = std::min (bar, std::max (2, spb * 2));
            static const int sets[4][4] = { { 1, 3, 5, 8 }, { 1, 2, 3, 5 }, { 5, 4, 3, 1 }, { 1, 5, 6, 5 } };
            const int* set = sets[g.pick (4)];
            for (int s = 0; s < cl && s < 16; ++s)
            {
                const Pos ps = posOf (s, spb);
                cell[s] = (ps.cls == 0 || (ps.cls == 1 && g.roll (0.85)) || (ps.cls == 2 && g.roll (0.3))) ? (std::int8_t) set[g.pick (4)] : -1;
            }
            cell[0] = (std::int8_t) set[0];
        }
        for (int s = 0; s < bar; ++s)
        {
            const Pos ps = posOf (s, spb);
            bool note = false; int step = 0;
            switch (style)
            {
                case mSteady:   note = ps.cls == 0 || (ps.cls == 1 && g.roll (0.4)); step = g.roll (0.7) ? 1 : 2; break;
                case mRunning:  note = ps.fine ? g.roll (0.5) : g.roll (0.88); step = g.roll (0.85) ? 1 : 2; if (g.roll (0.22)) dir = -dir; break;
                case mLeaping:  note = ps.cls == 0 ? g.roll (0.9) : ps.cls == 1 ? g.roll (0.6) : g.roll (0.2); { static const int iv[5] = { 2, 3, 4, 5, 7 }; step = iv[g.pick (5)]; } if (g.roll (0.5)) dir = -dir; break;
                case mCallAnswer: note = ps.cls == 0 ? g.roll (0.85) : ps.cls == 1 ? g.roll (0.45) : g.roll (0.12); step = g.roll (0.6) ? 1 : 2; if (g.roll (0.3)) dir = -dir; break;
                case mChant:    note = ps.cls == 0 && (ps.beat % 2 == 0 || g.roll (0.3)); step = 1; if (g.roll (0.4)) dir = -dir; break;
                case mOstinato: default: break;
            }
            if (style == mOstinato) { m[s] = cell[s % cl]; }
            else if (s == 0) m[s] = (std::int8_t) d;
            else if (note)
            {
                int nd = d + dir * step;
                if (nd < 1 || nd > (style == mLeaping ? 10 : 8)) { dir = -dir; nd = d + dir * step; }
                d = std::clamp (nd, 1, 10);
                m[s] = (std::int8_t) d;
            }
            else m[s] = -1;
            acc[s] = 0; ext[s] = 0;
            if (m[s] > 0)
            {
                acc[s] = (ps.cls == 0 && ps.beat == 0 && g.roll (0.5)) || g.roll (0.08 * cx) ? 1 : 0;
                int rep = 1, ch = 0, oct = 0;
                if ((style == mRunning || style == mLeaping) && ps.cls <= 1 && spb <= 6 && g.roll (0.07 * cx)) rep = 2;
                if (style == mOstinato && ps.cls != 0 && g.roll (0.25 * cx)) ch = 1;
                if (style == mLeaping && ps.cls == 0 && g.roll (0.12 + 0.1 * cx)) oct = 1;
                ext[s] = sx::make (ch, rep, oct);
            }
        }
        // a breath at the end of a slow line
        if ((style == mChant || style == mCallAnswer) && bar >= 4 && g.roll (0.6)) m[bar - 1] = 0;
    }

    // A melody in a style through the pattern. prog picks the progression the motif moves through (-1: any).
    inline void melody (Pattern& p, int style, Gen& g, double cx, int prog = -1)
    {
        clearMelody (p);
        const int len = p.length(), spb = stepsPerBeat (p.stepRate()), bar = std::min (len, 4 * spb);
        std::int8_t m[kMaxSteps] {}; std::uint8_t acc[kMaxSteps] {}, ext[kMaxSteps] {};
        motif (style, spb, bar, g, cx, m, acc, ext);
        static const int progs[6][4] = { { 0, 0, 3, 4 }, { 0, -1, 2, 0 }, { 0, 2, -2, 0 }, { 0, 3, 1, 4 }, { 0, 0, -3, -2 }, { 0, 4, 3, 1 } };
        const int* pr = progs[prog >= 0 ? prog % 6 : g.pick (6)];
        const int bars = (len + bar - 1) / bar;
        for (int s = 0; s < len; ++s)
        {
            const int t = s % bar, b = s / bar;
            int v = m[t];
            if (v > 0)
            {
                v = fold (v + pr[b % 4]);
                if (b > 0 && t > 0 && g.roll (0.05 + 0.15 * cx)) v = fold (v + (g.roll (0.5) ? 1 : -1));
            }
            else if (v == -1 && b > 0 && style != mChant && g.roll (0.04 * cx)) v = fold (m[0] + pr[b % 4] + 2);
            p.mel[s] = (std::int8_t) v; p.macc[s] = v > 0 ? acc[t] : 0; p.mx[s] = v > 0 ? ext[t] : 0;
        }
        // call and answer: the odd bars end high, the even ones come home
        auto lastNote = [&] (int from, int to) { for (int s = to - 1; s >= from; --s) if (p.mel[s] > 0) return s; return -1; };
        if (style == mCallAnswer)
            for (int b = 0; b < bars; ++b)
                if (const int s = lastNote (b * bar, std::min (len, (b + 1) * bar)); s >= 0) p.mel[s] = (std::int8_t) (b % 2 == 0 ? 5 : 1);
        // home at the end
        if (const int s = lastNote (0, len); s >= 0) { p.mel[s] = (std::int8_t) (p.mel[s] > 5 ? 8 : 1); p.mx[s] = sx::make (0, 1, 0); }
    }

    // Changes a pattern a little: some off-beat hits go or come, some notes move a step. amt 0 to 1.
    inline void vary (Pattern& p, Gen& g, double amt)
    {
        const int len = p.length(), spb = stepsPerBeat (p.stepRate());
        for (int r = 0; r < kKit; ++r)
        {
            int hits = 0; for (int s = 0; s < len; ++s) hits += p.drums[r][s] ? 1 : 0;
            if (hits < 2) continue;
            for (int s = 0; s < len; ++s)
            {
                const Pos ps = posOf (s, spb);
                if (ps.cls == 0 && ps.beat == 0) continue;
                if (p.drums[r][s] && ps.cls != 0 && g.roll (amt * 0.3)) { p.drums[r][s] = 0; p.dx[r][s] = 0; }
                else if (! p.drums[r][s] && ps.cls != 0 && ! ps.fine && g.roll (amt * 0.06)) p.drums[r][s] = 1;
            }
        }
        for (int s = 1; s < len; ++s)
        {
            if (p.mel[s] > 0 && g.roll (amt * 0.4)) p.mel[s] = (std::int8_t) fold (p.mel[s] + (g.roll (0.5) ? 1 : -1) * (g.roll (0.8) ? 1 : 2));
            else if (p.mel[s] == -1 && posOf (s, spb).cls <= 1 && g.roll (amt * 0.12)) { int d = 1; for (int q = s - 1; q >= 0; --q) if (p.mel[q] > 0) { d = p.mel[q]; break; } p.mel[s] = (std::int8_t) fold (d + 1); }
        }
    }

    // A break: the drums thinned to their first beats and a few hits, the melody kept.
    inline void thin (Pattern& p, Gen& g)
    {
        const int len = p.length(), spb = stepsPerBeat (p.stepRate());
        for (int r = 0; r < kKit; ++r)
            for (int s = 0; s < len; ++s)
            {
                const Pos ps = posOf (s, spb);
                if (! p.drums[r][s]) continue;
                const bool keep = (ps.cls == 0 && (ps.beat == 0 || ps.beat == 2) && (r == rFrame || r == rTom || r == rBell || r == rAnvil || r == rHooves))
                               || (ps.cls == 0 && g.roll (0.2));
                if (! keep) { p.drums[r][s] = 0; p.dx[r][s] = 0; }
            }
    }

    // A pattern's length and step: a riff of `bars` bars at this rate.
    inline void shape (Pattern& p, int bars, int rate)
    {
        p.rate = (std::uint8_t) std::clamp (rate, 0, kRates - 1);
        p.len = (std::uint8_t) std::clamp (bars * 4 * stepsPerBeat (p.rate), 1, kMaxSteps);
    }

    //==========================================================================
    // songs: the factory presets' four patterns and chain

    struct Song
    {
        int drum, mel;
        int bars, rate;             // each pattern's length in bars, its step (0 1/8, 1 1/16, 2 1/16T, 3 1/32)
        std::uint32_t seed;
        float cx;                   // complexity
        const char* order;          // the chain, as letters A to D
        int breakMel = -1;          // the break's melody style (-1: the song's)
    };

    // A: the riff. B: it, varied. C: a break (thinner drums, the melody in another style or moved). D: the peak (busier
    // drums, a fill, the melody leaping an octave at the bar's start).
    inline void makeSong (const Song& sg, Bank& b)
    {
        b = Bank();
        Gen g (sg.seed);
        Pattern a; shape (a, sg.bars, sg.rate);
        drums (a, sg.drum, g, sg.cx);
        melody (a, sg.mel, g, sg.cx);
        Pattern pb = a; vary (pb, g, 0.3);
        { Pattern t = pb; melody (t, sg.mel, g, sg.cx); for (int s = 0; s < pb.length(); ++s) if (s % 2 == 1 || g.roll (0.4)) { pb.mel[s] = t.mel[s]; pb.macc[s] = t.macc[s]; pb.mx[s] = t.mx[s]; } }
        Pattern c = a; thin (c, g); melody (c, sg.breakMel >= 0 ? sg.breakMel : (sg.mel == mChant ? mOstinato : mChant), g, sg.cx * 0.6);
        Pattern d = a; drums (d, sg.drum, g, std::min (1.0, sg.cx + 0.35)); melody (d, sg.mel, g, std::min (1.0, sg.cx + 0.3));
        {
            const int spb = stepsPerBeat (d.stepRate());
            for (int s = 0; s < d.length(); ++s) if (d.mel[s] > 0 && posOf (s, spb).cls == 0 && posOf (s, spb).beat == 0) { d.mx[s] = sx::make (sx::chance (d.mx[s]), sx::repeats (d.mx[s]), 1); d.macc[s] = 1; }
        }
        b.p[0] = a; b.p[1] = pb; b.p[2] = c; b.p[3] = d;
        for (auto& x : b.chain) x = -1;
        int n = 0;
        for (const char* o = sg.order; o != nullptr && *o != 0 && n < kChain; ++o) if (*o >= 'A' && *o <= 'D') b.chain[n++] = (std::int8_t) (*o - 'A');
        b.chainOn = n > 1; b.cur = 0;
    }

    // The factory songs (0.5.0): presets 5 on (GurdyParams.h presets(), in the same order).
    inline const Song kSongs[] =
    {
        { dTavern, mRunning, 2, 1, 1000u, 0.7f, "AABACABD", -1 },   // Tavern brawl
        { dRitual, mOstinato, 4, 1, 1037u, 0.5f, "AABACCBD", -1 },   // Dungeon crawl
        { dBattle, mLeaping, 2, 1, 1074u, 0.8f, "AABBCDDD", -1 },   // Boss approaches
        { dSparse, mSteady, 2, 1, 1111u, 0.3f, "AABACABA", -1 },   // Village morning
        { dRitual, mChant, 4, 0, 1148u, 0.6f, "ABACABAD", mOstinato },   // Dragon's lair
        { dEstampie, mCallAnswer, 2, 1, 1185u, 0.55f, "AABACABD", -1 },   // Market square
        { dForge, mOstinato, 2, 1, 1222u, 0.7f, "AABBACDD", -1 },   // Siege engine
        { dProcessional, mCallAnswer, 2, 2, 1259u, 0.5f, "AABACABD", -1 },   // Coronation
        { dProcessional, mChant, 4, 0, 1296u, 0.25f, "AABACABA", mSteady },   // Funeral march
        { dSparse, mLeaping, 2, 1, 1333u, 0.35f, "ABABCABD", -1 },   // Night watch
        { dGallop, mRunning, 2, 1, 1370u, 0.85f, "AABBCDAD", -1 },   // Goblin chase
        { dSparse, mOstinato, 2, 2, 1407u, 0.4f, "AABACABD", mChant },   // Elven grove
        { dReel, mSteady, 2, 2, 1444u, 0.6f, "AABACABD", -1 },   // Harvest dance
        { dReel, mRunning, 2, 1, 1481u, 0.75f, "AABBACAD", -1 },   // Pirate reel
        { dProcessional, mChant, 4, 0, 1518u, 0.2f, "AABACABA", mSteady },   // Monastery
        { dBattle, mOstinato, 2, 1, 1555u, 0.9f, "ABABCDDD", -1 },   // War drums
        { dMarch, mCallAnswer, 2, 1, 1592u, 0.55f, "AABACABD", -1 },   // Victory fanfare
        { dForge, mSteady, 2, 1, 1629u, 0.6f, "AABACABD", -1 },   // Smithy
        { dMarch, mLeaping, 4, 1, 1666u, 0.6f, "AABACABD", -1 },   // Crusade
        { dRitual, mLeaping, 2, 2, 1703u, 0.5f, "ABACABAD", -1 },   // Witch's hut
        { dGallop, mCallAnswer, 4, 1, 1740u, 0.5f, "AABACABD", -1 },   // Caravan
        { dProcessional, mSteady, 4, 1, 1777u, 0.35f, "AABACABA", -1 },   // Throne room
        { dTavern, mLeaping, 2, 1, 1814u, 0.8f, "AABBCABD", -1 },   // Jester
        { dSparse, mChant, 4, 0, 1851u, 0.15f, "AABACABA", mSteady },   // Lullaby
        { dMarch, mRunning, 4, 1, 1888u, 0.6f, "AABACABD", -1 },   // Highland
        { dSparse, mOstinato, 2, 1, 1925u, 0.3f, "ABACABAD", mChant },   // Shrine
        { dBattle, mRunning, 2, 1, 1962u, 0.9f, "AABBCDDD", -1 },   // Arena
        { dRitual, mSteady, 4, 0, 1999u, 0.5f, "AABACABD", -1 },   // Plague cart
        { dTavern, mOstinato, 2, 1, 2036u, 0.65f, "ABABACAD", -1 },   // Bandit camp
        { dEstampie, mSteady, 2, 2, 2073u, 0.5f, "AABACABD", -1 },   // Hall of kings
        { dBattle, mRunning, 2, 3, 2110u, 0.7f, "AABBCDDD", -1 },   // Skirmish
        { dForge, mOstinato, 2, 3, 2147u, 0.5f, "AABACABD", -1 },   // Clockwork tower
    };
    constexpr int kNumSongs = (int) (sizeof (kSongs) / sizeof (kSongs[0]));
}
