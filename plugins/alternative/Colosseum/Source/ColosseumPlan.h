#pragma once

// Colosseum's score: from the settings, the containers and the takes, every sound of one action and the moment it falls on.
// Plain C++, no allocation: the audio thread builds a plan at each trigger, the window builds the same one to draw it, and an
// export builds one per variation. Nothing here depends on what was played before, so the same settings, files, seed and
// take always give the same plan.
//
// Times are in seconds from the FIRST HIT (0). Every sound has an anchor, the point of the file that is put on its time:
// a hit, a step or a shout lines up on its onset, a whoosh on its loudest moment. So a file with silence in front, or a slow
// whoosh, still lands where it should.

#include <algorithm>
#include <cmath>
#include "ColosseumBank.h"

namespace col
{
    constexpr int kMaxEvents = 96, kMaxHits = 12;

    enum class Anchor { onset, peak, begin };

    struct Event
    {
        int lane = 0;
        const Sample* s = nullptr;
        int file = 0;                       // its place in the container
        double t = 0;                       // when the anchor falls, seconds from the first hit
        double at = 0;                      // the anchor, in samples of the file
        double ratio = 1;                   // playback speed from pitch alone (the engine adds the sample rates)
        double glide = 0;                   // semitones a second
        double begin = 0, end = 0;          // when it is heard, seconds from the first hit
        double fadeIn = 0, fadeOut = 0.004; // seconds
        double gain = 1;                    // linear
        double pan = 0, panTo = 0;          // -1 .. 1
        double hp = 0, lp = 0, shelf = 0;   // Hz, Hz, dB (0 = off)
        double drive = 0;                   // 0 .. 1
        double duck = 0;                    // dB under each hit
        double send = 0;                    // to the room
        bool stand = false;                 // a synthesised stand-in
    };

    struct Thump { double t = 0, gain = 0, from = 90, to = 42, decay = 0.2; int lane = lImpact; };

    struct Plan
    {
        Event ev[kMaxEvents]; int n = 0;
        Thump thump[kMaxHits]; int nThumps = 0;
        double hit[kMaxHits] {}; int nHits = 0;   // seconds from the first one
        double hitTime = 0;                 // from the trigger to the first hit
        double windUp = 0;                  // what the action would like that to be
        double squeeze = 1;                 // how much the wind-up was shortened to fit the chosen frame (1 = not)
        double length = 0;                  // from the trigger to the end of the last sound
        int perLane[kLanes] {};             // how many sounds of each container are heard
        int asked[kLanes] {};               // how many the action asks for (each take moves on by this many files)
        bool uses[kLanes] {};               // the action asks for this container (filled or not)
        bool contact = false;               // something is hit (an impact, a step, a spell landing)
        int dropped = 0;                    // sounds that did not fit (never in practice; tests check it)
    };

    // which take each layer plays
    struct Takes { std::uint32_t seed[kLanes] {}, take[kLanes] {}; };
    // an export's own order of files for each container (null: the running order); see ColosseumRender.h
    struct Order { const std::vector<int>* files[kLanes] {}; std::uint32_t base[kLanes] {}; };

    inline double db (double x) { return std::pow (10.0, x / 20.0); }
    inline double st (double x) { return std::pow (2.0, x / 12.0); }

    namespace detail
    {
        struct Opt { double pan = 0, panTo = 0, glide = 0, hold = 0; bool passes = false; };   // passes: moves from pan to panTo

        struct Builder
        {
            const float* v; const Bank& bank; const Takes& takes; const Order* order; Plan& p;
            bool useStand = false;
            double pre = 1, post = 1;       // how the times before and after a hit are stretched
            double w = 0, sp = 0, ag = 0, dist = 0, ar = 0, width = 0, room = 0, make = 0;
            double laneDb[kLanes] {}, lanePitch[kLanes] {}, duckDb[kLanes] {}, lows[kLanes] {};
            int asked[kLanes] {}, m[kLanes] {};
            bool counting = false;          // the first pass only counts how many sounds each container gives

            double rnd (int l, int j, int what) const   // -1 .. 1
            { return 2.0 * unit (mix (mix (takes.seed[l] + 31u * (std::uint32_t) l, takes.take[l]), (std::uint32_t) (j * 16 + what))) - 1.0; }

            const Sample* pick (int l, int j, int& idx, bool& stand) const
            {
                const auto& pool = bank.pool (l, useStand);
                const int n = (int) pool.size(); if (n == 0) return nullptr;
                stand = bank.files[(size_t) l].empty();
                const std::uint32_t per = (std::uint32_t) std::max (1, m[l]);
                const auto* own = order != nullptr ? order->files[l] : nullptr;
                if (own != nullptr && ! own->empty()) idx = (*own)[((takes.take[l] - order->base[l]) * per + (std::uint32_t) j) % own->size()] % n;
                else idx = pickFile (mix (takes.seed[l], 1000u + (std::uint32_t) l), takes.take[l] * per + (std::uint32_t) j, n);
                return pool[(size_t) idx].get();
            }

