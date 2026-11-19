#pragma once

// Atlas engine: a scene of rooms, doors, sound sources and a listener who can walk, rendered the way a game engine renders it (plain C++, no JUCE).
//
//   Sources    Every input channel of the track is a source (mono 1, stereo 2, 5.1 6, 7.1 8) standing where the scene puts it.
//   Voices     Each sound that reaches the listener is a voice: a delayed read of a source (or of a room's reverb), a gain, a low-pass and a place
//              (an azimuth, turned into a pan by the Summoner Kit's Spatial: stereo, binaural, 5.1 or 7.1).
//                direct    the straight line when you share a room (or are both outdoors); otherwise the way through the doors: from the
//                          direction of the last door, quietened and darkened by every bend, scaled by how open each door is.
//                wall      the straight line through the walls, with the loss of the material (a closed door still leaks a little).
//                early     the first echoes of the room you are in (image sources, orders 1 and 2, the twelve strongest), with surfaces from the
//                          shared absorption table.
//                echoes    three distant surfaces (outdoors only), as image sources across planes at a compass direction and distance.
//                reverb    each room has Hollow's late reverb at its physical level (its energy follows the room's absorption and not the
//                          distance); you hear it in the room you stand in, and from the doors of the rooms you do not stand in.
//   Distance   gain = (refDist / max (d, refDist)) ^ rolloff, the highs fade with air absorption, delays are real (the pitch follows the
//              motion: Doppler) or only the excess over the direct sound (no pitch shift, in time with the track).
//   Path       the listener walks the waypoints (position interpolated by time) free-running or following the host timeline.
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
    constexpr int kEarly = 12, kEchoes = 3;
    constexpr int kVoicesPerSource = 2 + kEarly + kEchoes + 3;   // direct, wall, early, echoes, spare
    constexpr int kVoices = kSources * kVoicesPerSource + kRooms;
    constexpr int kHollowBlock = 32;

    class Dsp
    {
    public:
        struct SourceView { float x = 0, y = 0, z = 0; int room = kOutside; float meterDb = -120; float distance = 0; float directDb = -120; int hops = 0; bool through = false; bool active = false; };
        struct View
        {
            float lisX = 0, lisY = 0, heading = 0, speed = 0;
            int lisRoom = kOutside;
            float pathTime = 0, pathLength = 0;       // seconds into the path, the path's duration
            bool walking = false;
            SourceView src[kSources];
            float roomWeight[kRooms] = {};             // how much of each room's own reverb you are in (0 outside it)
            float outPeakDb[8] = {};
            float voices = 0;                          // how many voices are sounding
        };

        Dsp() { st = std::make_unique<State>(); }
        Dsp (const Dsp& o) : sr (o.sr) { st = std::make_unique<State>(); if (sr > 0.0) prepare (sr); }
        Dsp& operator= (const Dsp& o) { if (this != &o) { if (prepared) reset(); } return *this; }   // Lock Randomness restart: a clean engine, same buffers

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ringLen = 1; while ((double) ringLen < 2.4 * sr) ringLen <<= 1; ringMask = ringLen - 1;
            for (auto& r : st->srcRing) r.assign ((size_t) ringLen, 0.0f);
            for (auto& r : st->roomRing) r.assign ((size_t) ringLen, 0.0f);
            spatial.prepare (sr); spatial.setMode (mode);
            limiter.prepare (sr);
            for (int r = 0; r < kRooms; ++r) { st->hollow[r].prepare (sr, kHollowBlock); }
            st->v.fill (-1.0e9f); dirty = true; prepared = true;
            reset();
        }
        void reset()
        {
            for (auto& r : st->srcRing) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : st->roomRing) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& vo : st->voice) vo = Voice();
            for (int r = 0; r < kRooms; ++r) { st->hollow[r].reset(); st->hollowIn[(size_t) r].fill (0.0f); st->roomOut[r].fill (0.0f); st->wDiffuse[r] = 0.0; }
            st->hollowFill = 0; st->wpos = 0; st->ctl = 0; st->pathT = 0.0; st->haveHeading = false;
            st->lisX = st->lisY = 0.0; st->first = true;
            for (auto& m : st->meter) m = 0.0;
            limiter.reset(); outG = tOut;
            st->bus.n = spatial.channels(); st->bus.clear();
        }
        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void regenerate (unsigned int) {}
        void command (int c) { if (c == 0) { st->pathT = 0.0; } }
        void setOutput (sk::OutMode m, double lfe) { if (m != mode) { mode = m; spatial.setMode (m); st->bus.n = spatial.channels(); } spatial.setLfe (lfe); }
        void setTransport (double, double, bool playing) { transportPlaying = playing; haveTransport = true; }
        void setPlayhead (long long samplePos, bool valid) { hostPos = samplePos; hostValid = valid; if (st) st->sinceHost = 0; }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != st->v[(size_t) i]) { changed = true; st->v[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            st->world.read (v);
            tOut = std::pow (10.0, v[pOutput] / 20.0); limiter.setCeiling (std::pow (10.0, v[pCeiling] / 20.0));
            st->geomChanged = true;
        }

        //======================================================================
        // in: numIn input channels in kit order (L R C LFE Ls Rs Lsr Rsr); out: eight channels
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
                if (S.srcRoom[s] >= 0 && S.srcRoom[s] < kRooms && S.srcOn[s]) S.hollowIn[(size_t) S.srcRoom[s]][(size_t) S.hollowFill] += (float) (x * S.srcLin[s]);
            }
            if (--S.ctl <= 0) { S.ctl = kCtl; control(); }

            S.bus.clear();
            const int nv = S.bus.n;
            int sounding = 0;
            for (int i = 0; i < kVoices; ++i)
            {
                Voice& vo = S.voice[(size_t) i];
                if (! vo.live) continue;
                vo.d += vo.dStep; vo.g += vo.gStep;
                double y = readRing (vo, vo.d);
                if (vo.useLp) { vo.z1 += (y - vo.z1) * vo.lp; vo.z2 += (vo.z1 - vo.z2) * vo.lp; y = vo.z2; }
                y *= vo.g;
                for (int k = 0; k < nv; ++k) { vo.pan.g[k] += vo.panStep[k]; S.bus.v[k] += y * vo.pan.g[k]; }
                if (vo.g > 1.0e-5) ++sounding;
                if (vo.dying && vo.g < 1.0e-6) { vo.live = false; vo.dying = false; }
            }
            S.soundingNow = sounding;

            // the rooms' reverb: collected in blocks, one block late
            const int hb = S.hollowFill;
            for (int r = 0; r < kRooms; ++r)
            {
                if (! S.roomOn[r]) continue;
                double mono = 0.0;
                for (int c = 0; c < 8; ++c) if (c != 3) mono += S.roomOut[r][(size_t) (c * kHollowBlock + hb)];
                S.roomRing[(size_t) r][(size_t) S.wpos] = (float) (mono * 0.378);   // 1 / sqrt (7): the speakers are not correlated
            }
            double hv[8] = {};
            for (int r = 0; r < kRooms; ++r)
            {
                if (! S.roomOn[r]) continue;
                S.wDiffuse[r] += (S.wDiffuseT[r] - S.wDiffuse[r]) * 0.002;
                if (S.wDiffuse[r] < 1.0e-5) continue;
                for (int c = 0; c < 8; ++c) hv[c] += S.roomOut[r][(size_t) (c * kHollowBlock + hb)] * S.wDiffuse[r];
            }
            if (++S.hollowFill >= kHollowBlock)
            {
                S.hollowFill = 0;
                for (int r = 0; r < kRooms; ++r)
                {
                    if (! S.roomOn[r]) { S.hollowIn[(size_t) r].fill (0.0f); continue; }
                    float* o[8]; for (int c = 0; c < 8; ++c) o[c] = S.roomOut[r].data() + (size_t) (c * kHollowBlock);
                    S.hollow[r].process (S.hollowIn[(size_t) r].data(), nullptr, o, kHollowBlock);
                    S.hollowIn[(size_t) r].fill (0.0f);
                }
            }
            S.wpos = (S.wpos + 1) & ringMask;

            double o8[8];
            spatial.render (S.bus, o8);
            foldReverb (hv, o8);
            outG += (tOut - outG) * 0.002;
            for (int c = 0; c < 8; ++c) o8[c] *= outG;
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
            for (int r = 0; r < kRooms; ++r) vw.roomWeight[r] = (float) S.wDiffuse[r];
            for (int c = 0; c < 8; ++c) vw.outPeakDb[c] = (float) (20.0 * std::log10 (S.peak[(size_t) c] + 1.0e-9));
            vw.voices = (float) S.soundingNow;
        }

    private:
        struct Voice
        {
            bool live = false, dying = false, useLp = false;
            int kind = 0, idx = 0;                  // 0: a source's ring, 1: a room's ring
            double d = 0.0, dStep = 0.0, g = 0.0, gStep = 0.0, lp = 1.0, z1 = 0.0, z2 = 0.0;
            sk::Pan pan {};
            double panStep[sk::MaxV] = {};
        };

        struct State
        {
            double velHeading = 0.0;
            std::array<float, kNumParams> v {};
            geo::World world;
            std::array<std::vector<float>, kSources> srcRing;
            std::array<std::vector<float>, kRooms> roomRing;
            hollow::Engine hollow[kRooms];
            std::array<std::array<float, kHollowBlock>, kRooms> hollowIn {};
            std::array<std::array<float, 8 * kHollowBlock>, kRooms> roomOut {};
            std::array<std::array<float, 12>, kRooms> hollowKey {};
            std::array<Voice, kVoices> voice;
            double srcX[kSources] = {}, srcY[kSources] = {}, srcZ[kSources] = {}, srcLin[kSources] = {}, srcDist[kSources] = {}, srcDirectDb[kSources] = {};
            int srcRoom[kSources] = {}, srcHops[kSources] = {};
            bool srcOn[kSources] = {}, srcThrough[kSources] = {};
            bool roomOn[kRooms] = {};
            double wDiffuse[kRooms] = {}, wDiffuseT[kRooms] = {};
            double lisX = 0, lisY = 0, lisZ = 1.7, heading = 0, speed = 0, pathT = 0, pathU = 0, pathDur = 0;
            int lisRoom = kOutside; bool walking = false, haveHeading = false, first = true, geomChanged = true;
            sk::Bus bus;
            int wpos = 0, ctl = 0, hollowFill = 0, numIn = 2, soundingNow = 0;
            long long sinceHost = 0;
            double peak[8] = {}, meter[kSources] = {};
        };

        //----------------------------------------------------------------------
        inline double readRing (const Voice& vo, double delay) const
        {
            const auto& ring = vo.kind == 0 ? st->srcRing[(size_t) vo.idx] : st->roomRing[(size_t) vo.idx];
            const double dd = std::max (1.0, delay);
            const double pos = (double) st->wpos - dd;
            const double fl = std::floor (pos); const double f = pos - fl;
            const int i1 = (int) fl & ringMask, i0 = (i1 - 1) & ringMask, i2 = (i1 + 1) & ringMask, i3 = (i1 + 2) & ringMask;
            const double y0 = ring[(size_t) i0], y1 = ring[(size_t) i1], y2 = ring[(size_t) i2], y3 = ring[(size_t) i3];
            const double c0 = y1, c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + c0;
        }

        // reverb of the rooms folded to the host's layout
        void foldReverb (const double* h, double* o) const
        {
            switch (mode)
            {
                case sk::OutMode::surround71: for (int c = 0; c < 8; ++c) if (c != 3) o[c] += h[c]; break;
                case sk::OutMode::surround51: o[0] += h[0]; o[1] += h[1]; o[2] += h[2]; o[4] += 0.7071 * (h[4] + h[6]); o[5] += 0.7071 * (h[5] + h[7]); break;
                default: o[0] += h[0] + 0.5 * h[2] + 0.6 * h[4] + 0.45 * h[6]; o[1] += h[1] + 0.5 * h[2] + 0.6 * h[5] + 0.45 * h[7]; break;
            }
        }

        // ---- the voices ---------------------------------------------------------------------------------------------
        // One voice: where it reads (a source's or a room's ring), the delay in samples, the gain, 1/fc^2 for its low-pass and the azimuth it comes from
        void setVoice (int i, bool on, int kind, int idx, double delay, double gain, double ifc, double az)
        {
            Voice& vo = st->voice[(size_t) i];
            if (! on || gain < 1.0e-6)
            {
                if (vo.live && ! vo.dying) { vo.dying = true; vo.gStep = -vo.g / (double) kCtl; vo.dStep = 0.0; for (int k = 0; k < sk::MaxV; ++k) vo.panStep[k] = 0.0; }
                return;
            }
            const int nv = st->bus.n;
            sk::Pan tgt; spatial.placePan (tgt, az, 0.0, std::clamp (std::sin (az), -1.0, 1.0));
            const double fc = ifc > 1.0 / (15000.0 * 15000.0) ? 1.0 / std::sqrt (ifc) : 0.0;
            if (! vo.live || vo.dying)
            {
                const bool wasDying = vo.live;
                vo.live = true; vo.dying = false; vo.kind = kind; vo.idx = idx;
                if (! wasDying) { vo.d = delay; vo.g = 0.0; vo.pan = tgt; vo.z1 = vo.z2 = 0.0; }
            }
            vo.kind = kind; vo.idx = idx;
            vo.useLp = fc > 0.0; vo.lp = fc > 0.0 ? 1.0 - std::exp (-2.0 * geo::kPi * fc / sr) : 1.0;
            double dStep = (delay - vo.d) / (double) kCtl;
            if (! doppler) dStep = std::clamp (dStep, -0.002, 0.002);   // no pitch shift: a delay that moves, moves slowly
            vo.dStep = dStep;
            vo.gStep = (gain - vo.g) / (double) kCtl;
            for (int k = 0; k < nv; ++k) vo.panStep[k] = (tgt.g[k] - vo.pan.g[k]) / (double) kCtl;
        }

        double distGain (double L) const
        {
            const auto& v = st->v;
            const double ref = v[pRefDist], maxD = v[pMaxDist];
            double g = std::pow (ref / std::max (L, ref), (double) v[pRolloff]);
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
            doppler = v[pDoppler] > 0.5f;
            for (int s = 0; s < kSources; ++s)
            {
                S.srcX[s] = v[pSource (s, sfX)]; S.srcY[s] = v[pSource (s, sfY)]; S.srcZ[s] = v[pSource (s, sfZ)];
                S.srcOn[s] = v[pSource (s, sfOn)] > 0.5f && s < S.numIn;
                S.srcRoom[s] = S.world.roomAt (S.srcX[s], S.srcY[s]);
                S.srcLin[s] = std::pow (10.0, v[pSource (s, sfLevel)] / 20.0);
            }
            updateListener (dt);
            const geo::V2 lis { S.lisX, S.lisY };
            double erWeight = 1.0;   // the room's first echoes fade in over the first metres inside a doorway (outside there are none), so walking in has no step
            if (S.lisRoom >= 0 && S.lisRoom < kRooms)
                for (int q = 0; q < kPortals; ++q)
                {
                    const auto& P = S.world.portal[q];
                    if (! P.on || (P.a != S.lisRoom && P.b != S.lisRoom) || P.open < 0.05) continue;
                    erWeight = std::min (erWeight, 1.0 - std::exp (-geo::dist ({ P.x, P.y }, lis) / 1.2));
                }
            const double earlyLin = std::pow (10.0, v[pEarly] / 20.0) * erWeight, echoLin = std::pow (10.0, v[pEchoRefl] / 20.0);
            const double wallScale = v[pWallLoss];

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
                const geo::Route rt = geo::findRoute (S.world, src, A, lis, B);
                const double Ldirect = rt.ok ? std::sqrt (rt.len * rt.len + dz * dz) : straight;
                S.srcDist[s] = straight; S.srcHops[s] = rt.ok ? rt.n : -1;

                // the direct way (or the way through the doors)
                if (rt.ok)
                {
                    const double g = S.srcLin[s] * distGain (Ldirect) * rt.gain;
                    const geo::V2 from = rt.firstFromEnd;
                    const double az = azimuthOf (from.x - lis.x, from.y - lis.y, S.heading);
                    const double ifc = airIfc (Ldirect) + rt.ifc;
                    const double delay = doppler ? Ldirect / geo::kSound * sr : 0.0;
                    setVoice (base, true, 0, s, delay, g, ifc, az);
                    S.srcDirectDb[s] = 20.0 * std::log10 (g + 1.0e-9);
                }
                else { setVoice (base, false, 0, s, 0, 0, 0, 0); S.srcDirectDb[s] = -120.0; }

                // through the walls
                const double tl = (A == B && A != kOutside) ? 0.0 : geo::wallLossDb (S.world, src, lis, wallScale);
                S.srcThrough[s] = tl > 0.0;
                if (tl > 0.0 && tl < 100.0)
                {
                    const double g = S.srcLin[s] * distGain (straight) * std::pow (10.0, -tl / 20.0);
                    const double fcTl = 6000.0 / (1.0 + tl / 6.0);
                    const double ifc = airIfc (straight) + 1.0 / (fcTl * fcTl);
                    const double delay = doppler ? straight / geo::kSound * sr : (Ldirect - straight) / geo::kSound * sr * 0.0;
                    setVoice (base + 1, true, 0, s, delay, g, ifc, azimuthOf (src.x - lis.x, src.y - lis.y, S.heading));
                }
                else setVoice (base + 1, false, 0, s, 0, 0, 0, 0);

                // the first echoes of the room you are in
                struct Img { double g, dd, ifc, az; };
                Img cand[48]; int nc = 0;
                if (A == B && A >= 0 && A < kRooms && earlyLin > 1.0e-4)
                {
                    const auto& R = S.world.room[A];
                    const double L[3] = { R.w, R.d, R.h };
                    const double sp[3] = { src.x - R.x, src.y - R.y, S.srcZ[s] }, lp[3] = { lis.x - R.x, lis.y - R.y, S.lisZ };
                    sk::room::PhysSurface surf[6];   // W E N S floor ceiling
                    for (int w = 0; w < 4; ++w) surf[w] = sk::room::physicalSurface (R.wall);
                    surf[4] = sk::room::physicalSurface (R.floor); surf[5] = sk::room::physicalSurface (R.ceil);
                    for (int nx = -2; nx <= 2; ++nx) for (int ny = -2; ny <= 2; ++ny) for (int nz = -2; nz <= 2; ++nz)
                    {
                        const int ord = std::abs (nx) + std::abs (ny) + std::abs (nz);
                        if (ord < 1 || ord > 2 || nc >= 48) continue;
                        const int nn[3] = { nx, ny, nz };
                        double pos[3], rp = 1.0, ifcw = 0.0;
                        for (int a = 0; a < 3; ++a)
                        {
                            const int n = nn[a], an = std::abs (n), big = (an + 1) / 2, small = an / 2;
                            pos[a] = (n % 2 == 0) ? (double) n * L[a] + sp[a] : (double) (n + 1) * L[a] - sp[a];
                            const int lowHits = n > 0 ? small : big, highHits = n > 0 ? big : small;
                            const auto& sl = surf[2 * a], & sh = surf[2 * a + 1];
                            rp *= std::pow (sl.reflectance, lowHits) * std::pow (sh.reflectance, highHits);
                            ifcw += lowHits / (sl.cutoffHz * sl.cutoffHz) + highHits / (sh.cutoffHz * sh.cutoffHz);
                        }
                        if (rp < 1.0e-3) continue;
                        const double vx = pos[0] - lp[0], vy = pos[1] - lp[1], vz = pos[2] - lp[2];
                        const double dd = std::max (0.3, std::sqrt (vx * vx + vy * vy + vz * vz));
                        cand[nc++] = { S.srcLin[s] * distGain (dd) * rp * earlyLin, dd, airIfc (dd) + ifcw, azimuthOf (vx, vy, S.heading) };
                    }
                    std::sort (cand, cand + nc, [] (const Img& a, const Img& b) { return a.g > b.g; });
                }
                for (int k = 0; k < kEarly; ++k)
                {
                    if (k < nc)
                    {
                        const double delay = doppler ? cand[k].dd / geo::kSound * sr : std::max (0.0, cand[k].dd - Ldirect) / geo::kSound * sr;
                        setVoice (base + 2 + k, true, 0, s, delay, cand[k].g, cand[k].ifc, cand[k].az);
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
                            const double g = S.srcLin[s] * distGain (Le) * echoLin;
                            const double delay = doppler ? Le / geo::kSound * sr : std::max (0.0, Le - Ldirect) / geo::kSound * sr;
                            setVoice (base + 2 + kEarly + e, true, 0, s, delay, g, airIfc (Le) + 1.0 / (3000.0 * 3000.0), azimuthOf (vx, vy, S.heading));
                            done = true;
                        }
                    }
                    if (! done) setVoice (base + 2 + kEarly + e, false, 0, s, 0, 0, 0, 0);
                }
                for (int k = 2 + kEarly + kEchoes; k < kVoicesPerSource; ++k) setVoice (base + k, false, 0, s, 0, 0, 0, 0);
            }

            // the rooms' reverb
            const double reverbLin = 1.0;   // (the level is in Hollow's own tail level)
            for (int r = 0; r < kRooms; ++r)
            {
                const auto& R = S.world.room[r];
                S.roomOn[r] = R.on;
                const int vi = kSources * kVoicesPerSource + r;
                if (! R.on) { setVoice (vi, false, 1, r, 0, 0, 0, 0); S.wDiffuseT[r] = 0.0; continue; }

                // Hollow for this room: its size, materials and the doors that are open
                double openArea = 0.0;
                for (int q = 0; q < kPortals; ++q) { const auto& P = S.world.portal[q]; if (P.on && (P.a == r || P.b == r)) openArea += P.area() * P.open; }
                const float openness = (float) std::clamp (openArea / (0.3 * std::max (R.wallArea(), 1.0)), 0.0, 1.0);
                const std::array<float, 12> key = { (float) R.w, (float) R.d, (float) R.h, (float) R.wall, (float) R.floor, (float) R.ceil, openness, v[pReverb], 0, 0, 0, 0 };
                if (key != S.hollowKey[(size_t) r] || S.geomChanged)
                {
                    hollow::Params hp;
                    hp.roomW = (float) R.w; hp.roomD = (float) R.d; hp.roomH = (float) R.h;
                    hp.srcX = 0.f; hp.srcY = 0.f; hp.srcZ = 1.5f; hp.lisX = 1.f; hp.lisY = 0.f; hp.lisZ = 1.5f;   // 1 m apart: the tail relative to the direct sound at 1 m
                    for (int w = 0; w < 4; ++w) hp.material[w] = R.wall;
                    hp.material[4] = R.floor; hp.material[5] = R.ceil;
                    hp.natural = 1; hp.seed = 100 + r; hp.openness = openness; hp.outsideLevelDb = -60.f;
                    hp.tailLevelDb = v[pReverb]; hp.preDelayMs = 6.f; hp.onsetMs = 30.f;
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
                        const double dm = geo::dist ({ P.x, P.y }, lis);
                        w = std::min (w, 1.0 - (1.0 - std::min (c0, 1.0)) * std::exp (-dm / 1.5));
                    }
                    S.wDiffuseT[r] = w;
                    setVoice (vi, false, 1, r, 0, 0, 0, 0);
                }
                else
                {
                    S.wDiffuseT[r] = 0.0;
                    // heard from the doors of the room
                    const geo::V2 centre { R.x + 0.5 * R.w, R.y + 0.5 * R.d };
                    const geo::Route rt = geo::findRoute (S.world, centre, r, lis, S.lisRoom);
                    bool on = false;
                    if (rt.ok && rt.n >= 1)
                    {
                        const auto& P0 = S.world.portal[rt.portalIdx[0]];
                        const double Lp = std::max (0.0, rt.len - geo::dist (centre, rt.pt[0]));
                        const double Lp3 = std::sqrt (Lp * Lp + 0.0);
                        const double coupling = std::sqrt (P0.area() / (8.0 * geo::kPi));
                        const double g = coupling * rt.gain * distGain (std::max (Lp3, 1.0)) * reverbLin;
                        const geo::V2 from = rt.firstFromEnd;
                        setVoice (vi, true, 1, r, doppler ? Lp3 / geo::kSound * sr : 0.0, g, airIfc (Lp3) + rt.ifc, azimuthOf (from.x - lis.x, from.y - lis.y, S.heading));
                        on = true;
                    }
                    if (! on) setVoice (vi, false, 1, r, 0, 0, 0, 0);
                }
            }
            S.geomChanged = false;
        }

        std::unique_ptr<State> st;
        sk::Spatial spatial;
        sk::OutMode mode = sk::OutMode::stereo;
        sk::Limiter limiter;
        double sr = 0.0, tOut = 1.0, outG = 1.0;
        int ringLen = 1, ringMask = 0;
        bool prepared = false, dirty = true, doppler = true, transportPlaying = true, haveTransport = false, hostValid = false;
        long long hostPos = 0;
    };
}
