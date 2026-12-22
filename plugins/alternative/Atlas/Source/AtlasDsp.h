#pragma once

// Atlas engine (plain C++, no JUCE): a scene of rooms, doors, objects, sound sources and a listener who can walk, rendered the way a game engine
// renders it. (There was a version B; it was retired on 2026-11-20 and everything it had is here.) What the reverb audit asked for (docs/REVERB_AUDIT_2.md):
//   * the two best routes through the doors are blended (no jump when two ways are nearly as loud), and the sound goes straight through an opening where the
//     line crosses it and round the nearest jamb where it does not (first-order edge path);
//   * objects (boxes with a material) in rooms and outdoors stop sound by the material and bend it round their corners;
//   * early echoes to order 3 (the sixteen strongest), a share of each scattered by the roughness of the material;
//   * every room's tail starts and builds up at times that follow the room (Auto Timing); the reverb heard through a door has two channels (a width);
//   * the outdoors has an air of its own (Hollow's exterior tail: courtyard, canyon, forest, open air), heard outside and through doors from inside;
//   * openings have a height; gains, tones and places follow a change over the Smoothing time (30 ms) and not in 1.3 ms.
// Voices: a delayed read of a source (or of a room's reverb), a gain, a low-pass, a place (an azimuth turned into a pan by the kit's Spatial), and optionally a scattered second read.
// Test: tests/atlas_test.cpp (synthetic noise and sines only).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AtlasGeo.h"
#include "../../../standalones/Hollow/Source/HollowDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace atl
{
    constexpr int kCtl = 64;                         // control period (samples)
    constexpr int kEarly = 16, kEchoes = 3;
    constexpr int kVoicesPerSource = 2 + kEarly + kEchoes + 1;   // direct, wall, early, echoes, the second route
    constexpr int kRN = kRooms + 1;                  // the rooms and the outdoors
    constexpr int kVoices = kSources * kVoicesPerSource + 2 * kRN;
    constexpr int kHollowBlock = 32;
    constexpr double kMaxDelayRate = 0.3;            // the most a voice's delay may change per sample (see setVoice)

    class Dsp
    {
    public:
        struct SourceView { float x = 0, y = 0, z = 0; int room = kOutside; float meterDb = -120; float distance = 0; float directDb = -120; int hops = 0; bool through = false; bool active = false; };
        struct View
        {
            float lisX = 0, lisY = 0, heading = 0, speed = 0;
            int lisRoom = kOutside;
            float pathTime = 0, pathLength = 0;
            bool walking = false;
            SourceView src[kSources];
            float roomWeight[kRN] = {};
            float outPeakDb[8] = {};
            float voices = 0;
        };

        Dsp() { st = std::make_unique<State>(); }
        Dsp (const Dsp& o) : sr (o.sr) { st = std::make_unique<State>(); if (sr > 0.0) prepare (sr); }
        Dsp& operator= (const Dsp& o) { if (this != &o) { if (prepared) reset(); } return *this; }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ringLen = 1; while ((double) ringLen < 2.4 * sr) ringLen <<= 1; ringMask = ringLen - 1;
            for (auto& r : st->srcRing) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRingL) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRingR) r.assign ((size_t) ringLen, 0.0f);
            spatial.prepare (sr); spatial.setMode (mode);
            limiter.prepare (sr);
            for (int r = 0; r < kRN; ++r) st->hollow[r].prepare (sr, kHollowBlock);
            st->v.fill (-1.0e9f); dirty = true; prepared = true;
            st->imgHash.assign ((size_t) kSources * 7 * 7 * 7, 0.0);
            for (int s = 0; s < kSources; ++s) for (int nx = -3; nx <= 3; ++nx) for (int ny = -3; ny <= 3; ++ny) for (int nz = -3; nz <= 3; ++nz)
                st->imgHash[(size_t) (((s * 7 + nx + 3) * 7 + ny + 3) * 7 + nz + 3)] = std::sin ((double) (uint32_t) ((uint32_t) (nx + 4) * 73856093u ^ (uint32_t) (ny + 4) * 19349663u ^ (uint32_t) (nz + 4) * 83492791u ^ (uint32_t) s * 7919u));   // a fixed sign and delay per image
            kScatterLp = 1.0 - std::exp (-2.0 * geo::kPi * 3000.0 / sr);
            reset();
        }
        void reset()
        {
            for (auto& r : st->srcRing) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRingL) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRingR) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& vo : st->voice) vo = Voice();
            for (int r = 0; r < kRN; ++r) { st->hollow[r].reset(); st->hollowIn[(size_t) r].fill (0.0f); st->roomOut[(size_t) r].fill (0.0f); st->wDiffuse[r] = 0.0; st->hollowKey[(size_t) r].fill (-1.0e9f); }
            st->hollowFill = 0; st->wpos = 0; st->ctl = 0; st->pathT = 0.0; st->haveHeading = false;
            st->lisX = st->lisY = 0.0; st->first = true; st->geomChanged = true;
            st->heading = 0.0; st->velHeading = 0.0; st->speed = 0.0; st->pathU = 0.0; st->walking = false; st->sinceHost = 0; st->soundingNow = 0;   // 1.17.1: the heading and the walking state were kept, so a reset scene turned its head from where the last run left it
            for (auto& pk : st->peak) pk = 0.0;
            for (auto& m : st->meter) m = 0.0;
            limiter.reset(); outG = tOut; inP = outP = 0.0; klG = 1.0;
            mixG = tMix; duck = duckT = 1.0; alignKnown = snapDelays = false;
            for (auto& z : st->feedZ) z = 0.0;
            st->v.fill (-1.0e9f); dirty = true;   // 2026-12-14 audit: the voices are cleared above, so their targets must be worked out again (reset() did not equal a fresh instance)
            st->bus.n = spatial.channels(); st->bus.clear();
        }
        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void regenerate (unsigned int) {}
        void command (int c) { if (c == 0) { st->pathT = 0.0; } }
        void setOutput (sk::OutMode m, double lfe) { if (m != mode) { mode = m; spatial.setMode (m); st->bus.n = spatial.channels(); for (auto& vo : st->voice) vo.cOk = false; } spatial.setLfe (lfe); }
        void setTransport (double, double, bool playing) { transportPlaying = playing; haveTransport = true; }
        void setPlayhead (long long samplePos, bool valid) { hostPos = samplePos; hostValid = valid; if (st) st->sinceHost = 0; }

        void setParams (const float* in)
        {
            // 1.17.1: a NaN or infinite value (a broken automation lane or a bad session) is replaced by the parameter's default; a NaN used to reach the heading,
            // which is smoothed from its own last value and so stayed NaN for good, and made every call look like a change (NaN != NaN)
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
            {
                const float x = std::isfinite (in[i]) ? in[i] : params()[i].def;
                if (x != st->v[(size_t) i]) { changed = true; st->v[(size_t) i] = x; }
            }
            if (! changed && ! dirty) return;
            dirty = false;
            const float* v = st->v.data();
            st->world.read (v);
            tOut = std::pow (10.0, v[pOutput] / 20.0); limiter.setCeiling (std::pow (10.0, v[pCeiling] / 20.0)); keepLevel = v[pKeepLevel] > 0.5f;
            tMix = v[pMix] >= kMixFull ? 1.0 : std::clamp ((double) v[pMix] * 0.01, 0.0, 1.0);
            kS = 1.0 - std::exp (-1.0 / (std::max (0.002, (double) v[pSmooth] * 0.001) * (sr > 0 ? sr : 48000.0)));
            st->geomChanged = true;
        }

        //======================================================================
        inline void processMulti (const double* in, int numIn, double* out)
        {
            auto& S = *st;
            const int n = std::min (numIn, (int) kSources);
            S.numIn = n;
            ++S.sinceHost;
            for (int s = 0; s < kSources; ++s)
            {
                const double x = s < n ? in[s] : 0.0;
                S.srcRing[(size_t) s][(size_t) S.wpos] = (float) x;
                S.meter[(size_t) s] = std::max (std::abs (x), S.meter[(size_t) s] * 0.9997);
                if (S.srcOn[s])
                {
                    const int node = S.srcRoom[s] >= 0 && S.srcRoom[s] < kRooms ? S.srcRoom[s] : kOutside;
                    // 1.18.0: a focused source puts less sound into the room in all, and less of the highs (Focus 0: exactly what it was)
                    double xr = x;
                    if (S.feedG[s] < 1.0) { S.feedZ[s] += (x - S.feedZ[s]) * S.feedLp[s]; xr = S.feedZ[s] * S.feedG[s]; }
                    if (S.roomOn[node]) S.hollowIn[(size_t) node][(size_t) S.hollowFill] += (float) (xr * S.srcLin[s]);
                }
            }
            if (--S.ctl <= 0) { S.ctl = kCtl; control(); }

            S.bus.clear();
            const int nv = S.bus.n;
            int sounding = 0;
            for (int i = 0; i < kVoices; ++i)
            {
                Voice& vo = S.voice[(size_t) i];
                if (! vo.live) continue;
                vo.d += vo.dStep;
                vo.g += (vo.gT - vo.g) * kS; vo.lp += (vo.lpT - vo.lp) * kS; vo.mS += (vo.mST - vo.mS) * kS; vo.sS += (vo.sST - vo.sS) * kS;
                double y = vo.mS * readRing (vo, vo.d);
                if (vo.sS != 0.0) { vo.z3 += (readRing (vo, vo.d + vo.sD) - vo.z3) * kScatterLp; y += vo.sS * vo.z3; }
                vo.z1 += (y - vo.z1) * vo.lp; vo.z2 += (vo.z1 - vo.z2) * vo.lp; y = vo.z2 * vo.g;
                for (int k = 0; k < nv; ++k) { vo.pan.g[k] += (vo.panT.g[k] - vo.pan.g[k]) * kS; S.bus.v[k] += y * vo.pan.g[k]; }
                if (vo.g > 1.0e-5) ++sounding;
                if (vo.dying && vo.g < 1.0e-6) { vo.live = false; vo.dying = false; }
            }
            S.soundingNow = sounding;
            if (duck != duckT) duck = duckT > duck ? std::min (duckT, duck + 1.0 / (0.012 * sr)) : std::max (duckT, duck - 1.0 / (0.012 * sr));
            if (duck < 1.0) S.bus.scaleAll (duck);   // the voices dip while their delays change at once (see control(): Mix crossing 100)

            // the rooms' and the outdoors' reverb: collected in blocks, one block late; two channels for a door (left-ish and right-ish)
            const int hb = S.hollowFill;
            for (int r = 0; r < kRN; ++r)
            {
                if (! S.roomOn[r]) continue;
                const auto& ro = S.roomOut[(size_t) r];
                const double l = (ro[(size_t) hb] + 0.707 * ro[(size_t) (2 * kHollowBlock + hb)] + ro[(size_t) (4 * kHollowBlock + hb)] + ro[(size_t) (6 * kHollowBlock + hb)]) * 0.378;
                const double rr = (ro[(size_t) (kHollowBlock + hb)] + 0.707 * ro[(size_t) (2 * kHollowBlock + hb)] + ro[(size_t) (5 * kHollowBlock + hb)] + ro[(size_t) (7 * kHollowBlock + hb)]) * 0.378;
                S.roomRingL[(size_t) r][(size_t) S.wpos] = (float) l; S.roomRingR[(size_t) r][(size_t) S.wpos] = (float) rr;
            }
            double hv[8] = {};
            for (int r = 0; r < kRN; ++r)
            {
                if (! S.roomOn[r]) continue;
                S.wDiffuse[r] += (S.wDiffuseT[r] - S.wDiffuse[r]) * 0.002;
                if (S.wDiffuse[r] < 1.0e-5) continue;
                for (int c = 0; c < 8; ++c) hv[c] += S.roomOut[(size_t) r][(size_t) (c * kHollowBlock + hb)] * S.wDiffuse[r];
            }
            if (++S.hollowFill >= kHollowBlock)
            {
                S.hollowFill = 0;
                for (int r = 0; r < kRN; ++r)
                {
                    if (! S.roomOn[r]) { S.hollowIn[(size_t) r].fill (0.0f); continue; }
                    float* o[8]; for (int c = 0; c < 8; ++c) o[c] = S.roomOut[(size_t) r].data() + (size_t) (c * kHollowBlock);
                    S.hollow[r].process (S.hollowIn[(size_t) r].data(), nullptr, o, kHollowBlock);
                    S.hollowIn[(size_t) r].fill (0.0f);
                }
            }
            // the dry track for Mix: one sample back, where a direct sound with no travel time reads the ring too, so the two add in step
            double dry[8] = {};
            const bool mixing = mixG < 1.0 || tMix < 1.0;
            if (mixing) for (int c = 0; c < n; ++c) dry[c] = S.srcRing[(size_t) c][(size_t) ((S.wpos - 1) & ringMask)];
            S.wpos = (S.wpos + 1) & ringMask;

            double o8[8];
            spatial.render (S.bus, o8);
            foldReverb (hv, o8);
            outG += (tOut - outG) * 0.002;
            if (keepLevel)
            {
                // never louder than what went in (1.7.0): compare the power of the sources (with their Level) with the power coming out, 150 ms windows;
                // the gain only ever turns down, quickly, and comes back slowly. Quiet input holds it, so a tail is not eaten.
                double pi = 0.0, po = 0.0;
                for (int s = 0; s < kSources; ++s) if (S.srcOn[s]) { const double x = (double) S.srcRing[(size_t) s][(size_t) ((S.wpos - 1) & ringMask)] * S.srcLin[s]; pi += x * x; }
                for (int c = 0; c < 8; ++c) po += o8[c] * o8[c];
                const double a = 1.0 / (0.15 * sr);
                inP += (pi - inP) * a; outP += (po - outP) * a;
                if (inP > 1.0e-9 && outP > 1.0e-12)
                {
                    const double target = std::min (1.0, std::sqrt (inP / outP));
                    klG += (target - klG) * (target < klG ? 1.0 / (0.02 * sr) : 1.0 / (1.0 * sr));
                }
                else klG += (1.0 - klG) * (1.0 / (4.0 * sr));
            }
            else klG += (1.0 - klG) * 0.002;
            for (int c = 0; c < 8; ++c) o8[c] *= outG * klG;
            if (mixing)
            {
                mixG += (tMix - mixG) * (1.0 / (0.015 * sr));
                if (std::abs (tMix - mixG) < 1.0e-5) mixG = tMix;
                double d8[8]; dryToOut (dry, n, d8);
                for (int c = 0; c < 8; ++c) o8[c] = o8[c] * mixG + d8[c] * outG * (1.0 - mixG);
            }
            limiter.process (o8, 8);
            for (int c = 0; c < 8; ++c) { out[c] = o8[c]; S.peak[(size_t) c] = std::max (std::abs (o8[c]), S.peak[(size_t) c] * 0.99995); }
        }

        void fillView (View& vw) const
        {
            const auto& S = *st;
            vw.lisX = (float) S.lisX; vw.lisY = (float) S.lisY; vw.heading = (float) S.heading; vw.speed = (float) S.speed; vw.lisRoom = S.lisRoom;
            vw.pathTime = (float) S.pathU; vw.pathLength = (float) S.pathDur; vw.walking = S.walking;
            for (int s = 0; s < kSources; ++s)
            {
                auto& o = vw.src[s]; o.x = (float) S.srcX[s]; o.y = (float) S.srcY[s]; o.z = (float) S.srcZ[s]; o.room = S.srcRoom[s];
                o.meterDb = (float) (20.0 * std::log10 (S.meter[(size_t) s] + 1.0e-9)); o.distance = (float) S.srcDist[s]; o.directDb = (float) S.srcDirectDb[s]; o.hops = S.srcHops[s];
                o.through = S.srcThrough[s]; o.active = S.srcOn[s] && s < S.numIn;
            }
            for (int r = 0; r < kRN; ++r) vw.roomWeight[r] = (float) S.wDiffuse[r];
            for (int c = 0; c < 8; ++c) vw.outPeakDb[c] = (float) (20.0 * std::log10 (S.peak[(size_t) c] + 1.0e-9));
            vw.voices = (float) S.soundingNow;
        }

    private:
        struct Voice
        {
            bool live = false, dying = false;
            int kind = 0, idx = 0;                  // kind 0: a source's ring; 1: a room's left channel; 2: its right
            double d = 0.0, dStep = 0.0, g = 0.0, gT = 0.0, lp = 1.0, lpT = 1.0, z1 = 0.0, z2 = 0.0, z3 = 0.0;
            double mS = 1.0, mST = 1.0, sS = 0.0, sST = 0.0, sD = 0.0;   // the mirrored share and the scattered share of an echo, and how much later the scattered part comes
            sk::Pan pan {}, panT {};
            bool cOk = false; double cIfc = 0.0, cLp = 1.0, cAz = 0.0; sk::Pan cPan {};   // what setVoice worked out last time for the same tone and direction (a voice that stands still costs no exp, sin or pan law)
        };

        struct Beam { double focus = 0.0, ax = 0.0, ay = -1.0; };   // an aimed source: how focused, and the way it points on the plan

        struct State
        {
            double velHeading = 0.0;
            std::array<float, kNumParams> v {};
            geo::World world;
            std::array<std::vector<float>, kSources> srcRing;
            std::array<std::vector<float>, kRN> roomRingL, roomRingR;
            hollow::Engine hollow[kRN];
            std::array<std::array<float, kHollowBlock>, kRN> hollowIn {};
            std::array<std::array<float, 8 * kHollowBlock>, kRN> roomOut {};
            std::array<std::array<float, 14>, kRN> hollowKey {};
            std::array<Voice, kVoices> voice;
            Beam beam[kSources];
            double feedG[kSources] = { 1, 1, 1, 1, 1, 1, 1, 1 }, feedLp[kSources] = {}, feedZ[kSources] = {};
            double srcX[kSources] = {}, srcY[kSources] = {}, srcZ[kSources] = {}, srcLin[kSources] = {}, srcDist[kSources] = {}, srcDirectDb[kSources] = {};
            int srcRoom[kSources] = {}, srcHops[kSources] = {};
            bool srcOn[kSources] = {}, srcThrough[kSources] = {};
            bool roomOn[kRN] = {};
            double wDiffuse[kRN] = {}, wDiffuseT[kRN] = {};
            double lisX = 0, lisY = 0, lisZ = 1.7, heading = 0, speed = 0, pathT = 0, pathU = 0, pathDur = 0;
            int lisRoom = kOutside; bool walking = false, haveHeading = false, first = true, geomChanged = true;
            sk::Bus bus;
            // 2026-12-22 (CPU): per-room surface tables worked out once per control step (not once per source) and the fixed sign / delay hash of every image (a constant)
            struct RoomSurf { bool valid = false; sk::room::PhysSurface surf[6] {}; float rough[6] {}; double rpow[6][4] {}; };
            RoomSurf roomSurf[kRooms];
            std::vector<double> imgHash;
            int wpos = 0, ctl = 0, hollowFill = 0, numIn = 2, soundingNow = 0;
            long long sinceHost = 0;
            double peak[8] = {}, meter[kSources] = {};
        };

        //----------------------------------------------------------------------
        inline double readRing (const Voice& vo, double delay) const
        {
            const auto& ring = vo.kind == 0 ? st->srcRing[(size_t) vo.idx] : (vo.kind == 1 ? st->roomRingL[(size_t) vo.idx] : st->roomRingR[(size_t) vo.idx]);
            const double dd = std::max (1.0, delay);
            const double pos = (double) st->wpos - dd;
            double fl = (double) (long long) pos; if (fl > pos) fl -= 1.0; const double f = pos - fl;   // (floor, without the library call: this runs for every voice at every sample)
            const int i1 = (int) fl & ringMask, i0 = (i1 - 1) & ringMask, i2 = (i1 + 1) & ringMask, i3 = (i1 + 2) & ringMask;
            const double y0 = ring[(size_t) i0], y1 = ring[(size_t) i1], y2 = ring[(size_t) i2], y3 = ring[(size_t) i3];
            const double c0 = y1, c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + c0;
        }

        void foldReverb (const double* h, double* o) const
        {
            switch (mode)
            {
                case sk::OutMode::surround71: for (int c = 0; c < 8; ++c) if (c != 3) o[c] += h[c]; break;
                case sk::OutMode::surround51: o[0] += h[0]; o[1] += h[1]; o[2] += h[2]; o[4] += 0.7071 * (h[4] + h[6]); o[5] += 0.7071 * (h[5] + h[7]); break;
                default: o[0] += h[0] + 0.5 * h[2] + 0.6 * h[4] + 0.45 * h[6]; o[1] += h[1] + 0.5 * h[2] + 0.6 * h[5] + 0.45 * h[7]; break;
            }
        }

        // the track's own channels (kit order) on the output's speakers: the same speaker where there is one, folded where there is not
        void dryToOut (const double* d, int n, double* o) const
        {
            for (int c = 0; c < 8; ++c) o[c] = 0.0;
            if (n <= 1) { o[0] = o[1] = d[0]; return; }
            switch (mode)
            {
                case sk::OutMode::surround71: for (int c = 0; c < 8; ++c) o[c] = d[c]; break;
                case sk::OutMode::surround51:
                    for (int c = 0; c < 6; ++c) o[c] = d[c];
                    if (n > 6) { o[4] = 0.7071 * (d[4] + d[6]); o[5] = 0.7071 * (d[5] + d[7]); }
                    break;
                default: o[0] = d[0] + 0.7071 * (d[2] + d[4] + d[6]); o[1] = d[1] + 0.7071 * (d[2] + d[5] + d[7]); break;
            }
        }

        // ---- aimed sources (1.18.0) -----------------------------------------------------------------------------------
        // A source with a Focus beams its sound along its aim. t is 0 on the axis and 1 straight behind: the loss is 12 dB x Focus x t, and the highs go
        // sooner (a low-pass from 20 kHz on the axis to 1.2 kHz behind at full Focus), as with a voice or a loudspeaker. (dx, dy, dz) is the way the sound
        // LEAVES the source. Focus 0 returns nothing at all, so a scene without it renders exactly as before.
        static void beam (const Beam& b, double dx, double dy, double dz, double& g, double& ifc)
        {
            if (b.focus <= 0.0) return;
            const double len = std::sqrt (dx * dx + dy * dy + dz * dz);
            const double c = (dx * b.ax + dy * b.ay) / std::max (len, 0.3);   // (closer than 30 cm the way it points fades out: no jump when you walk through a source)
            const double ft = b.focus * 0.5 * (1.0 - std::clamp (c, -1.0, 1.0));
            g *= std::pow (10.0, -12.0 * ft / 20.0);
            ifc += ft * ft * ft * (1.0 / (1200.0 * 1200.0) - 1.0 / (20000.0 * 20000.0));
        }

        // ---- the voices ---------------------------------------------------------------------------------------------
        void setVoice (int i, bool on, int kind, int idx, double delay, double gain, double ifc, double az, double scatter = 0.0, double scatterDelay = 0.0)
        {
            Voice& vo = st->voice[(size_t) i];
            if (! on || std::abs (gain) < 1.0e-6)
            {
                if (vo.live && ! vo.dying) { vo.dying = true; vo.gT = 0.0; vo.dStep = 0.0; }
                return;
            }
            double lpT; sk::Pan tgt;
            if (vo.cOk && vo.cIfc == ifc && vo.cAz == az) { lpT = vo.cLp; tgt = vo.cPan; }
            else
            {
                const double fc = ifc > 1.0 / (15000.0 * 15000.0) ? 1.0 / std::sqrt (ifc) : 0.0;
                lpT = fc > 0.0 ? 1.0 - std::exp (-2.0 * geo::kPi * fc / sr) : 1.0;
                spatial.placePan (tgt, az, 0.0, std::clamp (std::sin (az), -1.0, 1.0));
            }
            if (! vo.live)
            {
                vo = Voice(); vo.live = true; vo.d = delay; vo.g = 0.0; vo.lp = lpT; vo.pan = tgt;
            }
            vo.cOk = true; vo.cIfc = ifc; vo.cAz = az; vo.cLp = lpT; vo.cPan = tgt;
            vo.dying = false; vo.kind = kind; vo.idx = idx;
            vo.gT = gain; vo.lpT = lpT; vo.panT = tgt;
            const double s = std::clamp (std::abs (scatter), 0.0, 0.95);
            vo.mST = std::sqrt (1.0 - s * s); vo.sST = scatter < 0.0 ? -s : s; vo.sD = scatterDelay;
            double dStep = (delay - vo.d) / (double) kCtl;
            // 1.17.1: a delay that has to move far in one control step (a listener or source jump, Doppler switched on, a preset) used to be crossed at up to
            // hundreds of samples per sample: a zipper of backwards and fast-forward reading (a Doppler of many times the speed of sound). The rate is limited to
            // 0.3 samples per sample (about 100 m/s: up to 1.3 times the pitch); walking, cars and anything under that are bit for bit as before.
            dStep = std::clamp (dStep, -kMaxDelayRate, kMaxDelayRate);
            if (! doppler) dStep = std::clamp (dStep, -0.002, 0.002);   // no pitch shift: a delay that moves, moves slowly
            if (snapDelays) { vo.d = delay; dStep = 0.0; }
            vo.dStep = dStep;
        }

        double distGain (double L) const
        {
            const auto& v = st->v;
            const double ref = v[pRefDist], maxD = v[pMaxDist];
            const double ratio = ref / std::max (L, ref);
            double g = v[pRolloff] == 1.0f ? ratio : std::pow (ratio, (double) v[pRolloff]);   // (pow (x, 1) is x exactly: Rolloff 1 is the usual case)
            if (L > maxD) g *= std::max (0.0, 1.0 - (L - maxD) / (0.25 * maxD));
            return g;
        }
        double airIfc (double L) const { return 1.0 / (20000.0 * 20000.0) + (st->v[pAir] > 0.5f ? L * 4.0e-10 : 0.0); }
        static double azimuthOf (double dx, double dy, double heading) { return sk::wrapPi (std::atan2 (dx, -dy) - heading); }

        // ---- the control step -----------------------------------------------------------------------------------------
        void updateListener (double dt)
        {
            auto& S = *st; const float* v = S.v.data();
            const double px = S.lisX, py = S.lisY;
            S.walking = false; S.pathDur = 0.0;
            double nx = v[pLisX], ny = v[pLisY];
            if (v[pPathOn] > 0.5f)
            {
                const int n = std::clamp ((int) std::lround (v[pPathCount]), 2, kWay);
                const double t0 = v[pWay (0, 2)], tN = std::max (t0 + 0.01, (double) v[pWay (n - 1, 2)]);
                const double dur = tN - t0; S.pathDur = dur; S.walking = true;
                const double speedMul = v[pPathSpeed];
                if (v[pPathSync] > 0.5f && hostValid) S.pathT = ((double) hostPos + (double) S.sinceHost) / sr;
                else if (! haveTransport || transportPlaying) S.pathT += dt;
                double u = S.pathT * speedMul;
                const int loopMode = (int) std::lround (v[pPathLoop]);
                if (loopMode == loopOnce) u = std::clamp (u, 0.0, dur);
                else if (loopMode == loopLoop) u = std::fmod (std::max (u, 0.0), dur);
                else { const double m = std::fmod (std::max (u, 0.0), 2.0 * dur); u = m > dur ? 2.0 * dur - m : m; }
                S.pathU = u;
                const double t = t0 + u;
                int k = 0; while (k < n - 2 && t > v[pWay (k + 1, 2)]) ++k;
                const double ta = v[pWay (k, 2)], tb = std::max (ta + 1.0e-6, (double) v[pWay (k + 1, 2)]);
                const double f = std::clamp ((t - ta) / (tb - ta), 0.0, 1.0);
                nx = v[pWay (k, 0)] + (v[pWay (k + 1, 0)] - v[pWay (k, 0)]) * f;
                ny = v[pWay (k, 1)] + (v[pWay (k + 1, 1)] - v[pWay (k, 1)]) * f;
            }
            S.lisX = nx; S.lisY = ny; S.lisZ = v[pLisZ];
            if (S.first) { S.first = false; S.speed = 0.0; }
            else
            {
                const double vx = (nx - px) / dt, vy = (ny - py) / dt, sp = std::hypot (vx, vy);
                S.speed += (sp - S.speed) * 0.2;
                if (sp > 0.15) { S.velHeading = std::atan2 (vx, -vy); S.haveHeading = true; }
            }
            const int mode = (int) std::lround (v[pFaceMode]);
            double target = v[pFace] * geo::kPi / 180.0;
            if (mode == faceWalk && S.haveHeading) target = S.velHeading;
            else if (mode == faceSource) target = std::atan2 (S.srcX[0] - nx, -(S.srcY[0] - ny));
            S.heading = sk::wrapPi (S.heading + sk::wrapPi (target - S.heading) * (1.0 - std::exp (-dt / (mode == faceFixed ? 0.05 : 0.35))));
            S.lisRoom = S.world.roomAt (nx, ny);
        }

        void control()
        {
            auto& S = *st; const float* v = S.v.data(); const double dt = (double) kCtl / sr;
            // Mix under 100 (1.18.0) leaves the travel time out, or the direct sound would comb against the dry track. Crossing over changes every delay at
            // once, so the voices dip for a moment (12 ms down, 12 up) and their delays move while nothing is heard; the reverb goes on.
            {
                const bool align = v[pMix] < kMixFull, dop = v[pDoppler] > 0.5f;
                if (! alignKnown) { alignKnown = true; aligned = align; }
                else if (align != aligned)
                {
                    if (! dop) aligned = align;
                    else { duckT = 0.0; if (duck <= 0.0) { aligned = align; snapDelays = true; duckT = 1.0; } }
                }
                else duckT = 1.0;
                doppler = dop && ! aligned;
            }
            for (int s = 0; s < kSources; ++s)
            {
                S.srcX[s] = v[pSource (s, sfX)]; S.srcY[s] = v[pSource (s, sfY)]; S.srcZ[s] = v[pSource (s, sfZ)];
                S.srcOn[s] = v[pSource (s, sfOn)] > 0.5f && s < S.numIn;
                S.srcRoom[s] = S.world.roomAt (S.srcX[s], S.srcY[s]);
                S.srcLin[s] = std::pow (10.0, v[pSource (s, sfLevel)] / 20.0);
            }
            updateListener (dt);
            for (auto& rs : S.roomSurf) rs.valid = false;
            const geo::V2 lis { S.lisX, S.lisY };
            for (int s = 0; s < kSources; ++s)
            {
                auto& b = S.beam[s];
                b.focus = std::clamp ((double) v[pAim (s, afFocus)] * 0.01, 0.0, 1.0);
                if (v[pAim (s, afTrack)] > 0.5f)
                {
                    const double dx = lis.x - S.srcX[s], dy = lis.y - S.srcY[s], l = std::hypot (dx, dy);
                    if (l > 0.05) { b.ax = dx / l; b.ay = dy / l; }   // (standing on the source: it keeps the way it pointed)
                }
                else { const double a = v[pAim (s, afAim)] * geo::kPi / 180.0; b.ax = std::sin (a); b.ay = -std::cos (a); }
                // what the room gets: the mean power over every direction (its square root), and duller, whichever way the source points
                const double k = 1.2 * b.focus * 2.302585093;
                S.feedG[s] = b.focus > 0.0 ? std::sqrt ((1.0 - std::exp (-k)) / k) : 1.0;
                S.feedLp[s] = 1.0 - std::exp (-2.0 * geo::kPi * std::min (0.45 * sr, 20000.0 / (1.0 + 3.0 * b.focus)) / sr);
            }
            const double wallScale = v[pWallLoss];
            double erWeight = 1.0;   // the room's first echoes fade in over the first metres inside a doorway (outside there are none), so walking in has no step
            if (S.lisRoom >= 0 && S.lisRoom < kRooms)
                for (int q = 0; q < kPortals; ++q)
                {
                    const auto& P = S.world.portal[q];
                    if (! P.on || (P.a != S.lisRoom && P.b != S.lisRoom) || P.open < 0.05) continue;
                    erWeight = std::min (erWeight, 1.0 - std::exp (-geo::dist (P.pointIn (S.lisRoom), lis) / 1.2));
                }
            const double earlyLin = std::pow (10.0, v[pEarly] / 20.0) * erWeight, echoLin = std::pow (10.0, v[pEchoRefl] / 20.0);
            const int earlyOrder = std::clamp ((int) std::lround (v[pEarlyOrder]), 1, 3);
            const double scatterAmt = v[pScatter];

            for (int s = 0; s < kSources; ++s)
            {
                const int base = s * kVoicesPerSource;
                if (! S.srcOn[s])
                {
                    for (int k = 0; k < kVoicesPerSource; ++k) setVoice (base + k, false, 0, s, 0, 0, 0, 0);
                    S.srcDist[s] = 0.0; S.srcDirectDb[s] = -120.0; S.srcHops[s] = 0; S.srcThrough[s] = false;
                    continue;
                }
                const geo::V2 src { S.srcX[s], S.srcY[s] };
                const double dz = S.srcZ[s] - S.lisZ;
                const double straight = std::sqrt (geo::dist (src, lis) * geo::dist (src, lis) + dz * dz);
                const int A = S.srcRoom[s], B = S.lisRoom;
                geo::Route rt[2]; const int nrt = geo::findRoutes (S.world, src, A, lis, B, rt, wallScale);
                S.srcDist[s] = straight; S.srcHops[s] = nrt > 0 ? rt[0].n : -1;
                double Lref = straight;
                // an object in the way takes the room's first echoes too, by half its dB (they come by other ways, so a free-standing block takes little of them
                // and one from wall to wall takes most)
                const double earlyOcc = nrt > 0 ? std::sqrt (std::min (1.0, rt[0].gain)) : 1.0;

                // the direct way (or the ways through the doors): the best two, blended by how nearly equal they are
                double w1 = 1.0;
                if (nrt == 2) { const double a = std::pow (rt[0].score, 4.0), b = std::pow (rt[1].score, 4.0); w1 = a / std::max (a + b, 1.0e-30); }
                S.srcDirectDb[s] = -120.0;
                for (int k = 0; k < 2; ++k)
                {
                    const int slot = k == 0 ? base : base + kVoicesPerSource - 1;
                    if (k < nrt && (k == 0 || w1 < 0.999))
                    {
                        const auto& r = rt[k];
                        const double L = std::sqrt (r.len * r.len + dz * dz);
                        if (k == 0) Lref = L;
                        const double wgt = k == 0 ? w1 : 1.0 - w1;
                        double g = S.srcLin[s] * distGain (L) * r.gain * wgt, ifcB = 0.0;
                        { const geo::V2 first = r.n > 0 ? r.pt[0] : lis; beam (S.beam[s], first.x - src.x, first.y - src.y, r.n > 0 ? 0.0 : -dz, g, ifcB); }
                        const double az = azimuthOf (r.firstFromEnd.x - lis.x, r.firstFromEnd.y - lis.y, S.heading);
                        setVoice (slot, true, 0, s, doppler ? L / geo::kSound * sr : 0.0, g, airIfc (L) + r.ifc + ifcB, az);
                        if (k == 0) S.srcDirectDb[s] = 20.0 * std::log10 (g + 1.0e-9);
                    }
                    else setVoice (slot, false, 0, s, 0, 0, 0, 0);
                }

                // through the walls
                // 1.11.1: whether the line crosses a wall is asked at Wall Loss 1, so Wall Loss 0 lets everything through (it used to switch the voice off,
                // as if the wall were not there at all: Behind the Wall was silent whatever the setting)
                const double tl1 = (A == B && A != kOutside) ? 0.0 : geo::wallLossDb (S.world, src, lis, 1.0);
                const bool crosses = tl1 > 0.0;
                const double tl = tl1 * wallScale;
                S.srcThrough[s] = crosses;
                if (crosses && tl1 < 100.0)
                {
                    double g = S.srcLin[s] * distGain (straight) * std::pow (10.0, -tl / 20.0), ifcB = 0.0;
                    beam (S.beam[s], lis.x - src.x, lis.y - src.y, -dz, g, ifcB);
                    const double fcTl = 9000.0 / (1.0 + tl / 9.0) + 11000.0 * std::exp (-tl / 3.0);   // (1.6.0: was 6000 / (1 + tl / 6): a plaster wall left under 1 kHz); no loss: no dulling
                    setVoice (base + 1, true, 0, s, doppler ? straight / geo::kSound * sr : 0.0, g, airIfc (straight) + ifcB + std::max (0.0, 1.0 / (fcTl * fcTl) - 1.0 / (20000.0 * 20000.0)), azimuthOf (src.x - lis.x, src.y - lis.y, S.heading));
                }
                else setVoice (base + 1, false, 0, s, 0, 0, 0, 0);

                // the first echoes of the room you are in, to order 3, a share of each scattered by the material's roughness
                struct Img { double g, dd, ifc, az, scat, sdelay; };
                Img cand[96]; int nc = 0;
                if (A == B && A >= 0 && A < kRooms && earlyLin > 1.0e-4)
                {
                    const auto& R = S.world.room[A];
                    const double L[3] = { R.w, R.d, R.h };
                    const double sp[3] = { src.x - R.x, src.y - R.y, S.srcZ[s] }, lp[3] = { lis.x - R.x, lis.y - R.y, S.lisZ };
                    auto& RS = S.roomSurf[A];   // W E N S floor ceiling; worked out once per control step for every source (they were once per source)
                    if (! RS.valid)
                    {
                        for (int w = 0; w < 4; ++w) { RS.surf[w] = sk::room::physicalSurface (R.wall); RS.rough[w] = kScatter[std::clamp (R.wall, 0, sk::room::kNumMaterials - 1)]; }
                        RS.surf[4] = sk::room::physicalSurface (R.floor); RS.rough[4] = kScatter[std::clamp (R.floor, 0, sk::room::kNumMaterials - 1)];
                        RS.surf[5] = sk::room::physicalSurface (R.ceil);  RS.rough[5] = kScatter[std::clamp (R.ceil, 0, sk::room::kNumMaterials - 1)];
                        for (int w = 0; w < 6; ++w) for (int k = 0; k < 4; ++k) RS.rpow[w][k] = std::pow (RS.surf[w].reflectance, k);
                        RS.valid = true;
                    }
                    const auto* surf = RS.surf; const auto* rough = RS.rough;
                    for (int nx = -earlyOrder; nx <= earlyOrder; ++nx) for (int ny = -earlyOrder; ny <= earlyOrder; ++ny) for (int nz = -earlyOrder; nz <= earlyOrder; ++nz)
                    {
                        const int ord = std::abs (nx) + std::abs (ny) + std::abs (nz);
                        if (ord < 1 || ord > earlyOrder || nc >= 64) continue;
                        const int nn[3] = { nx, ny, nz };
                        double pos[3], rp = 1.0, ifcw = 0.0, rs = 0.0; int hits = 0;
                        for (int a = 0; a < 3; ++a)
                        {
                            const int n = nn[a], an = std::abs (n), big = (an + 1) / 2, small = an / 2;
                            pos[a] = (n % 2 == 0) ? (double) n * L[a] + sp[a] : (double) (n + 1) * L[a] - sp[a];
                            const int lowHits = n > 0 ? small : big, highHits = n > 0 ? big : small;
                            const auto& sl = surf[2 * a], & sh = surf[2 * a + 1];
                            rp *= RS.rpow[2 * a][lowHits] * RS.rpow[2 * a + 1][highHits];
                            ifcw += lowHits / (sl.cutoffHz * sl.cutoffHz) + highHits / (sh.cutoffHz * sh.cutoffHz);
                            rs += lowHits * rough[2 * a] + highHits * rough[2 * a + 1]; hits += lowHits + highHits;
                        }
                        if (rp < 1.0e-3) continue;
                        const double vx = pos[0] - lp[0], vy = pos[1] - lp[1], vz = pos[2] - lp[2];
                        const double dd = std::max (0.3, std::sqrt (vx * vx + vy * vy + vz * vz));
                        const double sc = hits > 0 ? std::clamp (rs / hits * scatterAmt, 0.0, 0.9) : 0.0;
                        const double h = S.imgHash[(size_t) (((s * 7 + nx + 3) * 7 + ny + 3) * 7 + nz + 3)];   // a fixed sign and delay per image
                        double g = S.srcLin[s] * distGain (dd) * rp * earlyLin * earlyOcc, ifcB = 0.0;
                        // the way it left the source: from the image to you, turned back over every axis it was mirrored on an odd number of times
                        beam (S.beam[s], nx % 2 == 0 ? -vx : vx, ny % 2 == 0 ? -vy : vy, vz, g, ifcB);
                        cand[nc++] = { g, dd, airIfc (dd) + ifcw + ifcB, azimuthOf (vx, vy, S.heading), h < 0.0 ? -sc : sc, (2.0 + 6.0 * std::abs (h)) * 0.001 * sr * sc };
                    }
                }
                // objects bounce sound too (1.7.0): the four faces of each box are mirrors, with the material's reflectance, weaker the less dense the object is (a thin screen hardly bounces anything)
                if (A == B && earlyLin > 1.0e-4)
                    for (int o = 0; o < kObstacles; ++o)
                    {
                        const auto& O = S.world.obstacle[o]; if (! O.on) continue;
                        const auto ps = sk::room::physicalSurface (O.mat);
                        const double refl = std::clamp ((double) ps.reflectance * std::pow (std::min (O.density, 1.0), 0.7), 0.0, 0.97);
                        if (refl < 0.02) continue;
                        for (int f = 0; f < 4 && nc < 96; ++f)
                        {
                            const bool vert = f < 2;                                   // west and east faces: a plane x = c; north and south: y = c
                            const double c = f == 0 ? O.x : f == 1 ? O.x1() : f == 2 ? O.y : O.y1();
                            const double side = (f == 0 || f == 2) ? -1.0 : 1.0;      // which side of the plane is outside the box
                            const double sv = vert ? src.x : src.y, lv = vert ? lis.x : lis.y;
                            if ((sv - c) * side <= 0.0 || (lv - c) * side <= 0.0) continue;
                            const geo::V2 img = vert ? geo::V2 { 2.0 * c - src.x, src.y } : geo::V2 { src.x, 2.0 * c - src.y };
                            const double den = vert ? lis.x - img.x : lis.y - img.y;
                            if (std::abs (den) < 1.0e-9) continue;
                            const double t = (c - (vert ? img.x : img.y)) / den;
                            if (t <= 0.0 || t >= 1.0) continue;
                            const double hit = vert ? img.y + t * (lis.y - img.y) : img.x + t * (lis.x - img.x);
                            if (vert ? (hit < O.y || hit > O.y1()) : (hit < O.x || hit > O.x1())) continue;
                            const double vx = img.x - lis.x, vy = img.y - lis.y;
                            const double dd = std::max (0.3, std::sqrt (vx * vx + vy * vy + dz * dz));
                            double g = S.srcLin[s] * distGain (dd) * refl * earlyLin, ifcB = 0.0;
                            beam (S.beam[s], vert ? vx : -vx, vert ? -vy : vy, dz, g, ifcB);
                            cand[nc++] = { g, dd, airIfc (dd) + 1.0 / ((double) ps.cutoffHz * ps.cutoffHz) + ifcB, azimuthOf (vx, vy, S.heading), 0.0, 0.0 };
                        }
                    }
                std::sort (cand, cand + nc, [] (const Img& a, const Img& b) { return a.g > b.g; });
                for (int k = 0; k < kEarly; ++k)
                {
                    if (k < nc)
                    {
                        const double delay = doppler ? cand[k].dd / geo::kSound * sr : std::max (0.0, cand[k].dd - Lref) / geo::kSound * sr;
                        setVoice (base + 2 + k, true, 0, s, delay, cand[k].g, cand[k].ifc, cand[k].az, cand[k].scat, cand[k].sdelay);
                    }
                    else setVoice (base + 2 + k, false, 0, s, 0, 0, 0, 0);
                }

                // distant surfaces, outdoors
                for (int e = 0; e < kEchoes; ++e)
                {
                    bool done = false;
                    const double D = v[pEchoDist + e];
                    if (v[pEchoOn] > 0.5f && A == kOutside && B == kOutside && D > 1.0)
                    {
                        const double ang = v[pEchoAng + e] * geo::kPi / 180.0, nxv = std::sin (ang), nyv = -std::cos (ang);
                        const double p0x = v[pLisX] + nxv * D, p0y = v[pLisY] + nyv * D;
                        const double ds = (src.x - p0x) * nxv + (src.y - p0y) * nyv, dl = (lis.x - p0x) * nxv + (lis.y - p0y) * nyv;
                        if (ds < 0.0 && dl < 0.0)
                        {
                            const double ix = src.x - 2.0 * ds * nxv, iy = src.y - 2.0 * ds * nyv;
                            const double vx = ix - lis.x, vy = iy - lis.y, Le = std::sqrt (vx * vx + vy * vy + dz * dz);
                            double g = S.srcLin[s] * distGain (Le) * echoLin, ifcB = 0.0;
                            { const double ox = -vx, oy = -vy, on = ox * nxv + oy * nyv; beam (S.beam[s], ox - 2.0 * on * nxv, oy - 2.0 * on * nyv, dz, g, ifcB); }
                            const double delay = doppler ? Le / geo::kSound * sr : std::max (0.0, Le - Lref) / geo::kSound * sr;
                            setVoice (base + 2 + kEarly + e, true, 0, s, delay, g, airIfc (Le) + 1.0 / (3000.0 * 3000.0) + ifcB, azimuthOf (vx, vy, S.heading));
                            done = true;
                        }
                    }
                    if (! done) setVoice (base + 2 + kEarly + e, false, 0, s, 0, 0, 0, 0);
                }
            }

            // the rooms' reverb and the outdoors' air
            const int outdoor = (int) std::lround (v[pOutdoor]);
            const double outLin = std::pow (10.0, v[pOutdoorLevel] / 20.0);
            (void) outLin;
            geo::V2 centroid { 0, 0 }; { int n = 0; for (int r = 0; r < kRooms; ++r) if (S.world.room[r].on) { centroid.x += S.world.room[r].x + 0.5 * S.world.room[r].w; centroid.y += S.world.room[r].y + 0.5 * S.world.room[r].d; ++n; } if (n) { centroid.x /= n; centroid.y /= n; } }
            const bool autoT = v[pAutoTime] > 0.5f; const float tScale = v[pTimeScale];
            for (int r = 0; r < kRN; ++r)
            {
                const bool isOut = r == kRooms;
                const auto& R = S.world.room[std::min (r, kRooms - 1)];
                const bool on = isOut ? outdoor > 0 : R.on;
                S.roomOn[r] = on;
                const int vi = kSources * kVoicesPerSource + 2 * r;
                if (! on) { setVoice (vi, false, 1, r, 0, 0, 0, 0); setVoice (vi + 1, false, 2, r, 0, 0, 0, 0); S.wDiffuseT[r] = 0.0; continue; }

                // Hollow for this room (its size, materials, open doors, timing) or for the outdoors (its exterior tail)
                double openArea = 0.0;
                for (int q = 0; q < kPortals; ++q) { const auto& P = S.world.portal[q]; if (P.on && (P.a == r || P.b == r)) openArea += P.area() * P.open; }
                const float openness = isOut ? 1.0f : (float) std::clamp (openArea / (0.3 * std::max (R.wallArea(), 1.0)), 0.0, 1.0);
                const std::array<float, 14> key = isOut ? std::array<float, 14> { 1000.f, (float) outdoor, v[pOutdoorLevel], 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
                                                          : std::array<float, 14> { (float) R.w, (float) R.d, (float) R.h, (float) R.wall, (float) R.floor, (float) R.ceil, openness, v[pReverb], autoT ? 1.f : 0.f, tScale, 0, 0, 0, 0 };
                // 2026-12-22 (CPU): a room's reverb is set again only when what it is made of changes (it used to be set again at every parameter change, whatever changed)
                if (key != S.hollowKey[(size_t) r])
                {
                    hollow::Params hp;
                    if (isOut)
                    {
                        hp.outsideType = outdoor - 1; hp.outsideLevelDb = v[pOutdoorLevel]; hp.tailLevelDb = -60.f; hp.openness = 1.f; hp.openSpeed = 0.05f; hp.seed = 200;
                    }
                    else
                    {
                        hp.roomW = (float) R.w; hp.roomD = (float) R.d; hp.roomH = (float) R.h;
                        hp.srcX = (float) (0.5 * R.w - 0.5); hp.srcY = (float) (0.5 * R.d); hp.srcZ = (float) std::min (1.5, R.h);   // 1 m apart: the tail relative to the direct sound at 1 m
                        hp.lisX = (float) (0.5 * R.w + 0.5); hp.lisY = hp.srcY; hp.lisZ = hp.srcZ;
                        for (int w = 0; w < 4; ++w) hp.material[w] = R.wall;
                        hp.material[4] = R.floor; hp.material[5] = R.ceil;
                        hp.natural = 1; hp.seed = 100 + r; hp.openness = openness; hp.outsideLevelDb = -60.f;
                        hp.tailLevelDb = v[pReverb];
                        hp.autoTiming = autoT ? 1 : 0; hp.preDelayMs = autoT ? 10.f * tScale : 6.f; hp.onsetMs = autoT ? 40.f * tScale : 30.f;
                    }
                    S.hollow[r].setParams (hp);
                    S.hollowKey[(size_t) r] = key;
                }

                if (S.lisRoom == r)
                {
                    double w = 1.0;
                    for (int q = 0; q < kPortals; ++q)
                    {
                        const auto& P = S.world.portal[q];
                        if (! P.on || (P.a != r && P.b != r) || P.open < 0.05) continue;
                        const double c0 = std::sqrt (P.area() / (8.0 * geo::kPi)) * geo::apertureGain (P.open);
                        const double dm = geo::dist (P.pointIn (r), lis);
                        w = std::min (w, 1.0 - (1.0 - std::min (c0, 1.0)) * std::exp (-dm / 1.5));
                    }
                    S.wDiffuseT[r] = w;
                    setVoice (vi, false, 1, r, 0, 0, 0, 0); setVoice (vi + 1, false, 2, r, 0, 0, 0, 0);
                }
                else
                {
                    S.wDiffuseT[r] = 0.0;
                    // heard from the doors of the room: two channels, a little apart
                    const geo::V2 centre = isOut ? centroid : geo::V2 { R.x + 0.5 * R.w, R.y + 0.5 * R.d };
                    geo::Route rt[2]; const int nrt = geo::findRoutes (S.world, centre, r, lis, S.lisRoom, rt, wallScale);
                    bool okv = false;
                    if (nrt >= 1 && rt[0].n >= 1)
                    {
                        const auto& rr = rt[0];
                        const auto& P0 = S.world.portal[rr.portalIdx[0]];
                        const double Lp = std::max (0.0, rr.len - geo::dist (centre, rr.pt[0]));
                        const double coupling = std::sqrt (P0.area() / (8.0 * geo::kPi));
                        const double g = coupling * rr.gain * distGain (std::max (Lp, 1.0));
                        const double az = azimuthOf (rr.firstFromEnd.x - lis.x, rr.firstFromEnd.y - lis.y, S.heading);
                        const double ifc = airIfc (Lp) + rr.ifc, delay = doppler ? Lp / geo::kSound * sr : 0.0;
                        setVoice (vi, true, 1, r, delay, g, ifc, az - 0.5);   // two channels about 30 degrees apart: the opening has a width
                        setVoice (vi + 1, true, 2, r, delay, g, ifc, az + 0.5);
                        okv = true;
                    }
                    if (! okv) { setVoice (vi, false, 1, r, 0, 0, 0, 0); setVoice (vi + 1, false, 2, r, 0, 0, 0, 0); }
                }
            }
            S.geomChanged = false; snapDelays = false;
        }

        std::unique_ptr<State> st;
        sk::Spatial spatial;
        sk::OutMode mode = sk::OutMode::stereo;
        sk::Limiter limiter;
        double sr = 0.0, tOut = 1.0, outG = 1.0, inP = 0.0, outP = 0.0, klG = 1.0; bool keepLevel = true; double kS = 0.001, kScatterLp = 0.3;
        double tMix = 1.0, mixG = 1.0, duck = 1.0, duckT = 1.0; bool alignKnown = false, aligned = false, snapDelays = false;   // Mix (1.18.0)
        int ringLen = 1, ringMask = 0;
        bool prepared = false, dirty = true, doppler = true, transportPlaying = true, haveTransport = false, hostValid = false;
        long long hostPos = 0;
    };
}