            // the common part of every sound: its file, pitch, level, tone, room
            bool make_ (int l, double dB, double semis, const Opt& o, Event& e)
            {
                p.uses[l] = true;
                const int j = asked[l]++;
                if (counting || v[pMute + l] > 0.5f) return false;
                e.lane = l; e.s = pick (l, j, e.file, e.stand);
                if (e.s == nullptr || e.s->len < 2 || e.s->peakAbs < 1.0e-5f) return false;
                const double pr = v[pPitRnd + l], vr = v[pVolRnd + l];
                e.ratio = st (std::clamp (semis + lanePitch[l] + v[pPitch + l] + pr * rnd (l, j, 1), -36.0, 36.0));
                double g = dB + laneDb[l] + v[pLev + l] + vr * rnd (l, j, 2) - 16.0 * dist;
                e.gain = db (g) * (v[pMatch] > 0.5f || e.stand ? (double) e.s->gain : 1.0);
                e.glide = o.glide;
                double side = o.pan, to = o.passes ? o.panTo : o.pan;
                e.pan = std::clamp (side * width * (1.0 - 0.6 * dist), -1.0, 1.0);
                e.panTo = std::clamp (to * width * (1.0 - 0.6 * dist), -1.0, 1.0);
                e.hp = lows[l];
                if (dist > 0.005) e.lp = 19000.0 * std::pow (0.085, dist);
                if (l == lReact && ar > 0.35) e.lp = std::min (e.lp > 0 ? e.lp : 20000.0, 12000.0 - 9500.0 * (ar - 0.35));   // behind a visor
                if (l == lImpact) { e.shelf = 9.0 * (ar - 0.3); e.drive = std::max (0.0, 0.15 + 0.5 * ag + 0.2 * w); }
                if (l == lCloth) e.shelf = 5.0 * (ar - 0.3);
                e.duck = duckDb[l];
                e.send = std::clamp (0.5 * room + 0.7 * dist, 0.0, 1.0);
                return true;
            }

            void push (const Event& e)
            {
                if (e.end - e.begin < 0.0005) return;
                if (p.n >= kMaxEvents) { ++p.dropped; return; }
                p.ev[p.n++] = e; ++p.perLane[e.lane];
            }

            // one sound with its anchor `ms` after (or before) a hit
            void add (int l, double hitAt, double ms, Anchor a, double dB, double semis, Opt o = {})
            {
                Event e;
                if (! make_ (l, dB, semis, o, e)) return;
                const double loose = (l == lCloth || l == lVoice || l == lReact) && ms != 0.0 ? 0.008 * rnd (l, asked[l] - 1, 3) : 0.0;
                e.t = hitAt + ms * 0.001 * (ms < 0.0 ? pre : post) + loose + v[pOff + l] * 0.001;
                e.at = a == Anchor::onset ? e.s->onset : a == Anchor::peak ? e.s->peak : e.s->start;
                span (e, o.hold, a == Anchor::onset);
                push (e);
            }

            // when it begins and ends: what comes before the trigger is cut, with a fade
            void span (Event& e, double hold, bool onset)
            {
                const double sec = 1.0 / (e.s->rate * e.ratio);
                e.begin = e.t - std::max (0.0, e.at - e.s->start) * sec;
                e.end = e.t + (e.s->end - e.at) * sec;
                if (hold > 0.0 && e.end > e.begin + hold) { e.end = e.begin + hold; e.fadeOut = std::min (0.25, 0.4 * hold); }
                e.fadeIn = std::min (0.002, 0.8 * std::max (0.0, e.t - e.begin));
                const double first = -p.hitTime;
                // (a hit that falls right on the trigger keeps its own attack; anything cut open in the middle gets at least 2 ms)
                if (e.begin < first) { e.begin = first; e.fadeIn = std::clamp (0.35 * (e.t - first), onset && e.t >= first - 1.0e-9 ? 0.0 : 0.002, 0.04); }
            }

            // a sound that fills the time from t0 to t1: cut to it when it is longer (its end kept if `keepEnd`), laid end over
            // end when it is shorter
            void fill (int l, double t0, double t1, bool keepEnd, double dB, double semis, double in, double out, Opt o = {})
            {
                Event e;
                if (! make_ (l, dB, semis, o, e)) return;
                t0 = std::max (t0 + v[pOff + l] * 0.001, -p.hitTime); t1 += v[pOff + l] * 0.001;
                const double want = t1 - t0; if (want < 0.01) return;
                const double sec = 1.0 / (e.s->rate * e.ratio), whole = (e.s->end - e.s->start) * sec;
                // how much of the file (in seconds at its starting pitch) `want` seconds use up while the pitch glides
                const double c = o.glide * std::log (2.0) / 12.0, need = std::abs (c) < 1.0e-9 ? want : (std::exp (c * want) - 1.0) / c;
                if (whole >= need)
                {
                    e.at = keepEnd ? e.s->end - need / sec : e.s->start;
                    e.t = e.begin = t0; e.end = t1; e.fadeIn = std::min (in, 0.4 * want); e.fadeOut = std::min (out, 0.4 * want);
                    push (e); return;
                }
                const double pan0 = e.pan, pan1 = e.panTo, ratio = e.ratio;
                double at = t0, lap = std::min (in, 0.4 * whole);
                for (int k = 0; k < 24 && at < t1 - 0.005; ++k)
                {
                    Event x = e;
                    x.glide = 0.0; x.ratio = ratio * st (o.glide * (at - t0));
                    const double have = (e.s->end - e.s->start) / (e.s->rate * x.ratio), over = std::min (0.25 * have, 0.25);
                    x.at = e.s->start; x.t = x.begin = at; x.end = std::min (t1, at + have);
                    x.fadeIn = std::min (lap, 0.45 * (x.end - x.begin)); lap = over;
                    x.fadeOut = x.end >= t1 - 1.0e-9 ? std::min (out, 0.45 * (x.end - x.begin)) : over;
                    x.pan = pan0 + (pan1 - pan0) * (at - t0) / want; x.panTo = pan0 + (pan1 - pan0) * (x.end - t0) / want;
                    push (x);
                    if (x.end >= t1 - 1.0e-9) break;
                    at += std::max (have - over, want / 23.0);
                }
            }

            void thump (double at, double amount, int lane)
            {
                // it belongs to a hit: without a sound on that layer there is no thump
                if (counting || p.nThumps >= kMaxHits || v[pMute + lane] > 0.5f || bank.pool (lane, useStand).empty()) return;
                const double a = amount * (1.0 + 0.8 * w) * v[pSub] / 50.0;
                if (a < 0.01) return;
                Thump t; t.t = at + v[pOff + lane] * 0.001; t.lane = lane;
                t.gain = 0.42 * std::min (a, 2.2) * db (std::min (0.0, (double) v[pLev + lane]) - 20.0 * dist);
                t.from = 105.0 * st (-4.0 * w); t.to = 46.0 * st (-3.0 * w); t.decay = 0.11 + 0.10 * std::min (1.6, amount) + 0.08 * std::max (0.0, w);
                p.thump[p.nThumps++] = t;
            }
        };
    }

    // The action itself.
    inline void buildPlan (const float* v, const Bank& bank, const Takes& takes, Plan& p, const Order* order = nullptr)
    {
        const int action = std::clamp ((int) v[pAction], 0, (int) kActions - 1), who = std::clamp ((int) v[pChar], 0, (int) kCharacters - 1), arm = std::clamp ((int) v[pWeapon], 0, (int) kWeapons - 1);
        const Family fam = familyOf (action);

        detail::Builder b { v, bank, takes, order, p };
        b.useStand = v[pStand] > 0.5f;
        b.w = v[pWeight] / 50.0 - 1.0; b.sp = v[pSpeed] / 50.0 - 1.0; b.ag = v[pAggro] / 50.0 - 1.0;
        b.dist = v[pDist] / 100.0; b.ar = v[pArmour] / 100.0; b.width = v[pWidth] / 100.0; b.room = v[pRoom] / 100.0; b.make = v[pMake] / 100.0;

        // ---- the big controls, as pitch and level on each layer and as time ----
        auto lay = [&b] (int l, double dB, double semis) { b.laneDb[l] += dB; b.lanePitch[l] += semis; };
        double time = st (-12.0 * b.sp);                                  // half to twice as fast
        double wind = (1.0 + 0.30 * b.w) * (1.0 - 0.10 * b.ag);
        double subMul = 1.0;
        lay (lCloth, 1.0 * b.w, -1.5 * b.w); lay (lFeet, 3.0 * b.w, -2.5 * b.w); lay (lWhoosh, 1.0 * b.w, -3.0 * b.w); lay (lImpact, 1.5 * b.w, -3.0 * b.w);
        lay (lSpell, 1.5 * b.w, -3.0 * b.w); lay (lCast, 0.5 * b.w, -2.0 * b.w); lay (lCharge, 0.5 * b.w, -2.0 * b.w); lay (lProj, 0.5 * b.w, -2.0 * b.w);
        lay (lTail, 4.0 * b.w, -2.5 * b.w); lay (lVoice, 1.0 * b.w, -0.6 * b.w); lay (lReact, 1.5 * b.w, 0.0); lay (lSweet, 1.0 * b.w, -2.0 * b.w);
        lay (lWhoosh, 0.0, 2.5 * b.sp); lay (lCloth, 0.0, 0.8 * b.sp); lay (lFeet, -1.0 * b.sp, 0.5 * b.sp);
        lay (lVoice, 6.0 * b.ag, 0.8 * b.ag); lay (lReact, 4.0 * b.ag, 0.5 * b.ag); lay (lWhoosh, 2.0 * b.ag, 0.0); lay (lImpact, 1.0 * b.ag, 0.0); lay (lCloth, 1.5 * b.ag, 0.0); lay (lSweet, 1.5 * b.ag, 0.0);
        const double metal = b.ar - 0.3;
        lay (lCloth, 9.0 * metal, 0.0); lay (lImpact, 0.0, 2.0 * metal); lay (lTail, 3.0 * metal, 0.0);
        switch (who)
        {
            case cBrute: time *= 1.0; wind *= 1.28; subMul = 1.35; lay (lCloth, 2, -3); lay (lFeet, 4, -4); lay (lVoice, 2, -4); lay (lWhoosh, 1, -3); lay (lImpact, 1, -2); lay (lTail, 2, -1); break;
            case cRogue: wind *= 0.80; time *= 0.92; subMul = 0.6; lay (lCloth, -4, 2); lay (lFeet, -6, 2); lay (lVoice, -5, 1.5); lay (lWhoosh, -1, 2.5); lay (lImpact, -1, 1.5); lay (lTail, -3, 1); break;
            case cBeast: wind *= 0.92; time *= 0.95; subMul = 1.15; lay (lCloth, -7, -2); lay (lFeet, 1, -3); lay (lVoice, 4, -5); lay (lImpact, 0, -1); break;
            default: break;
        }
        double armSub = 1.0;
        if (fam == fMelee)
            switch (arm)
            {
                case wFists:  lay (lWhoosh, -5, 1.5); lay (lImpact, -1, -2); wind *= 0.9; armSub = 1.05; break;
                case wDagger: lay (lWhoosh, -3, 4); lay (lImpact, -2, 3); lay (lTail, -3, 2); wind *= 0.82; armSub = 0.4; break;
                case wAxe:    lay (lWhoosh, 1, -2.5); lay (lImpact, 1, -1.5); wind *= 1.12; armSub = 1.2; break;
                case wHammer: lay (lWhoosh, 1, -5); lay (lImpact, 2, -4); lay (lTail, 3, -2); wind *= 1.3; armSub = 1.6; break;
                default: break;
            }
        b.pre = time * wind; b.post = std::sqrt (time) * (1.0 + 0.12 * b.w);

        const int count = (int) v[pCount]; const double gapMs = v[pGap];
        auto gap = [&] (double autoMs) { return gapMs > 0.5 ? gapMs * 0.001 : autoMs * 0.001 * time; };

        // ---- how the action is hit: the first hit is 0 ----
        p.nHits = 0; p.hit[p.nHits++] = 0.0;
        double windUp = 0.0, fly = 0.0, holdFor = 0.0;                    // the wind-up in ms before `pre`
        switch (action)
        {
            case aLight:  windUp = 300; break;
            case aHeavy:  windUp = 880; break;
            case aCombo:
            {
                windUp = 300; const int n = count > 0 ? std::clamp (count, 2, 12) : 3; const double g = gap (430);
                for (int i = 1; i < n; ++i) { p.hit[p.nHits] = p.hit[p.nHits - 1] + (i == n - 1 ? 1.55 * g : g); ++p.nHits; }
                break;
            }
            case aBlock:  windUp = 230; break;
            case aMiss:   windUp = 300; break;
            case aWalk: case aRun:
            {
                windUp = 90; const int n = count > 0 ? std::clamp (count, 1, 12) : (action == aWalk ? 4 : 6); const double g = gap (action == aWalk ? 560 : 330);
                for (int i = 1; i < n; ++i) { p.hit[p.nHits] = p.hit[p.nHits - 1] + g; ++p.nHits; }
                break;
            }
            case aJump:   windUp = 180; break;
            case aLand:   windUp = 220; break;
            case aDodge:  windUp = 120; break;
            case aSlide:  windUp = 80; break;
            case aQuick:  windUp = 420; break;
            case aCharged: windUp = 1900; break;
            case aProjectile: windUp = 480; fly = gap (850); break;       // the flight is added below: it is not stretched by the wind-up
            case aBlast:  windUp = 950; break;
            case aBuff:   windUp = 560; break;
            case aChannel: windUp = 240; holdFor = gap (2400); break;
            default: break;
        }
        p.windUp = windUp * 0.001 * b.pre + fly + 0.03;
        p.hitTime = p.windUp; p.squeeze = 1.0;
        const int mode = (int) v[pHitMode];
        if (mode == 1) p.hitTime = v[pHitFrame] / kFps[std::clamp ((int) v[pFps], 0, 8)];
        else if (mode == 2) p.hitTime = v[pHitTime] * 0.001;
        if (p.hitTime < p.windUp) { p.squeeze = std::max (0.0, p.hitTime / p.windUp); b.pre *= p.squeeze; fly *= p.squeeze; }

        // ---- who makes room for the hit ----
        const bool spellHit = fam == fSpell;
        auto heard = [&] (int l) { return ! bank.pool (l, b.useStand).empty() && v[pMute + l] < 0.5f; };
        const bool walks = action == aWalk || action == aRun;
        const bool body = action != aMiss && action != aBuff && action != aChannel && action != aSlide && action != aJump && action != aDodge
                          && (spellHit ? heard (lSpell) || heard (lImpact) : walks ? false : heard (lImpact) || (action == aLand && heard (lFeet)));
        p.contact = body || walks;
        if (body)
        {
            const double k = b.make;
            b.duckDb[lVoice] = 9.0 * k; b.duckDb[lWhoosh] = 9.0 * k; b.duckDb[lCloth] = 10.0 * k; b.duckDb[lReact] = 3.0 * k; b.duckDb[lTail] = 4.0 * k;
            b.duckDb[lCharge] = 9.0 * k; b.duckDb[lCast] = 5.0 * k; b.duckDb[lProj] = 9.0 * k; b.duckDb[lSweet] = 2.0 * k; if (action != aLand) b.duckDb[lFeet] = 5.0 * k;
            b.lows[lVoice] = 140 * k; b.lows[lWhoosh] = 130 * k; b.lows[lCloth] = 220 * k; b.lows[lReact] = 140 * k; b.lows[lTail] = 70 * k;
            b.lows[lCharge] = 90 * k; b.lows[lCast] = 80 * k; b.lows[lProj] = 90 * k; b.lows[lSweet] = 80 * k;
            for (auto& f : b.lows) if (f < 25.0) f = 0.0;
        }
        using A = Anchor; using O = detail::Opt;

        auto score = [&]
        {
            // one weapon swing: whoosh(es) just before the hit
            auto swing = [&] (double at, double dB, double semis, double lead, double side)
            {
                O o; o.passes = true; o.pan = -side; o.panTo = side;
                b.add (lWhoosh, at, -lead, A::peak, dB, semis, o);
                if (who == cBeast) { o.pan = -side * 0.4; b.add (lWhoosh, at, -lead + 34.0, A::peak, dB - 4.0, semis + 1.5, o); }
            };
            auto strike = [&] (double at, double big)       // 0 = a light hit, 1 = a heavy one
            {
                b.add (lImpact, at, 0, A::onset, -1.0 + 3.0 * big, -3.0 * big);
                b.add (lSweet, at, 0, A::onset, -9.0 + 5.0 * big, -1.0 * big);
                b.thump (at, (0.16 + 0.75 * big) * subMul * armSub, lImpact);
            };
            switch (action)
            {
                case aLight:
                    b.add (lCloth, 0, -240, A::onset, -7, 0);
                    b.add (lVoice, 0, -140, A::onset, -5, 0);
                    swing (0, -2, 0, 45, 0.7);
                    strike (0, 0);
                    b.add (lReact, 0, 75, A::onset, -6, 0);
                    b.add (lTail, 0, 25, A::begin, -15, 0, O { 0, 0, 0, 0.7 });
                    b.add (lCloth, 0, 230, A::onset, -13, 1);
                    if (b.ar > 0.5) b.add (lCloth, 0, 40, A::onset, -11, -2);
                    break;

                case aHeavy:
                    // a step into it, a long low swing, the hit, then everything that falls down
                    b.add (lCloth, 0, -800, A::onset, -5, -2);
                    b.add (lFeet, 0, -430, A::onset, -8, -2);
                    b.add (lCloth, 0, -360, A::onset, -8, -1);
                    b.add (lVoice, 0, -260, A::onset, -1, -1);
                    swing (0, 1, -5, 60, 1.0);
                    strike (0, 1);
                    b.add (lReact, 0, 95, A::onset, -2, -1);
                    b.add (lTail, 0, 30, A::begin, -5, -2);
                    b.add (lCloth, 0, 430, A::onset, -9, -1);
                    if (b.ar > 0.5) b.add (lCloth, 0, 55, A::onset, -8, -3);
                    break;

                case aCombo:
                    for (int i = 0; i < p.nHits; ++i)
                    {
                        const bool last = i == p.nHits - 1; const double at = p.hit[i], side = (i & 1) ? -0.8 : 0.8, step = i > 0 ? (p.hit[i] - p.hit[i - 1]) * 1000.0 : 1.0e9;
                        // what comes before a later hit must fit after the one before it
                        auto lead = [&] (double ms) { return -std::min (ms, 0.62 * step / std::max (0.05, b.pre)); };
                        b.add (lCloth, at, lead (last ? 420 : 230), A::onset, last ? -6 : -9, last ? -1 : 0.5 * i);
                        if (last) b.add (lFeet, at, lead (330), A::onset, -9, -1);
                        if (last || i == 0 || (i & 1) == 0) b.add (lVoice, at, lead (last ? 230 : 120), A::onset, last ? -1 : -7, last ? -0.7 : 0.4 * i);
                        swing (at, last ? 1 : -2, last ? -3.5 : 0.7 * i, last ? 55 : 42, side);
                        strike (at, last ? 0.85 : 0.08);
                        b.add (lReact, at, last ? 90 : 70, A::onset, last ? -2 : -9, last ? 0 : 0.5);
                        if (last) { b.add (lTail, at, 30, A::begin, -6, -1); b.add (lCloth, at, 400, A::onset, -10, 0); }
                    }
                    break;

                case aBlock:
                    b.add (lCloth, 0, -190, A::onset, -6, 0);
                    swing (0, -4, 1, 50, -0.8);             // the attacker's
                    b.add (lImpact, 0, 0, A::onset, 2, 2);
                    b.add (lSweet, 0, 0, A::onset, -5, 2);
                    b.thump (0, 0.3 * subMul, lImpact);
                    b.add (lVoice, 0, 28, A::onset, -5, 0);
                    b.add (lTail, 0, 12, A::begin, -8, 2);
                    b.add (lFeet, 0, 95, A::onset, -8, 0);
                    b.add (lCloth, 0, 130, A::onset, -7, -1);
                    b.add (lReact, 0, 290, A::onset, -10, 0);
                    break;

                case aMiss:
                    b.add (lCloth, 0, -230, A::onset, -7, 0);
                    b.add (lVoice, 0, -130, A::onset, -4, 0);
                    swing (0, 2, 0, 0, 1.0);
                    b.add (lCloth, 0, 150, A::onset, -7, -1);
                    b.add (lFeet, 0, 230, A::onset, -7, 0);  // carried past by the swing
                    b.add (lFeet, 0, 420, A::onset, -12, 1);
                    b.add (lVoice, 0, 520, A::onset, -16, -1);
                    break;

                case aWalk: case aRun:
                {
                    const bool run = action == aRun;
                    for (int i = 0; i < p.nHits; ++i)
                    {
                        const double at = p.hit[i], side = (i & 1) ? 0.35 : -0.35;
                        b.add (lFeet, at, 0, A::onset, (run ? 1.0 : -2.0) + ((i & 1) ? -1.2 : 0.0), (i & 1) ? 0.4 : 0.0, O { side, 0, 0, 0 });
                        b.add (lCloth, at, run ? -45 : -70, A::onset, run ? -8 : -12, 0, O { -side * 0.6, 0, 0, 0 });
                        if (b.ar > 0.5) b.add (lCloth, at, 35, A::onset, run ? -9 : -11, -2, O { side, 0, 0, 0 });
                        if (run && i % 3 == 1) b.add (lVoice, at, 60, A::onset, -15, 0);
                        b.thump (at, (run ? 0.22 : 0.10) * subMul, lFeet);
                    }
                    break;
                }

                case aJump:
                    b.add (lCloth, 0, -130, A::onset, -7, -1);
                    b.add (lFeet, 0, 0, A::onset, 0, 0);
                    b.add (lVoice, 0, -15, A::onset, -4, 0.5);
                    b.add (lWhoosh, 0, 150, A::peak, -9, 1);
                    b.add (lCloth, 0, 110, A::onset, -7, 1.5);
                    b.add (lTail, 0, 20, A::begin, -20, 2, O { 0, 0, 0, 0.35 });
                    break;

                case aLand:
                    b.add (lWhoosh, 0, -70, A::peak, -10, -1);
                    b.add (lFeet, 0, 0, A::onset, 3, -2);
                    b.add (lFeet, 0, 42, A::onset, -3, -0.5, O { 0.3, 0, 0, 0 });
                    b.add (lImpact, 0, 0, A::onset, -7, -4);
                    b.add (lCloth, 0, 18, A::onset, -2, -1);
                    b.add (lVoice, 0, 55, A::onset, -6, -1);
                    b.add (lTail, 0, 35, A::begin, -10, 0);
                    b.add (lCloth, 0, 330, A::onset, -10, 0);
                    b.thump (0, 0.55 * subMul, heard (lImpact) ? lImpact : lFeet);
                    break;

                case aDodge:
                    b.add (lCloth, 0, -70, A::onset, -7, 0);
                    b.add (lFeet, 0, 0, A::onset, -2, 1);
                    b.add (lVoice, 0, -30, A::onset, -7, 0.5);
                    b.add (lWhoosh, 0, 90, A::peak, -3, 0, O { -0.8, 0.8, 0, 0, true });
                    b.add (lImpact, 0, 250, A::onset, -14, -4);   // a shoulder on the ground
                    b.add (lCloth, 0, 230, A::onset, -2, -2);
                    b.add (lTail, 0, 250, A::begin, -16, 1, O { 0.4, 0, 0, 0.5 });
                    b.add (lCloth, 0, 410, A::onset, -5, 0);
                    b.add (lFeet, 0, 590, A::onset, -3, 0, O { 0.5, 0, 0, 0 });
                    b.thump (0.25 * b.post, 0.25 * subMul, lImpact);
                    break;

                case aSlide:
                {
                    const double len = gap (800);
                    b.add (lFeet, 0, 0, A::onset, 0, -1);
                    b.add (lCloth, 0, -20, A::onset, -4, 0);
                    b.add (lVoice, 0, -25, A::onset, -9, 0);
                    b.fill (lTail, 0.015, len, false, -5, 1, 0.02, 0.35, O { -0.6, 0.6, -3.0 / std::max (0.2, len), 0, true });
                    b.add (lWhoosh, 0, 130, A::peak, -8, -1, O { -0.7, 0.7, 0, 0, true });
                    b.add (lCloth, 0.5 * len, 0, A::onset, -7, -1);
                    b.add (lFeet, len, 0, A::onset, -5, 0, O { 0.5, 0, 0, 0 });
                    b.add (lCloth, len, 60, A::onset, -8, 1);
                    break;
                }

                case aQuick:
                    b.add (lCloth, 0, -330, A::onset, -10, 1);
                    b.add (lVoice, 0, -210, A::onset, -5, 0);
                    b.fill (lCharge, -0.39 * b.pre, -0.11 * b.pre, true, -8, 3, 0.05, 0.03);
                    b.add (lCast, 0, -130, A::onset, -1, 1);
                    b.add (lWhoosh, 0, -60, A::peak, -8, 2, O { -0.6, 0.6, 0, 0, true });
                    b.add (lSpell, 0, 0, A::onset, 0, 1);
                    b.add (lImpact, 0, 0, A::onset, -8, 0);
                    b.add (lSweet, 0, 0, A::onset, -9, 1);
                    b.add (lReact, 0, 80, A::onset, -7, 0);
                    b.add (lTail, 0, 25, A::begin, -14, 1, O { 0, 0, 0, 0.8 });
                    b.thump (0, 0.3 * subMul, heard (lSpell) ? lSpell : lImpact);
                    break;

                case aCharged:
                    b.add (lCloth, 0, -1820, A::onset, -8, -1);
                    b.fill (lCharge, -1.85 * b.pre, -0.24 * b.pre, true, 0, -1, 0.35, 0.03, O { 0, 0, 1.2, 0 });
                    b.add (lFeet, 0, -620, A::onset, -11, -2);
                    b.add (lVoice, 0, -330, A::onset, 0, -0.5);
                    b.add (lCast, 0, -250, A::onset, 2, -2);
                    b.add (lWhoosh, 0, -110, A::peak, -4, -4, O { -0.8, 0.8, 0, 0, true });
                    b.add (lSpell, 0, 0, A::onset, 3, -3);
                    b.add (lImpact, 0, 0, A::onset, -4, -3);
                    b.add (lSweet, 0, 0, A::onset, -4, -1);
                    b.add (lReact, 0, 110, A::onset, -3, -0.5);
                    b.add (lTail, 0, 35, A::begin, -4, -2);
                    b.thump (0, 0.95 * subMul, heard (lSpell) ? lSpell : lImpact);
                    break;

                case aProjectile:
                    b.add (lCloth, -fly, -400, A::onset, -10, 0);
                    b.fill (lCharge, -fly - 0.45 * b.pre, -fly, true, -5, 1, 0.12, 0.03);
                    b.add (lVoice, -fly, -90, A::onset, -3, 0);
                    b.add (lCast, -fly, 0, A::onset, 0, 0);
                    b.fill (lProj, -fly + 0.01, 0.0, false, -4, 1.5, 0.03, 0.035, O { -0.7, 0.4, fly > 0.05 ? -3.5 / fly : 0.0, 0, true });
                    b.add (lWhoosh, 0, -70, A::peak, -7, -1, O { -0.5, 0.5, 0, 0, true });
                    b.add (lSpell, 0, 0, A::onset, 2, -1);
                    b.add (lImpact, 0, 0, A::onset, -5, -1);
                    b.add (lSweet, 0, 0, A::onset, -6, 0);
                    b.add (lReact, 0, 95, A::onset, -5, 0);
                    b.add (lTail, 0, 30, A::begin, -7, 0);
                    b.thump (0, 0.65 * subMul, heard (lSpell) ? lSpell : lImpact);
                    break;

                case aBlast:
                    b.add (lCloth, 0, -920, A::onset, -9, -1);
                    b.fill (lCharge, -0.92 * b.pre, -0.06 * b.pre, true, -2, -1, 0.2, 0.02, O { 0, 0, 2.0, 0 });
                    b.add (lVoice, 0, -420, A::onset, 0, 0);
                    b.add (lCast, 0, -75, A::onset, -2, -1);
                    b.add (lSpell, 0, 0, A::onset, 3, -2);
                    b.add (lImpact, 0, 0, A::onset, -4, -3);
                    b.add (lSweet, 0, 0, A::onset, -5, -2);
                    for (int i = 0; i < 3; ++i)             // it runs outwards
                        b.add (lSpell, 0, 95.0 + 125.0 * i, A::onset, -7.0 - 2.5 * i, 1.0 + 1.3 * i, O { (i & 1) ? 1.0 : -1.0, 0, 0, 0 });
                    b.add (lReact, 0, 120, A::onset, -4, 0, O { -0.6, 0, 0, 0 });
                    b.add (lReact, 0, 235, A::onset, -7, 1, O { 0.8, 0, 0, 0 });
                    b.add (lTail, 0, 35, A::begin, -3, -2);
                    b.add (lTail, 0, 260, A::begin, -9, 1, O { 0.7, 0, 0, 0 });
                    b.thump (0, 1.15 * subMul, heard (lSpell) ? lSpell : lImpact);
                    break;

                case aBuff:
                    b.add (lCloth, 0, -480, A::onset, -11, 0);
                    b.fill (lCharge, -0.53 * b.pre, 0.0, true, -4, 0, 0.18, 0.05, O { 0, 0, 2.0, 0 });
                    b.add (lVoice, 0, -60, A::onset, -7, 0);
                    b.add (lWhoosh, 0, -20, A::peak, -11, 0, O { -0.6, 0.6, 0, 0, true });
                    b.add (lCast, 0, 0, A::onset, 0, 0);
                    b.add (lSweet, 0, 45, A::onset, -6, 0, O { -0.5, 0, 0, 0 });
                    b.add (lSweet, 0, 270, A::onset, -8, 4, O { 0.6, 0, 0, 0 });
                    b.add (lSweet, 0, 500, A::onset, -10, 7, O { -0.7, 0, 0, 0 });
                    b.add (lTail, 0, 60, A::begin, -9, 0);
                    b.thump (0, 0.3 * subMul, lCast);
                    break;

                case aChannel:
                    b.add (lCloth, 0, -190, A::onset, -9, 0);
                    b.add (lVoice, 0, -40, A::onset, -4, 0);
                    b.fill (lCharge, -0.22 * b.pre, holdFor, false, -10, 0, 0.12, 0.25);
                    b.add (lCast, 0, 0, A::onset, 0, 0);
                    b.fill (lProj, 0.02, holdFor, false, -3, 0, 0.09, 0.18, O { -0.25, 0.25, 0, 0, true });
                    for (int i = 0; i < 3; ++i) b.add (lSweet, (0.22 + 0.27 * i) * holdFor, 0, A::onset, -11, 1.5 * i, O { (i & 1) ? 0.8 : -0.8, 0, 0, 0 });
                    b.add (lWhoosh, holdFor, 0, A::peak, -8, -2, O { -0.5, 0.5, 0, 0, true });
                    b.add (lTail, holdFor, -30, A::begin, -9, 0);
                    b.thump (0, 0.3 * subMul, lCast);
                    break;
                default: break;
            }
        };

        // twice: first to know how many sounds each container gives to one take, then for real
        p.n = p.nThumps = p.dropped = 0; for (int l = 0; l < kLanes; ++l) { p.perLane[l] = 0; p.uses[l] = false; }
        b.counting = true; score();
        for (int l = 0; l < kLanes; ++l) { b.m[l] = p.asked[l] = b.asked[l]; b.asked[l] = 0; }
        b.counting = false; score();

        p.length = p.hitTime;
        for (int i = 0; i < p.n; ++i) p.length = std::max (p.length, p.hitTime + p.ev[i].end);
        for (int i = 0; i < p.nThumps; ++i) p.length = std::max (p.length, p.hitTime + p.thump[i].t + 5.0 * p.thump[i].decay);
    }

}
