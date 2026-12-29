#pragma once

// Cabal: the kit's Dsp. MIDI > players > notes > layers and ties > placement > stutter > effects > room and width > big stage > OTT > main > limiter.
//
// Time. Everything happens once per 32 samples of a running count that starts at prepare() or restart(), never at the host's blocks. Events of one
// such block are played in the next one at the same offset, and every note computes its own blocks of 32 from the sample it starts on. So the
// result cannot depend on the host's block size, and the latency is 32 samples plus the limiter's look-ahead (getLatencySamples()).
//
// Threads. Audio thread: setParams, setOutput, setTransport, midiEvent, process, fillView, command, restart, regenerate, reset.
// Message thread: prepare (the audio thread stands still), setState, setLayer, service. service() is to be called a few times a second and after a
// change of voices, unison or engines: it adds engine objects when the sound needs more of them and frees sounds nobody plays any more.
// needsPrepare() says that the quality setting asks for another oversampling: call prepare() again (as the host's prepareToPlay does).

#include "CabalEngines.h"
#include "CabalVoice.h"
#include "CabalPlay.h"
#include "CabalFx.h"
#include "CabalWeight.h"
#include "CabalOtt.h"
#include "CabalEpic.h"
#include "CabalFloor.h"
#include "CabalSwellPlay.h"
#include "SkSpatial.h"
#include "../../../console2/Warden/Source/WardenLimiter.h"      // the output limiter is Warden's (a change there changes Cabal's sound)
#if CABAL_FX
 #include "CabalInput.h"
#endif
#include <chrono>
#include <list>

namespace cnc
{
    //==========================================================================
    // The stutter's sound: what just passed is held in a ring; a block of the grid plays it again. Its timing comes from Players.
    struct Stutter
    {
        struct Head { int lane = -1, arg = 0; long long from = 0; double t = 0, len = 1, grid = 1; };
        std::vector<float> mem[8]; int len = 0; long long w = 0; double sr = 48000; Head a, b; float x = 1, step = 1, lp[8] {}; bool used = false;
        void prepare (double rate) { sr = rate; len = (int) (5 * sr); for (auto& m : mem) m.assign ((size_t) len, 0.0f); reset(); }
        void reset() { w = 0;      // the ring keeps its old sound, but at() reads nothing from before w = 0: wiping 5 s of 8 channels took 1 to 5 ms
            a = b = Head {}; x = 1; for (auto& l : lp) l = 0; used = false; }
        float at (int c, double p) const
        {
            if (p < 0 || p > (double) (w - 1) || p < (double) (w - len + 2)) return 0;
            const long long i = (long long) p; const float f = (float) (p - (double) i); const auto& m = mem[c]; const float y = m[(size_t) (i % len)], z = i + 1 < w ? m[(size_t) ((i + 1) % len)] : y;
            return y + (z - y) * f;
        }
        // one head, one sample: all channels
        void read (Head& h, const float* live, float* out, int n, double stop)
        {
            const double edge = 0.002 * sr;             // 2 ms at every seam
            switch (h.lane)
            {
                case 0:                                 // repeat: the first grid step goes through, then again and again
                case 1:                                 // reverse: the step before the block, backwards
                {
                    const double g = std::max (32.0, std::min (h.grid, (double) len * 0.45)), q = std::fmod (h.t, g); const bool first = h.lane == 0 && h.t < g;
                    const double base = h.lane == 0 ? (double) h.from + q : (double) h.from - 1 - q; const float e = (float) std::min (1.0, std::min ((first ? edge : q + 1) / edge, (g - q) / edge));
                    for (int c = 0; c < n; ++c) out[c] = (first ? live[c] : at (c, base)) * e;
                    break;
                }
                case 2:                                 // tape stop
                {
                    const double T = std::max (0.05 * sr, stop * sr), t = std::min (h.t, T), p = (double) h.from + t - t * t / (2 * T); const float e = (float) std::max (0.0, std::min (1.0, (T - h.t) / (0.15 * T)));
                    for (int c = 0; c < n; ++c) out[c] = at (c, p) * e;
                    break;
                }
                case 3:                                 // freeze: 80 ms round and round, two overlapping windows
                {
                    const double g = 0.08 * sr, half = g * 0.5; double p1 = std::fmod (h.t, g), p2 = std::fmod (h.t + half, g); const float w1 = (float) std::sin (3.14159265 * p1 / g), w2 = (float) std::sin (3.14159265 * p2 / g);
                    for (int c = 0; c < n; ++c) out[c] = at (c, (double) h.from - g + p1) * w1 + at (c, (double) h.from - g + p2) * w2;
                    break;
                }
                case 4: for (int c = 0; c < n; ++c) out[c] = 0; break;
                default: for (int c = 0; c < n; ++c) out[c] = live[c]; break;
            }
            h.t += 1;
        }
        void process (float* const ch[8], int nch, const Players::Stut* s, int ns, const State& st, int n)
        {
            const float mix = st.get (glob (uStutMix)) * 0.01f, tone = st.get (glob (uStutTone)), k = tone > 19500 ? 1.0f : 1 - std::exp (-6.2831853f * tone / (float) sr); const double stop = st.get (glob (uStutStop));
            int e = 0;
            for (int i = 0; i < n; ++i)
            {
                while (e < ns && s[e].offset <= i)
                {
                    b = a; a.lane = s[e].lane; a.arg = s[e].arg; a.t = s[e].since; a.len = s[e].length; a.grid = s[e].grid * (a.arg > 1 ? 1.0 / a.arg : 1.0); a.from = w - (long long) s[e].since;
                    x = 0; step = 1.0f / (float) std::max (0.002 * sr, st.get (glob (uStutFade)) * 0.001 * sr); used = true; ++e;
                }
                float live[8], y[8], z[8]; for (int c = 0; c < nch; ++c) { live[c] = ch[c][i]; mem[c][(size_t) (w % len)] = live[c]; }
                for (int c = nch; c < 8; ++c) mem[c][(size_t) (w % len)] = 0;
                ++w;
                if (! used) continue;
                read (a, live, y, nch, stop);
                if (x < 1) { read (b, live, z, nch, stop); const float q = x * x * (3 - 2 * x); for (int c = 0; c < nch; ++c) y[c] = z[c] + (y[c] - z[c]) * q; x += step; if (x >= 1) { x = 1; if (a.lane < 0) used = false; } }
                for (int c = 0; c < nch; ++c) { const float d = y[c] - live[c]; lp[c] += (d - lp[c]) * k; if (std::fabs (lp[c]) < 1e-15f) lp[c] = 0; ch[c][i] = live[c] + (k >= 1 ? d : lp[c]) * mix; }
            }
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        std::unique_ptr<Spirit> (*factory) (int) = &makeSpirit;     // tests put their own here before prepare()

        Dsp() : box (new Box) { for (int i = 0; i < kNumParams; ++i) hostNow[(size_t) i] = control (i).def; setState (State {}); }

        //---------------------------------------------------------------- message thread
        void prepare (double sampleRate)
        {
            sr = std::max (8000.0, sampleRate); s.sr = sr; s.tickSamples = sr <= 50000 ? 16 : 32; s.fadeStep = (float) (kBlock / (0.02 * sr));
            offline = offlineWanted; over = wantedOver(); s.over = over;
            killAll();
            s.pool.make = factory; s.pool.prepare (sr, over); s.filters.prepare (sr);
            if (voices.empty()) { voices = std::vector<Voice> ((size_t) kVoiceObjects); ties = std::vector<TieState> ((size_t) (kVoiceObjects * kTies)); }
            int fl = 64; while (fl < (int) (0.005 * sr) + 8) fl *= 2; fmMem.assign ((size_t) (2 * fl * kVoiceObjects * kTies), 0.0f);
            for (int v = 0; v < kVoiceObjects; ++v)
            {
                for (int k = 0; k < kTies; ++k) ties[(size_t) (v * kTies + k)].prepare (sr, fmMem.data() + (size_t) (2 * fl) * (size_t) (v * kTies + k), fl);
                voices[(size_t) v].prepare (sr, ties.data() + v * kTies, s.filters.slot[(size_t) v].get()); voices[(size_t) v].index = v;
            }
            s.lines.prepare (sr); s.mod.prepare (sr); players.prepare (sr); gestures.prepare (sr); s.gest = &gestures; flights.prepare (sr); s.fly = &flights; fx.prepare (sr); weight.prepare (sr); epic.prepare (sr); ott.prepare (sr); stutter.prepare (sr); spatial.prepare (sr);
            floor.prepare (sr); limiter.prepare (sr, 8.0, 220.0);      // Warden's true-peak limiter, 8 ms ahead and 220 ms release here: a sub is not bent into distortion
#if CABAL_FX
            input.prepare (sr); mixK = 1 - std::exp (-1 / (0.01 * sr));
#endif
            spec.assign (2048, 0.0f); for (int i = 0; i < 1024; ++i) { cosT[(size_t) i] = (float) std::cos (6.283185307 * i / 2048); sinT[(size_t) i] = (float) std::sin (6.283185307 * i / 2048); }
            prepared = true; for (int e = 0; e < kEngines; ++e) s.pool.grow (e, 2);
            service(); restart();
        }

        // everything saved that is not a host parameter; the tie schedule is worked out here
        void setState (const State& st)
        {
            wanted = st; box->sched.build (st.tie); ++box->sched.version;
            auto& w = box->state.writeSlot(); w.st = st; w.sch = box->sched; w.fly = planFlight (st.flight); box->state.publish(); service();
        }
        void setLayer (int l, std::shared_ptr<const LayerData> d)
        {
            if (l < 0 || l >= kLayers) return;
            box->held.emplace_back(); auto* h = &box->held.back(); h->data = std::move (d);
            if (auto* old = box->next[(size_t) l].exchange (h, std::memory_order_acq_rel)) old->users.store (0);        // the audio thread never saw it
            service();
        }
        void setSwell (std::shared_ptr<const LayerData> d)          // the recording before the hit, as `sound`; null = none
        {
            box->held.emplace_back(); auto* h = &box->held.back(); h->data = std::move (d);
            if (auto* old = box->swell.exchange (h, std::memory_order_acq_rel)) old->users.store (0);
            service();
        }
        // adds engine objects and filters the sound needs, frees what is no longer played. Cheap when there is nothing to do.
        void service()
        {
            for (auto i = box->held.begin(); i != box->held.end();) if (i->users.load (std::memory_order_acquire) == 0) i = box->held.erase (i); else ++i;
            if (! prepared) return;
            int need[kEngines] = {}, layers = 0; const int vo = std::max (1, std::min ((int) kMaxVoices, (int) (wanted.get (glob (uVoices)) + 0.5f)));
            for (int l = 0; l < kLayers; ++l)
            {
                const int e = (int) (wanted.get (layerS (l, sEngine)) + 0.5f); if (e < 0 || e >= kEngines) continue;
                need[e] += (vo + kGhosts / 2) * std::max (1, std::min (8, (int) (box->unison[(size_t) l].load (std::memory_order_relaxed)))); ++layers;
            }
            for (int e = 0; e < kEngines; ++e) if (need[e] > 0) s.pool.grow (e, need[e]);
            unsigned bodies = 0;            // Idol's other bodies: their machines are made here, only for a sound that asks (SpiritIdolBody.h)
            for (int l = 0; l < kLayers; ++l) if ((int) (wanted.get (layerS (l, sEngine)) + 0.5f) == eIdol) bodies |= body::needs ((int) (wanted.get (layerS (l, sOpt + 4)) + 0.5f));
            if (bodies) for (int i = 0, n = s.pool.arena[eIdol].ready.load(); i < n; ++i) if (auto* idol = dynamic_cast<SpiritIdol*> (s.pool.at (eIdol, i))) idol->equip (bodies);
            int picks = 0; for (int k = 0; k < kTies; ++k) if (wanted.tie[(size_t) k].used() && wanted.get (tieS (k, zPick)) > 1.5f) ++picks;
            const int per = box->surround.load (std::memory_order_relaxed) || wanted.flight.on ? layers : std::min (layers, picks);
            if (per > 0) s.filters.grow (kVoiceObjects + (vo + kGhosts / 2) * per);
        }
        std::atomic<float> saving { 0 };                            // what the CPU limit takes away now: 0 nothing, to 1 partials and grains, to 2 unison, over 2 notes
        float loadSays = -1;                                        // tests only: a load (1 = a whole core) in place of the measured one
        void setOffline (bool o) { offlineWanted = o; }             // a render: its own quality (needsPrepare() then says so)
        bool needsPrepare() const { return prepared && wantedOver() != over; }
        int engineObjects (int e) const { return s.pool.arena[(size_t) e].ready.load(); }

        //---------------------------------------------------------------- audio thread
        int getLatencySamples() const { return kBlock + limiter.latency(); }
        void reset() { restart(); }
        void regenerate (std::uint32_t seedNow) { seed = seedNow ? seedNow : 1u; s.anaSeed = seed; for (auto& v : voices) v.anaT = 0; noteCount = 0; fx.seed (seed); fx.reset(); s.mod.restart(); }
        static constexpr bool kRestartsInPlace = true;              // tells the kit to use restart() and keep no second engine
        void restart()                                              // back to the state after prepare() and regenerate(), nothing allocated
        {
            take(); killAll(); s.clear(); s.anaSeed = seed; for (auto& v : voices) v.anaT = 0; s.mod.restart(); players.reset(); gestures.reset(); fx.seed (seed); fx.reset(); fx.allNotesOff(); weight.reset(); epic.reset(); ott.reset(); swellPlay.reset(); stutter.reset(); spatial.reset(); floor.reset(); limiter.reset();
            for (auto& o : outFifo) o.fill (0.0); for (auto& f : lfeZ) f = 0; for (auto& l : place) l = Place {}; flights.reset(); for (auto& l : fpan) l = FPan {};
#if CABAL_FX
            input.reset(); inPan = FPan {}; for (auto& d : dry) d.fill (0); dryAt = 0; mixNow = mixTo = hostNow[(size_t) pInMix] * 0.01;
#endif
            pos = 0; noteCount = 0; order = 0; lastPitch = -1; spreadSide = 1; ppqNow = 0; ppqBlock = 0; playing = playBlock = false; bpmHost = 120; freeBeats = 0; nHeld = 0; nEv = 0; flooded = false;
            for (int c = 0; c < 17; ++c) bendRaw[c] = 0;
            for (auto& k : sustain) k = false; for (auto& c : pedal) c.fill (false); for (auto& k : keys) k = 0;
            s.mod.wheel = 0; for (int c = 0; c < 16; ++c) s.mod.press[c] = s.mod.slide[c] = 0;
            s.newest = -1; mainG = -1; for (auto& x : spec) x = 0; specAt = 0; s.turn.fill (0); s.bad = 0;
            mpeSetup();
        }
        void touchPlant() { plantTouches.fetch_add (1, std::memory_order_relaxed); }      // from the window
        std::atomic<int> plantTouches { 0 }; int plantSeen = 0;
        void setParams (const float* p) { std::memcpy (hostNow.data(), p, sizeof (float) * (size_t) kNumParams); }
        void setOutput (sk::OutMode m, double lfeAmount) { if (m != spatial.mode()) { spatial.setMode (m); for (auto& l : place) l = Place {}; for (auto& l : fpan) l = FPan {};
#if CABAL_FX
            inPan = FPan {};
#endif
        } lfeTrim = (float) lfeAmount * (1 / 0.3f); box->surround.store (! spatial.stereo(), std::memory_order_relaxed); }
        void setTransport (double bpm, double ppq, bool play)
        {
            bpmHost = bpm > 1 && bpm < 2000 ? bpm : 120;
            if (play && ! playing && prepared && hostState().get (glob (uSameRandom)) > 0.5f) noteCount = 0;     // the same random numbers at each play
            if (play != playing) gestures.host (play, pos);
            playing = play;
            if (std::fabs (ppq - ppqNow) > 2.0 * bpmHost / (60 * sr)) ppqNow = ppq;                              // the host jumped; else the running count is the better one
        }
        void midiEvent (int type, int ch, int d1, int d2)
        {
            // a flood: controllers give way first; if even the end of a sound no longer fits, everything is ended rather than left hanging
            const bool lifts = type == 2 || (type == 1 && d2 == 0) || type == 3 || (type == 4 && ((d1 == 64 && d2 < 64) || d1 == 120 || d1 == 123));
            if (nEv >= (type < 4 || lifts ? kEvents : kEvents - 128)) { flooded = flooded || lifts; return; }
            ev[(size_t) nEv++] = { type, std::max (1, std::min (16, ch)), d1, d2, pos };
        }
        void command (int) {}
        void play (bool start) { gestures.play (start); }           // any thread
        float gestureProgress() const { return gestures.progress(); }
        bool gestureRunning() const { return gestures.running(); }
        void show (int layer, int tie) { shownLayer.store (layer, std::memory_order_relaxed); shownTie.store (tie, std::memory_order_relaxed); }      // any thread: what the window looks at

#if CABAL_FX
        static constexpr bool kMonoAsStereo = true;
        void process (double l, double r, double* out) { const double in[8] = { l, r }; processMulti (in, 2, out); }
        void processMulti (const double* in, int n, double* out)    // kit order: L R C LFE Ls Rs Lsr Rsr
        {
            if (pos == 0) { ppqBlock = ppqNow; playBlock = playing; bpmBlock = bpmHost; inputN = std::max (1, std::min (8, n)); }
            for (int c = 0; c < 8; ++c) input.raw[c][pos] = c < n && std::isfinite (in[c]) ? in[c] : 0.0; if (n == 1) input.raw[1][pos] = input.raw[0][pos];
            const auto& o = outFifo[(size_t) pos]; for (int c = 0; c < 8; ++c) out[c] = o[(size_t) c];
            // Mix: the input as it came, late by exactly what is reported
            const int late = getLatencySamples(); auto& d = dry[(size_t) dryAt]; for (int c = 0; c < 8; ++c) d[(size_t) c] = input.raw[c][pos]; const auto& w = dry[(size_t) ((dryAt - late) & (kDry - 1))]; dryAt = (dryAt + 1) & (kDry - 1);      // 8 ms and a block, up to 384 kHz
            mixNow += (mixTo - mixNow) * mixK; if (std::fabs (mixTo - mixNow) < 1e-5) mixNow = mixTo; if (mixNow < 1) for (int c = 0; c < 8; ++c) out[c] = w[(size_t) c] + (out[c] - w[(size_t) c]) * mixNow;
#else
        void process (double, double, double* out)
        {
            if (pos == 0) { ppqBlock = ppqNow; playBlock = playing; bpmBlock = bpmHost; }
            const auto& o = outFifo[(size_t) pos]; for (int c = 0; c < 8; ++c) out[c] = o[(size_t) c];
#endif
            if (playing) ppqNow += bpmHost / (60 * sr);
            if (++pos >= kBlock) { pos = 0; block(); }
        }

        void fillView (View& v)
        {
            ++v.frame; v.voices = sounding(); v.cpu = cpu; v.padPhase = 0;
            const State& st = *s.st; for (int l = 0; l < kLayers; ++l) v.order[(size_t) l] = s.sch->order[(size_t) l];
            v.keyLit.fill (0); v.cursors = 0; v.tieShown = std::max (0, std::min (kTies - 1, shownTie.load (std::memory_order_relaxed)));
            const int look = std::max (0, std::min (kLayers - 1, shownLayer.load (std::memory_order_relaxed)));
            for (const auto& q : voices) if (q.active && q.held && q.note >= 0 && q.note < 128) v.keyLit[(size_t) q.note] = (std::uint8_t) std::max (1, q.lit);
            const Voice* list[8]; const int n = newestVoices (list, 8);
            for (int i = 0; i < n; ++i) { list[i]->mod.fillCursor (v, i); v.env[0][(size_t) i] = list[i]->layer[(size_t) look].amp.cursor(); }
            v.cursors = n; players.fillView (v); fx.fillView (v); s.mod.fillView (v);
            const Voice* q = n > 0 ? list[0] : nullptr; const bool heavy = (v.frame & 3) == 1;      // the pictures of the engines and curves: a quarter as often
            for (int l = 0; l < kLayers; ++l)
            {
                float lev = 0; for (const auto& o : voices) if (o.active) lev = std::max (lev, o.layer[(size_t) l].level);
                v.layerLevel[(size_t) l] = lev; v.padGain[(size_t) l] = q ? q->layer[(size_t) l].pad : 1;
                if (! q || ! heavy) { if (! q) { v.spirit[(size_t) l].level = 0; v.layerWave[(size_t) l].fill (0); } continue; }
                const auto& y = q->layer[(size_t) l]; if (y.on && y.nUni > 0) y.sp[0]->view (v.spirit[(size_t) l]); else v.spirit[(size_t) l].level = 0;
                for (int i = 0; i < 96; ++i) v.layerWave[(size_t) l][(size_t) i] = y.wave[(y.waveAt + i) % 96];
            }
            for (int k = 0; k < kTies; ++k)
            {
                auto& t = v.tie[(size_t) k]; t.loop = s.sch->loop[(size_t) k]; if (! q) { t.drive = 0; continue; }
                const auto& x = q->tie[k]; if (q != tieFrom) hitBase[(size_t) k] = t.hits; t.drive = x.fade > 0 ? x.level : 0; t.flow = x.flow; t.hits = hitBase[(size_t) k] + x.hits;
            }
            tieFrom = q;
            v.outputs = spatial.outputs(); for (int c = 0; c < 8; ++c) v.speaker[(size_t) c] = speaker[c]; for (int l = 0; l < kLayers; ++l) { v.spot[(size_t) l] = spotOf (l); v.spot[(size_t) l].level = v.layerLevel[(size_t) l]; }
            {
                auto& o = v.flight; const Flight* f = flights.flight(); o = {}; o.on = f != nullptr;
                if (f != nullptr)
                {
                    const auto at = flights.mainPos(); o.progress = flights.progress(); o.seconds = (float) flightRunSeconds (*f); o.hit = (float) box->state.frontSlot().fly.main; o.x = at.x; o.y = at.y; o.speed = at.speed;
                    for (int l = 0; l < kLayers; ++l) if (moving (l)) { const auto& q = fpan[(size_t) l]; o.layer[(size_t) l] = { true, q.x, q.y, q.speed, v.layerLevel[(size_t) l] * q.gain }; v.spot[(size_t) l].level = v.layerLevel[(size_t) l] * q.gain; }
                }
            }
#if CABAL_FX
            v.inputLevel = input.level; v.inputRaw = input.rawPeak; for (int i = 0; i < 96; ++i) v.inputWave[(size_t) i] = input.wave[(input.waveAt + i) % 96];
            v.spot[kLayers] = { val (inputS (iAzimuth)), val (inputS (iDistance)), val (inputS (iWidth)), input.level };
            if (flights.active() && ! inPan.fresh) v.spot[kLayers] = { inPan.angle, inPan.distance, inPan.width, input.level };
            for (int k = 0; k < kTies; ++k) if (input.now[(size_t) k].to == kInput) { auto& t = v.tie[(size_t) k]; const auto& x = input.unit (k, 0); t.drive = x.fade > 0 ? x.level : 0; t.flow = x.flow; t.hits = x.hits; }
#endif
            if (q) { v.padX = q->padX; v.padY = q->padY; v.padPhase = q->padPh; q->mod.fillView (v); for (int w = 0; w < 3; ++w) for (int i = 0; i < 256; ++i) v.tieWave[(size_t) w][(size_t) i] = q->tieWave[w][(q->tieWaveAt + i) & 255]; }
            else { v.padX = hostBlock[(size_t) pPadX]; v.padY = hostBlock[(size_t) pPadY]; for (auto& w : v.tieWave) w.fill (0); }
#if CABAL_FX
            if (input.now[(size_t) v.tieShown].to == kInput) for (int w = 0; w < 3; ++w) for (int i = 0; i < 256; ++i) v.tieWave[(size_t) w][(size_t) i] = input.tieWave[w][(input.tieAt + i) & 255];
#endif
            if (heavy)
            {
                float hz[128]; for (int i = 0; i < 128; ++i) hz[i] = 20 * std::pow (1000.0f, (float) i / 127);
                for (int f = 0; f < 2; ++f)
                {
                    Filters::Set set = q ? q->lastSet[f] : hostSet (f);
                    if (! set.on) v.filterCurve[(size_t) f].fill (0); else Filters::response (set, sr, hz, v.filterCurve[(size_t) f].data(), 128, 1 << std::max (0, std::min (3, (int) (st.get (glob (uFiltQuality)) + 0.5f))));
                }
                spectrum (v.spectrum.data(), hz);
            }
        }
        double limiterGain() const { return limiter.gainReduction(); }
        int sounding() const { int n = 0; for (const auto& v : voices) if (v.active && ! v.ghost) ++n; return n; }
        std::uint32_t badBlocks() const { return s.bad; }
        float insidePeak = 0;                                       // the loudest any layer has been (tests)
        const Shared& shared() const { return s; }
        const std::vector<Voice>& allVoices() const { return voices; }

    private:
        struct Packet { State st; Schedule sch; FlightPlan fly; };
        struct Box                                                  // what the two threads hand over
        {
            fgd::TripleBuffer<Packet> state; Schedule sched; std::list<Held> held; std::array<std::atomic<Held*>, kLayers> next {}; std::atomic<Held*> swell { nullptr };
            std::array<std::atomic<int>, kLayers> unison {}; std::atomic<bool> surround { false };
        };
        std::unique_ptr<Box> box; State wanted;
        bool prepared = false, offline = false, offlineWanted = false; int over = 2; double sr = 48000;
        Shared s; std::vector<Voice> voices; std::vector<TieState> ties; std::vector<float> fmMem;
        Players players; FlightRun flights; Effects fx; Weight weight; Epic epic; Ott ott; SwellPlay swellPlay; Held* swellHeld = nullptr; Stutter stutter; sk::Spatial spatial; wdn::TruePeakLimiter limiter; Floor floor;
        std::array<float, (size_t) kNumParams> hostNow {}, hostBlock {}, hostMod {};
        std::array<std::array<double, 8>, kBlock> outFifo {};
        struct Ev { int type, ch, d1, d2, at; }; enum { kEvents = 512 }; std::array<Ev, kEvents> ev {}; int nEv = 0; bool flooded = false;
        int pos = 0; std::uint32_t seed = 1, noteCount = 0; std::uint64_t order = 0; float lastPitch = -1, spreadSide = 1;
        double ppqNow = 0, ppqBlock = 0, bpmHost = 120, bpmBlock = 120, freeBeats = 0; bool playing = false, playBlock = false;
        float bendRaw[17] = {}; std::array<bool, 17> sustain {}; std::array<std::array<bool, 128>, 17> pedal {}; std::array<std::uint8_t, 128> keys {};
        struct Key { int note, ch; float vel; std::uint8_t mask; }; std::array<Key, 64> heldKeys {}; int nHeld = 0;     // Mono and Legato: what is down, oldest first
        float mainG = -1; float lfeZ[4] = {}, lfeTrim = 1; float speaker[8] = {}; float cpu = 0, relief = 0; int wideFor = 0;
        struct Place { bool fresh = true; sk::Pan l, r; float gain = 1, lpL = 0, lpR = 0, lpK = 1, lfe = 0, dL = 0, dR = 0, g0 = 1, k0 = 1, f0 = 0; sk::Pan l0, r0; }; std::array<Place, kNodes> place {};
        struct FPan { bool fresh = true; sk::Pan l, r; float gain = 0, air = 1, hf = 1, lfe = 0, gl = 1, gr = 1, side = 1, vx = 0, vy = 1, angle = 0, distance = 2, width = 30, x = 0, y = 2, speed = 0, lp[4] = {}, tl[4] = {}; };
        std::array<FPan, kLayers> fpan {};
#if CABAL_FX
        InputLayer input; FPan inPan; int inputN = 2; enum { kDry = 4096 }; std::array<std::array<double, 8>, kDry> dry {}; int dryAt = 0; double mixNow = 1, mixTo = 1, mixK = 0.002;
#endif
        std::vector<float> spec; int specAt = 0; std::array<float, 1024> cosT {}, sinT {};
        std::atomic<int> shownLayer { 0 }, shownTie { 0 }; const Voice* tieFrom = nullptr; std::array<std::uint32_t, kTies> hitBase {};

        const State& hostState() const { return box->state.frontSlot().st; }
        int wantedOver() const
        {
            const int r = (int) (wanted.get (glob (uRender)) + 0.5f), live = (int) (wanted.get (glob (uLive)) + 0.5f);
            return 1 << std::max (0, std::min (3, offlineWanted && r > 0 ? r + 1 : live));
        }
        void killAll() { for (auto& v : voices) if (v.active) v.stop (s); for (auto& v : voices) v.active = false; s.pool.freeAll(); s.filters.used.fill (false); s.lines.used.fill (false); }
        void take()                                                 // the newest state and sounds, at the start of a block
        {
            box->state.take(); s.st = &box->state.frontSlot().st; s.sch = &box->state.frontSlot().sch;
            for (int l = 0; l < kLayers; ++l) if (auto* h = box->next[(size_t) l].exchange (nullptr, std::memory_order_acq_rel)) { if (auto* old = s.layer[(size_t) l]) old->users.fetch_sub (1, std::memory_order_release); s.layer[(size_t) l] = h; }
            if (auto* h = box->swell.exchange (nullptr, std::memory_order_acq_rel)) { if (swellHeld) swellHeld->users.fetch_sub (1, std::memory_order_release); swellHeld = h; swellPlay.reset(); }
        }
        int newestVoices (const Voice** list, int cap) const
        {
            int n = 0;
            for (const auto& v : voices) if (v.active && ! v.ghost)
            {
                int i = n < cap ? n++ : cap; if (i == cap) { if (list[cap - 1]->born > v.born) continue; i = cap - 1; }
                while (i > 0 && list[i - 1]->born < v.born) { if (i < cap) list[i] = list[i - 1]; --i; }
                list[i] = &v;
            }
            return n;
        }

        //---------------------------------------------------------------- MIDI
        // MPE: note channels carry the bend, slide and press of their own note, on top of what the zone's master sends
        void mpeSetup()
        {
            const State& st = *s.st; const int zone = (int) (st.get (glob (uMpe)) + 0.5f), n = std::max (1, std::min (zone == 3 ? 7 : 15, (int) (st.get (glob (uMpeChannels)) + 0.5f)));
            const float own = st.get (glob (uMpeBend)), all = st.get (glob (uBendUp));
            for (int c = 1; c <= 16; ++c)
            {
                const bool low = (zone & 1) && c >= 2 && c <= 1 + n, high = (zone & 2) && c <= 15 && c >= 16 - n; s.member[c] = low || high;
                float x = bendRaw[c]; const auto& cv = st.mpeCurve[0]; if (s.member[c] && cv.n > 1) x = (x < 0 ? -1.0f : 1.0f) * curveAt (cv, std::fabs (x));
                s.bend[c] = x * (s.member[c] ? own : all); s.masterBend[c] = ! s.member[c] ? 0.0f : (low ? bendRaw[1] : bendRaw[16]) * all;
            }
        }
        static float curveAt (const Curve<4>& c, float x)
        {
            if (x <= c.p[0].x) return c.p[0].y;
            for (int i = 0; i + 1 < c.n; ++i) if (x <= c.p[(size_t) i + 1].x)
            {
                const auto& a = c.p[(size_t) i]; const auto& b = c.p[(size_t) i + 1]; const float t = (x - a.x) / std::max (1e-6f, b.x - a.x);
                return a.y + (b.y - a.y) * std::pow (t, std::pow (2.0f, -3 * a.bend));
            }
            return c.p[(size_t) (c.n - 1)].y;
        }
        // the pedal holds what the players hear, so it works with the arpeggiator too
        void feedPlayers (const Ev& e)
        {
            if (e.type == 4 && e.d1 == 64)
            {
                const bool down = e.d2 >= 64; const int zone = (int) (s.st->get (glob (uMpe)) + 0.5f); const bool master = (e.ch == 1 && (zone & 1)) || (e.ch == 16 && (zone & 2));
                for (int c = 1; c <= 16; ++c) if (c == e.ch || (master && s.member[c]))
                {
                    if (sustain[(size_t) c] && ! down) for (int n = 0; n < 128; ++n) if (pedal[(size_t) c][(size_t) n]) { pedal[(size_t) c][(size_t) n] = false; players.midiEvent (2, c, n, 0, e.at); }
                    sustain[(size_t) c] = down;
                }
                return;
            }
            const bool on = e.type == 1 && e.d2 > 0, off = e.type == 2 || (e.type == 1 && e.d2 == 0); const int n = std::max (0, std::min (127, e.d1));
            if (off && sustain[(size_t) e.ch]) { pedal[(size_t) e.ch][(size_t) n] = true; return; }
            if (on && pedal[(size_t) e.ch][(size_t) n]) { pedal[(size_t) e.ch][(size_t) n] = false; players.midiEvent (2, e.ch, n, 0, e.at); }
            if (e.type == 3 || (e.type == 4 && (e.d1 == 120 || e.d1 == 123))) { for (auto& c : pedal) c.fill (false); players.midiEvent (3, e.ch, 0, 0, e.at); return; }
            players.midiEvent (e.type, e.ch, e.d1, e.d2, e.at);
        }

        void handle (const Players::Out& e)
        {
            const int ch = std::max (1, std::min (16, e.ch));
            switch (e.type)
            {
                case 1: noteOn (e, ch); break;
                case 2: noteOff (e.note, ch); break;
                case 3: nHeld = 0; fx.allNotesOff(); swellPlay.reset(); for (auto& v : voices) if (v.active) v.release(); break;
                case 4: if (e.note == 1) s.mod.wheel = s.modMid.wheel = e.velocity; else if (e.note == 74) s.mod.slide[ch - 1] = s.modMid.slide[ch - 1] = e.velocity; break;
                case 5: bendRaw[ch] = std::max (-1.0f, std::min (1.0f, e.velocity)); mpeSetup(); break;
                case 6: s.mod.press[ch - 1] = s.modMid.press[ch - 1] = e.velocity; break;
                case 7: for (auto& v : voices) if (v.active && ! v.ghost && v.note == e.note && v.ch == ch) v.mod.setPress (e.velocity); break;
                default: break;
            }
        }
        float glideTime (bool slide) const { const float g = s.st->get (glob (uGlide)); return slide && g < 0.005f ? 0.06f : g; }
        void noteOn (const Players::Out& e, int ch)
        {
            const State& st = *s.st; const int mode = (int) (st.get (glob (uPoly)) + 0.5f); if (e.note < 0 || e.note > 127) return;
            const float c = st.get (glob (uVelCurve)) * 0.01f, vel = std::max (1.0f / 127, std::min (1.0f, c == 0 ? e.velocity : std::pow (e.velocity, std::pow (2.0f, -2 * c)))); const float g = glideTime (e.slide);
            if (evSlot < 0 && mode > 0)
            {
                const bool gap = nHeld == 0; forget (e.note, ch); if (nHeld < (int) heldKeys.size()) heldKeys[(size_t) nHeld++] = { e.note, ch, vel, e.layerMask };
                if ((mode == 2 && ! gap) || e.slide) if (auto* v = current()) if (v->held) { v->moveTo (e.note, g, ch); v->mask = e.layerMask; lastPitch = (float) e.note; return; }
                startNote (e.note, ch, vel, e.layerMask, e.offset, g, true); return;
            }
            if (evSlot < 0 && e.slide) if (auto* v = current()) if (v->held) { v->moveTo (e.note, g, ch); lastPitch = (float) e.note; return; }
            if (! evAgain && (int) (st.get (glob (uSameNote)) + 0.5f) == 0) for (auto& v : voices) if (v.active && ! v.ghost && v.note == e.note && v.ch == ch && (v.mask & e.layerMask)) v.steal (sr);
            startNote (e.note, ch, vel, e.layerMask, e.offset, g, evSlot >= 0 && mode > 0 && ! evAgain);      // a loop's next turn starts beside the last one, which rings on
        }
        void forget (int note, int ch) { for (int i = 0; i < nHeld; ++i) if (heldKeys[(size_t) i].note == note && heldKeys[(size_t) i].ch == ch) { for (int j = i; j + 1 < nHeld; ++j) heldKeys[(size_t) j] = heldKeys[(size_t) j + 1]; --nHeld; return; } }
        Voice* current() { Voice* b = nullptr; for (auto& v : voices) if (v.active && ! v.ghost && (b == nullptr || v.born > b->born)) b = &v; return b; }
        void noteOff (int note, int ch)
        {
            if (evSlot >= 0) { for (auto& v : voices) if (v.active && v.held && v.gest == evSlot) { if (evCut) v.steal (sr); else v.release(); } return; }
            const int mode = (int) (s.st->get (glob (uPoly)) + 0.5f);
            if (mode > 0)
            {
                const bool top = nHeld > 0 && heldKeys[(size_t) nHeld - 1].note == note && heldKeys[(size_t) nHeld - 1].ch == ch; forget (note, ch);
                if (nHeld == 0) { for (auto& v : voices) if (v.active) v.release(); return; }
                if (top) { const auto k = heldKeys[(size_t) nHeld - 1]; const float g = glideTime (false); auto* v = current(); if (mode == 2 && v && v->held) { v->moveTo (k.note, g, k.ch); lastPitch = (float) k.note; } else startNote (k.note, k.ch, k.vel, k.mask, evAt, g, true); }
                return;
            }
            forget (note, ch);      // a key pressed in Mono and let go in Poly
            for (auto& v : voices) if (v.active && v.held && v.gest < 0 && v.note == note && v.ch == ch) v.release();
        }
        void startNote (int note, int ch, float vel, std::uint8_t mask, int at, float glide, bool one)
        {
            const State& st = *s.st; const int limit = one ? 1 : std::max (1, std::min ((int) kMaxVoices, (int) (st.get (glob (uVoices)) + 0.5f))), how = (int) (st.get (glob (uSteal)) + 0.5f);
            while (sounding() >= limit)
            {
                Voice* w = nullptr;
                for (auto& v : voices) if (v.active && ! v.ghost)
                {
                    if (w == nullptr) { w = &v; continue; }
                    bool better;
                    if (how == 2) better = v.note != w->note ? v.note < w->note : v.born < w->born;
                    else if (v.held != w->held) better = ! v.held;                  // a released note goes first
                    else if (how == 1) better = v.level != w->level ? v.level < w->level : v.born < w->born;
                    else better = v.born < w->born;
                    if (better) w = &v;
                }
                if (w == nullptr) break;
                if (how == 3 && ! one) return;
                w->steal (sr);
            }
            Voice* f = nullptr; for (auto& v : voices) if (! v.active) { f = &v; break; }
            if (f == nullptr) { for (auto& v : voices) if (v.ghost && (f == nullptr || v.fadeAt * f->fadeLen > f->fadeAt * v.fadeLen)) f = &v; if (f == nullptr) return; f->stop (s); }
            spreadSide = -spreadSide; s.mod.noteOn(); const std::uint32_t sd = mixSeed (seed, ++noteCount);
            f->tieShown = std::max (0, std::min (kTies - 1, shownTie.load (std::memory_order_relaxed)));
            f->gest = evSlot; f->start (s, note, ch, vel, mask, sd, at, lastPitch, glide, spreadSide); f->born = ++order; s.newest = f->index; lastPitch = (float) note;
        }
        int evAt = 0, evSlot = -1; bool evCut = false, evAgain = false; Gestures gestures;

        // The CPU limit. relief goes from 0 to 3 while the load is close to it and back when there is room: 0 to 1 takes partials and grains away, 1 to 2 the
        // outer unison copies, and at 3 the quietest note fades out in 60 ms, then the load is measured again before the next one. A render never does this.
        void relieve (const State& st)
        {
            const float load = loadSays >= 0 ? loadSays : cpu, x = load / std::max (0.05f, st.get (glob (uCpuLimit)) * 0.01f), dt = (float) (kBlock / sr);
            if (offline) relief = 0;
            else if (x > 0.92f)
            {
                bool dense = false, wide = false; for (const auto& v : voices) if (v.active) for (const auto& y : v.layer) if (y.on) { dense = dense || y.engine == eRelic || y.engine == eDust; wide = wide || y.nUni > 2; }
                if (relief < 1 && ! dense) relief = 1; if (relief >= 1 && relief < 2 && ! wide) relief = 2;            // nothing to save there
                relief += dt * std::min (8.0f, std::max (0.3f, (x - 0.92f) * 15));
                if (relief >= 3)
                {
                    relief = 2.5f; Voice* w = nullptr; int n = 0; for (auto& v : voices) if (v.active && ! v.ghost) { ++n; if (v.index != s.newest && (w == nullptr || v.level < w->level || (v.level == w->level && v.born < w->born))) w = &v; }
                    if (n > 1 && w != nullptr) w->steal (sr, 0.06);
                }
            }
            else if (x < 0.75f) relief = std::max (0.0f, relief - dt * 0.35f);
            s.fewer = std::min (1.0f, relief); s.thinner = std::min (1.0f, std::max (0.0f, relief - 1)); saving.store (relief, std::memory_order_relaxed);
        }

        //---------------------------------------------------------------- 32 samples
        void block()
        {
            const auto t0 = std::chrono::steady_clock::now();
            take(); const State& st = *s.st; if (const int c = gestures.takeClear()) { if (c == 1) { killAll(); s.clear(); stutter.reset(); swellPlay.reset(); } else { fx.seed (seed); fx.reset(); } }      // the output is shut: in two blocks, to spread the load
            hostBlock = hostNow; s.host = hostBlock.data(); relieve (st);
            const bool flying = st.flight.on && st.flight.n > 0; s.surround = ! spatial.stereo() || flying;       // a flight places each layer by itself, in stereo too
            flights.begin (flying ? &st.flight : nullptr, box->state.frontSlot().fly, seed); if (! flying) for (auto& l : fpan) l.fresh = true;
            for (int l = 0; l < kLayers; ++l) box->unison[(size_t) l].store ((int) (hostBlock[(size_t) layerP (l, lUniVoices)] + 0.5f), std::memory_order_relaxed);
            {   // Live quality is the engines' (fixed in prepare); the drive and the filters have their own, and a render its own for all
                auto pick = [&st] (int g) { return 1 << std::max (0, std::min (3, (int) (st.get (glob (g)) + 0.5f))); }; const bool r = offline && st.get (glob (uRender)) > 0.5f;
                s.driveOver = r ? over : pick (uDriveQuality); s.filterOver = r ? over : pick (uFiltQuality);
                const int show = std::max (0, std::min (kTies - 1, shownTie.load (std::memory_order_relaxed))); for (auto& v : voices) v.tieShown = show;
            }
            bool solo = false; for (int l = 0; l < kLayers; ++l) solo = solo || hostBlock[(size_t) layerP (l, lSolo)] > 0.5f;
            for (int l = 0; l < kLayers; ++l) s.mute[(size_t) l] = hostBlock[(size_t) layerP (l, lMute)] > 0.5f || (solo && hostBlock[(size_t) layerP (l, lSolo)] <= 0.5f);
#if CABAL_FX
            solo = solo || hostBlock[pInSolo] > 0.5f; if (hostBlock[pInSolo] > 0.5f) for (int l = 0; l < kLayers; ++l) s.mute[(size_t) l] = s.mute[(size_t) l] || hostBlock[(size_t) layerP (l, lSolo)] <= 0.5f;
            const bool inMute = hostBlock[pInMute] > 0.5f || (solo && hostBlock[pInSolo] <= 0.5f); mixTo = hostBlock[pInMix] * 0.01;
#endif
            const bool ownTempo = st.get (glob (uTempoOwn)) > 0.5f; const double bpm = ownTempo ? st.get (glob (uTempo)) : bpmBlock, beats = kBlock * bpm / (60 * sr);
            const double ppq = ownTempo ? freeBeats : ppqBlock; freeBeats += beats;
            s.bpm = bpm; s.pathBeats = (float) ((int) (st.get (glob (uPadStart)) + 0.5f) == 0 && (playBlock || ownTempo) ? ppq : freeBeats);
            s.mod.setTransport (bpm, ppq, playBlock || ownTempo); mpeSetup();
            for (auto& w : s.wantAll) w = false;
            for (int k = 0; k < kTies; ++k) { const auto& t = s.sch->tie[(size_t) k]; if (t.used() && t.from < kLayers && (t.to >= kLayers || st.get (tieS (k, zNotes)) > 0.5f)) s.wantAll[t.from] = true; }
#if CABAL_FX
            for (auto& w : s.toInput) w = false;
            for (int k = 0; k < kTies; ++k)
            {
                const auto& t = s.sch->tie[(size_t) k]; if (t.to == kInput && t.used() && ((hostBlock[(size_t) tieP (k, yOn)] > 0.5f && st.get (tieS (k, zMute)) < 0.5f) || input.busy (k))) s.toInput[(size_t) t.from] = true;
                if (input.busy (k)) { const int l = input.now[(size_t) k].from; if (l >= 0 && l < kLayers) s.toInput[(size_t) l] = s.wantAll[l] = true; }       // a tie that was cut is still fading
            }
#endif
            for (int l = 0; l < kLayers; ++l) s.mod.layerLevel[l] = 0;
            for (const auto& v : voices) if (v.active) for (int l = 0; l < kLayers; ++l) s.mod.layerLevel[l] = std::max (s.mod.layerLevel[l], v.layer[(size_t) l].level);
            if (const int t = plantTouches.load (std::memory_order_relaxed); t != plantSeen) { plantSeen = t; s.mod.touchPlant(); }
            for (int p = kBlock / s.tickSamples; --p >= 0;) { s.mod.tick (st, s.host, s.tickSamples); if (p > 0) { s.mod.claims = std::max (s.mod.claims, s.modMid.claims); s.modMid = s.mod; } }      // new notes are numbered in modMid: the copy must not lose the count

#if CABAL_FX
            s.nextBlock(); input.channels = inputN < 2 ? 2 : inputN; auto now = [this] (int c) { return val (c); }; input.before (s, now, inMute);
            { InputLayer::Note tn[8]; const int m = input.listen (s, now, tn); for (int i = 0; i < m && nEv < kEvents; ++i) { int j = nEv++; for (; j > 0 && ev[(size_t) (j - 1)].at > tn[i].at; --j) ev[(size_t) j] = ev[(size_t) (j - 1)]; ev[(size_t) j] = { tn[i].type, 1, tn[i].note, tn[i].vel, tn[i].at }; } }
#if CABAL_BENCH
            // the bench on a track: a silent note is always held, so that the LFOs run with nothing to strike them
            if (lead() == nullptr && nEv < kEvents) ev[(size_t) nEv++] = { 1, 16, 0, 100, kBlock - 1 };
#endif
#endif
            // ---- the events of the 32 samples just past, through the players
            players.setTransport (bpmBlock, ppqBlock, playBlock);
            for (int i = 0; i < nEv; ++i) feedPlayers (ev[(size_t) i]);
            if (flooded) { flooded = false; sustain.fill (false); feedPlayers ({ 3, 1, 0, 0, kBlock - 1 }); }       // clears the pedal's keys too
            nEv = 0; Players::Out out[256]; const int n = players.block (st, s.host, kBlock, out, 256); Players::Stut stut[16]; const int nst = players.stutter (stut, 16);

            Gesture stand; const bool standIn = flying && ! st.gesture.on;       // a flight without a gesture: Play and the transport hold a note for the flight's length
            if (standIn) { stand = st.gesture; stand.on = true; stand.keys = false; stand.follow = st.flight.follow; stand.exact = false; stand.seconds = (float) flightRunSeconds (st.flight); stand.ends = st.flight.loop ? 1 : 0; }
            Gestures::Ev ge[Gestures::kEvents]; const int ng = gestures.block (st, out, n, ge, standIn ? &stand : nullptr);

            // ---- notes: every note's next 32 samples start at its own offset
            if (! kFxBuild) s.nextBlock();
            int e = 0; bool any = false; for (const auto& v : voices) any = any || v.active;
            auto starts = [this] { std::uint32_t due = 0; for (const auto& v : voices) if (v.active) due |= 1u << (v.phase & 31); return due; }; std::uint32_t due = starts();        // the offsets at which a note begins its next 32 samples
            if (any || ng > 0)
                for (int at = 0; at < kBlock; ++at)
                {
                    const bool event = e < ng && ge[e].o.offset <= at; if (! event && ! (due >> at & 1)) continue;
                    evAt = at; while (e < ng && ge[e].o.offset <= at) { const auto& g = ge[e++]; if (g.o.type == 1 || g.o.type == 2) fx.note (g.o.note, g.o.type == 1); evSlot = g.slot; evCut = g.cut; evAgain = g.again; if (flying && g.o.type == 1 && ! g.again && (g.played || st.flight.keys)) flights.start (at); if (g.o.type == 1 && ! g.again) epic.hit (at, g.o.note, g.o.velocity, std::lround (st.get (glob (uSwellWait)) * sr)); if (g.o.type == 1 && ! g.again && st.get (glob (uSwellWait)) > 0) swellPlay.hit (at, g.o.velocity); handle (g.o); }
                    if (event) due = starts(); for (auto& v : voices) if (v.active && v.phase == at) v.render (s);
                }
            for (auto& v : voices) if (v.active) for (const auto& y : v.layer) insidePeak = std::max (insidePeak, y.level);

#if CABAL_FX
            input.noteHz = s.newest >= 0 && voices[(size_t) s.newest].active ? voices[(size_t) s.newest].hzAt (s, voices[(size_t) s.newest].keySemis (s)) : input.noteHz;       // Excite and FM on the Input are tuned to the last note
            input.after (s, now, [this] (int c) { const auto* v = lead(); return v != nullptr && v->mod.moved (c); }, lead() != nullptr ? lead()->vel : 1.0f, std::max (0, std::min (kTies - 1, shownTie.load (std::memory_order_relaxed))));
#endif
            // ---- placement
            alignas (32) float buf[8][kBlock] {}, dir[8][kBlock] {}; float* ch[8]; for (int c = 0; c < 8; ++c) ch[c] = buf[c];
            const int nch = spatial.outputs(); if (nch > 2) wideFor = (int) (0.02 * sr); else wideFor = std::max (0, wideFor - kBlock); const int wide = nch > 2 || wideFor > 0 ? 8 : 2;      // back in stereo, the other channels run on until the limiter's memory is empty
            if (flying) placeFlight (buf, dir);
            else if (spatial.stereo())
            {
                for (int i = 0; i < kBlock; ++i) { buf[0][i] = s.sumFx.l[kBlock + i]; buf[1][i] = s.sumFx.r[kBlock + i]; dir[0][i] = s.sumDir.l[kBlock + i]; dir[1][i] = s.sumDir.r[kBlock + i]; }
            }
            else { placeAll (s.fx, buf, true); placeAll (s.dir, dir, false); }
            #if CABAL_FX
            alignas (32) float live[8][kBlock] {}; placeInput (live, nch, flying && st.flight.input);      // past the stutter, the effects and the end of a gesture: only Main and the limiter are after it
#if CABAL_BENCH
            // on the bench the track goes INTO the effects (in Cabal FX it only joined after them)
            for (int c = 0; c < 8; ++c) for (int k = 0; k < kBlock; ++k) { buf[c][k] += live[c][k]; live[c][k] = 0; }
#endif
#endif
            flights.endBlock();
            stutter.process (ch, nch, stut, nst, st, kBlock);

            // ---- effects: host values as the newest note's matrix has them
            hostMod = hostBlock;
            if (const auto* head = lead()) { const auto& m = head->mod; for (int c = pFx; c < pEnvs; ++c) if (m.moved (c)) hostMod[(size_t) c] = m.value (c); if (m.moved (pMain)) hostMod[(size_t) pMain] = m.value (pMain); }
            const float* kl[8]; const float* kr[8]; for (int l = 0; l < kLayers; ++l) { kl[l] = s.key[l].any ? s.key[l].l + kBlock : nullptr; kr[l] = s.key[l].any ? s.key[l].r + kBlock : nullptr; }
            for (int k = 0; k < 2; ++k) { fx.extra[k][0] = s.send[k].any ? s.send[k].l + kBlock : nullptr; fx.extra[k][1] = s.send[k].any ? s.send[k].r + kBlock : nullptr; }
            fx.process (ch, nch, kl, kr, st, hostMod.data(), bpm, ppq, kBlock);
            swellPlay.process (ch, swellHeld != nullptr && swellHeld->data != nullptr ? swellHeld->data->sound.get() : nullptr, std::pow (10.0f, st.get (glob (uSwellLevel)) * 0.05f), sr, kBlock);
            { const float on = flying ? 0.0f : 0.01f; weight.process (ch, nch, st.get (glob (uRoom)) * on, st.get (glob (uWidth)) * on, kBlock); }      // the layers in one place (CabalWeight.h); a flight places the layers itself

            // ---- the big stage (CabalEpic.h): sub, punch and tail here, the clipper at the limiter. A macro can move any of them
            Epic::Set big; float clip = 0;
            {
                const float epicA = val (glob (uEpic)) * 0.01f, bassA = val (glob (uBass)) * 0.01f;
                big.sub = bassA; big.punch = flying ? 0.0f : bassA * val (glob (uPunch)) * 0.01f;
                big.tail = flying ? 0.0f : epicA * val (glob (uTail)) * 0.01f; clip = big.clip = epicA * val (glob (uClip)) * 0.01f;      // (process() starts the clipper there, without a glide)
                big.grit = val (glob (uSubGrit)) * 0.01f; big.tune = val (glob (uSubTune)); big.drop = val (glob (uSubDrop)); big.decay = val (glob (uSubDecay)); big.tailTime = val (glob (uTailTime));
                epic.process (ch, big, kBlock);
            }

            // ---- OTT (CabalOtt.h) on the whole sound, the direct part too; not on a flight, whose distance a compressor would flatten
            {
                const float amount = flying ? 0.0f : val (glob (uWeight)) * 0.01f;
                if (ott.active (amount))
                {
                    for (int c = 0; c < nch; ++c) for (int i = 0; i < kBlock; ++i) { const float x = buf[c][i] + dir[c][i]; buf[c][i] = std::isfinite (x) ? x : 0.0f; dir[c][i] = 0; }
                    ott.process (ch, nch, amount, kBlock);
                }
            }

            // ---- main and the limiter
            const float mdb = hostMod[(size_t) pMain], mt = mdb <= -59.95f ? 0.0f : dbGain (mdb); if (mainG < 0) mainG = mt;
            const float* gate = gestures.gate();      // the end of a gesture: for the synth only. Cabal FX must add its live input after this gain, or keep it out of buf and dir, never through it
            const float m1 = mainG + (mt - mainG) * 0.2f; limiter.setCeiling (dbGain (std::min (0.0f, hostMod[(size_t) pCeiling])));
            const bool subsonic = st.get (glob (uSubFilter)) > 0.5f, monoLow = st.get (glob (uMonoLow)) > 0.5f;
            for (int i = 0; i < kBlock; ++i)
            {
                const double g = (mainG + (m1 - mainG) * (float) (i + 1) / kBlock) * (gate ? gate[i] : 1.0f); double io[8] {}; for (int c = 0; c < nch; ++c) { const double x = (buf[c][i] + dir[c][i]) * g; io[c] = std::isfinite (x) ? x : 0.0; }
#if CABAL_FX
                { const double m = mainG + (m1 - mainG) * (float) (i + 1) / kBlock; for (int c = 0; c < nch; ++c) io[c] += live[c][i] * m; }
#endif
                floor.process (io, wide, subsonic, monoLow);
                if (epic.clipping (clip)) epic.clip (io, wide, dbGain (std::min (0.0f, hostMod[(size_t) pCeiling])), clip);
                spec[(size_t) specAt] = (float) (0.5 * (io[0] + io[1])); specAt = (specAt + 1) & 2047;
                limiter.process (io, wide); auto& o = outFifo[(size_t) i]; for (int c = 0; c < 8; ++c) { o[(size_t) c] = std::fabs (io[c]) < 1e-15 ? 0.0 : io[c]; speaker[c] = std::max (speaker[c] * 0.9995f, std::fabs ((float) io[c])); }
            }
            mainG = m1;
            const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); cpu += ((float) (took * sr / kBlock) - cpu) * 0.01f;
        }

        const Voice* lead() const
        {
            if (s.newest >= 0 && voices[(size_t) s.newest].active) return &voices[(size_t) s.newest];
#if CABAL_BENCH && CABAL_FX
            for (const auto& v : voices) if (v.active && v.held) return &v;      // the bench's silent note: the modulators run between hits
#endif
            return nullptr;
        }
        float val (int c) const { const auto* v = lead(); return v != nullptr && v->mod.moved (c) ? v->mod.value (c) : c < kNumParams ? hostBlock[(size_t) c] : s.st->get (c); }       // as the newest note's matrix has it

        // The gains of one point round the listener, equal power between the two speakers next to it. 7.1 here is 30, 90 and 145 degrees (the kit's own has the rears at 150), 5.1 is 30 and 110
        void point (sk::Pan& p, float deg) const
        {
            if (spatial.binaural()) { spatial.place (p, deg * 0.01745329, 0, 1, 0); return; }
            struct Sp { float at; int v; }; static const Sp five[5] = { {-110,3},{-30,0},{0,2},{30,1},{110,4} }, seven[7] = { {-145,5},{-90,3},{-30,0},{0,2},{30,1},{90,4},{145,6} };
            const bool big = spatial.channels() == 7; const Sp* q = big ? seven : five; const int n = big ? 7 : 5; for (auto& g : p.g) g = 0; deg -= 360 * std::floor ((deg + 180) / 360);
            for (int a = 0; a < n; ++a)
            {
                const auto& x = q[a]; const auto& y = q[(a + 1) % n]; const float gap = y.at - x.at + (a + 1 == n ? 360.0f : 0.0f); float d = deg - x.at; if (d < 0) d += 360; if (d > gap) continue;
                const double t = d / gap * 1.5707963267949; p.g[x.v] = d == gap ? 0 : std::cos (t); p.g[y.v] = d == 0 ? 0 : d == gap ? 1 : std::sin (t); return;
            }
        }
        // Left and right as two points, half the width either side. Both what the two share and what they differ in keep the power they have in stereo, so a layer is as loud
        // anywhere round the circle and at any width; under 30 degrees what differs goes, until at 0 it is one point.
        void pairOf (sk::Pan& l, sk::Pan& r, float az, float width) const
        {
            point (l, az - 0.5f * width); point (r, az + 0.5f * width); const int n = spatial.channels(); double mm = 0, dd = 0; for (int v = 0; v < n; ++v) { const double m = l.g[v] + r.g[v], d = l.g[v] - r.g[v]; mm += m * m; dd += d * d; }
            const double keep = std::min (1.0f, width / 30), gm = mm > 1e-3 ? std::sqrt (2 / mm) : 1, gd = dd > 1e-9 ? std::sqrt (2 * keep / dd) : 0; if (std::fabs (gm - 1) < 1e-9 && std::fabs (gd - 1) < 1e-9) return;
            for (int v = 0; v < n; ++v) { const double m = 0.5 * gm * (l.g[v] + r.g[v]), d = 0.5 * gd * (l.g[v] - r.g[v]); l.g[v] = m + d; r.g[v] = m - d; }
        }

        // one stereo sound into the room: farther is quieter and, if asked, duller. move: the first of a block's calls for this place
        void placeOne (Place& p, const float* sl, const float* sr2, float az, float di, float width, float lfeDb, bool dull, bool move, float& zl, float& zr, sk::Bus* b, float* low, bool& anyLow)
        {
            const int nv = spatial.channels(); sk::Pan tl, tr; pairOf (tl, tr, az, width);
            const float g = std::pow (2.0f / std::max (1.0f, di), 0.8f), lg = lfeDb <= -59.95f ? 0.0f : dbGain (lfeDb);
            const float k = dull && di > 2 ? 1 - std::exp (-6.2831853f * (float) std::min (sr * 0.45, 20000 * std::pow (2.0 / di, 1.2)) / (float) sr) : 1.0f;
            if (p.fresh) { p.l = p.l0 = tl; p.r = p.r0 = tr; p.gain = p.g0 = g; p.lpK = p.k0 = k; p.lfe = p.f0 = lg; p.fresh = false; }
            else if (move)
            {
                const float q = 0.1f; p.l0 = p.l; p.r0 = p.r; p.g0 = p.gain; p.f0 = p.lfe; p.k0 = p.lpK; sk::approach (p.l, tl, q, nv); sk::approach (p.r, tr, q, nv);
                p.gain += (g - p.gain) * q; p.lfe += (lg - p.lfe) * q; p.lpK += (k - p.lpK) * q; if (std::fabs (k - p.lpK) < 1e-4f) p.lpK = k; if (std::fabs (g - p.gain) < 1e-6f) p.gain = g; if (std::fabs (lg - p.lfe) < 1e-7f) p.lfe = lg;
                for (int v = 0; v < nv; ++v) { if (std::fabs (p.l.g[v] - tl.g[v]) < 1e-7) p.l.g[v] = tl.g[v]; if (std::fabs (p.r.g[v] - tr.g[v]) < 1e-7) p.r.g[v] = tr.g[v]; }
            }
            if (sl == nullptr) return;
            for (int i = 0; i < kBlock; ++i)
            {
                const float t = (float) (i + 1) / kBlock, gg = p.g0 + (p.gain - p.g0) * t, kk = p.k0 + (p.lpK - p.k0) * t; if (kk >= 1) { zl = sl[i]; zr = sr2[i]; } else { zl += (sl[i] - zl) * kk; zr += (sr2[i] - zr) * kk; }
                const float xl = zl * gg, xr = zr * gg;
                for (int v = 0; v < nv; ++v) b[i].v[v] += xl * (p.l0.g[v] + (p.l.g[v] - p.l0.g[v]) * t) + xr * (p.r0.g[v] + (p.r.g[v] - p.r0.g[v]) * t);
                low[i] += (xl + xr) * (p.f0 + (p.lfe - p.f0) * t);
            }
            if (std::fabs (zl) < 1e-15f) zl = 0;
            if (std::fabs (zr) < 1e-15f) zr = 0;
            anyLow = anyLow || p.f0 > 0 || p.lfe > 0;
        }
        // the points of the room onto the speakers; the LFE has only what the layers send to it, low-passed at 110 Hz
        void toSpeakers (const sk::Bus* b, const float* low, bool anyLow, float* z, float (&o)[8][kBlock], bool head)
        {
            const int nv = spatial.channels(); static const int five[5] = { 0, 1, 2, 4, 5 }, seven[7] = { 0, 1, 2, 4, 5, 6, 7 }; const float k = 1 - std::exp (-6.2831853f * 110 / (float) sr);
            for (int i = 0; i < kBlock; ++i)
            {
                double x[8] {};
                if (! spatial.binaural()) for (int v = 0; v < nv; ++v) x[nv == 5 ? five[v] : seven[v]] += b[i].v[v];
                else if (head) spatial.render (b[i], x);
                else for (int v = 0; v < nv; ++v) { const double a = std::sin (spatial.azimuth (v)); x[0] += b[i].v[v] * std::sqrt (0.5 - 0.5 * a); x[1] += b[i].v[v] * std::sqrt (0.5 + 0.5 * a); }
                if (! spatial.binaural() && (anyLow || z[1] != 0)) { z[0] += (low[i] - z[0]) * k; z[1] += (z[0] - z[1]) * k; if (std::fabs (z[1]) < 1e-12f) z[0] = z[1] = 0; x[3] += z[1] * lfeTrim; }
                for (int c = 0; c < 8; ++c) o[c][i] = (float) x[c];
            }
        }
        // where a layer is now: its angle, distance and width as the newest note's matrix and gesture have them, or its direction from the mix pad's point
        View::Spot spotOf (int l) const
        {
            if (moving (l)) { const auto& q = fpan[(size_t) l]; if (! q.fresh) return { q.angle, q.distance, q.width, 0 }; }
            View::Spot w; w.angle = val (layerS (l, sAzimuth)); w.distance = val (layerS (l, sDistance)); w.width = val (layerS (l, sWidth));
            if (s.st->get (glob (uFollowPad)) > 0.5f)
            {
                const auto* n = lead(); const float px = n ? n->padX : hostBlock[(size_t) pPadX], py = n ? n->padY : hostBlock[(size_t) pPadY]; float lx, ly; padLayer (l, lx, ly); const float dx = lx - px, dy = ly - py, far = std::sqrt (dx * dx + dy * dy);
                w.distance = 1 + 3 * far; if (far > 1e-4f) { const float a = std::atan2 (dx, dy) * 57.29578f + w.angle; w.angle = a - 360 * std::floor ((a + 180) / 360); }      // Angle turns it on from there
            }
            return w;
        }
        // ---- the flight
        bool moving (int l) const { const Flight* f = flights.flight(); return f != nullptr && ((f->layers >> l) & 1); }
        // one moving layer: air, tone and level, then its place; in stereo balance and width, else two points round the room
        void flyOne (int l, float (&buf)[8][kBlock], float (&dir)[8][kBlock], sk::Bus* bf, sk::Bus* bd, float* lowF, float* lowD, bool& anyF, bool& anyD)
        {
            const float* in[4] = { s.fx[l].l + kBlock, s.fx[l].r + kBlock, s.dir[l].l + kBlock, s.dir[l].r + kBlock };
            flySlot (l, fpan[(size_t) l], in, val (layerS (l, sAzimuth)), val (layerS (l, sDistance)), val (layerS (l, sWidth)), val (layerS (l, sLfe)), buf, dir, bf, bd, lowF, lowD, anyF, anyD);
        }
        void flySlot (int l, FPan& p, const float* const (&in)[4], float azimuth, float distance, float knob, float lfeDb, float (&buf)[8][kBlock], float (&dir)[8][kBlock], sk::Bus* bf, sk::Bus* bd, float* lowF, float* lowD, bool& anyF, bool& anyD)
        {
            const Flight& f = *flights.flight(); const bool stereo = spatial.stereo(); const int nv = spatial.channels();
            alignas (32) float x[4][kBlock]; FlightRun::Pos at; flights.process (l, in, x, at);
            // the direction is a point inside the circle: it shrinks towards the middle near the listener, so a pass over the head crosses it instead of jumping round
            const float r0 = 0.5f + 1.5f * f.size, len = std::sqrt (at.x * at.x + at.y * at.y + r0 * r0), turn = azimuth * 0.01745329f, c = std::cos (turn), sn = std::sin (turn);
            const float ux = at.x / len, uy = at.y / len, tx = ux * c + uy * sn, ty = uy * c - ux * sn, follow = p.fresh ? 1.0f : 1 - std::exp (-(float) kBlock / ((float) sr * (0.01f + 0.15f * f.size)));
            p.vx += (tx - p.vx) * follow; p.vy += (ty - p.vy) * follow;
            const float d = (float) flightFar ({ at.x, at.y }) * distance * 0.5f, r1 = 1 + f.size, h = std::sqrt (d * d + r1 * r1), prox = r1 / h, gain = std::pow (2.0f / h, 0.8f);
            const float width = knob + std::max (0.0f, 150 - knob) * prox * prox * (0.3f + 0.7f * f.size);
            float fc = std::min (std::min (20000.0f, 0.45f * (float) sr), 24000 / (1 + d * 0.1f)); if (stereo) fc *= 1 - 0.5f * std::max (0.0f, -p.vy);
            const float air = 1 - std::exp (-6.2831853f * fc / (float) sr), hf = std::pow (10.0f, f.tone * 12 * (2 / (1 + d / 3) - 1) / 20), kt = 1 - std::exp (-6.2831853f * 1500 / (float) sr);
            const float lfe = lfeDb <= -59.95f ? 0.0f : dbGain (lfeDb), deg = std::atan2 (p.vx, p.vy) * 57.29578f;
            const float pan = std::max (-1.0f, std::min (1.0f, p.vx)), gl = 1.41421356f * std::cos ((pan + 1) * 0.78539816f), gr = 1.41421356f * std::sin ((pan + 1) * 0.78539816f), side = std::min (1.5f, knob / 30) * (0.3f + 0.7f * prox);
            sk::Pan nl, nr; if (! stereo) pairOf (nl, nr, deg, width);
            p.angle = deg; p.distance = d; p.width = width; p.x = at.x; p.y = at.y; p.speed = at.speed;
            if (p.fresh) { p.l = nl; p.r = nr; p.gain = gain; p.air = air; p.hf = hf; p.lfe = lfe; p.gl = gl; p.gr = gr; p.side = side; for (int k = 0; k < 4; ++k) p.lp[k] = p.tl[k] = 0; p.fresh = false; }
            const FPan was = p; const float q = 0.15f;
            if (! stereo) { sk::approach (p.l, nl, q, nv); sk::approach (p.r, nr, q, nv); }
            p.gain += (gain - p.gain) * q; p.air += (air - p.air) * q; p.hf += (hf - p.hf) * q; p.lfe += (lfe - p.lfe) * q; p.gl += (gl - p.gl) * q; p.gr += (gr - p.gr) * q; p.side += (side - p.side) * q;
            for (int i = 0; i < kBlock; ++i)
            {
                const float t = (float) (i + 1) / kBlock, g = was.gain + (p.gain - was.gain) * t, k = was.air + (p.air - was.air) * t, hi = was.hf + (p.hf - was.hf) * t; float y[4];
                for (int c4 = 0; c4 < 4; ++c4) { p.lp[c4] += (x[c4][i] - p.lp[c4]) * k; p.tl[c4] += (p.lp[c4] - p.tl[c4]) * kt; y[c4] = (p.tl[c4] + (p.lp[c4] - p.tl[c4]) * hi) * g; }
                for (int pair = 0; pair < 2; ++pair)
                {
                    const float a = y[2 * pair], b = y[2 * pair + 1];
                    if (stereo)
                    {
                        const float m = 0.5f * (a + b), sd = 0.5f * (a - b) * (was.side + (p.side - was.side) * t); float (*const o)[kBlock] = pair == 0 ? buf : dir;
                        o[0][i] += (m + sd) * (was.gl + (p.gl - was.gl) * t); o[1][i] += (m - sd) * (was.gr + (p.gr - was.gr) * t);
                    }
                    else
                    {
                        sk::Bus& o = (pair == 0 ? bf : bd)[i]; for (int v = 0; v < nv; ++v) o.v[v] += a * (was.l.g[v] + (p.l.g[v] - was.l.g[v]) * t) + b * (was.r.g[v] + (p.r.g[v] - was.r.g[v]) * t);
                        (pair == 0 ? lowF : lowD)[i] += (a + b) * (was.lfe + (p.lfe - was.lfe) * t);
                    }
                }
            }
            for (int k = 0; k < 4; ++k) { if (std::fabs (p.lp[k]) < 1e-15f) p.lp[k] = 0; if (std::fabs (p.tl[k]) < 1e-15f) p.tl[k] = 0; }
            if (p.lfe > 0 || was.lfe > 0) anyF = anyD = true;
        }
        void placeFlight (float (&buf)[8][kBlock], float (&dir)[8][kBlock])
        {
            const bool stereo = spatial.stereo(), dull = s.st->get (glob (uFarDull)) > 0.5f; sk::Bus bf[kBlock], bd[kBlock];
            if (! stereo) for (int i = 0; i < kBlock; ++i) { spatial.begin (bf[i]); spatial.begin (bd[i]); }
            alignas (32) float lowF[kBlock] {}, lowD[kBlock] {}; bool anyF = false, anyD = false;
            if (stereo) for (int i = 0; i < kBlock; ++i) { buf[0][i] = s.sumFx.l[kBlock + i]; buf[1][i] = s.sumFx.r[kBlock + i]; dir[0][i] = s.sumDir.l[kBlock + i]; dir[1][i] = s.sumDir.r[kBlock + i]; }
            for (int l = 0; l < kLayers; ++l)
            {
                if (moving (l)) { flyOne (l, buf, dir, bf, bd, lowF, lowD, anyF, anyD); continue; }
                fpan[(size_t) l].fresh = true;
                if (stereo) { for (int i = 0; i < kBlock; ++i) { buf[0][i] += s.fx[l].l[kBlock + i]; buf[1][i] += s.fx[l].r[kBlock + i]; dir[0][i] += s.dir[l].l[kBlock + i]; dir[1][i] += s.dir[l].r[kBlock + i]; } continue; }
                auto& p = place[(size_t) l]; const auto w = spotOf (l); const float lfe = val (layerS (l, sLfe));
                placeOne (p, s.fx[l].l + kBlock, s.fx[l].r + kBlock, w.angle, w.distance, w.width, lfe, dull, true, p.lpL, p.lpR, bf, lowF, anyF);
                placeOne (p, s.dir[l].l + kBlock, s.dir[l].r + kBlock, w.angle, w.distance, w.width, lfe, dull, false, p.dL, p.dR, bd, lowD, anyD);
            }
            if (! stereo) { toSpeakers (bf, lowF, anyF, lfeZ, buf, true); toSpeakers (bd, lowD, anyD, lfeZ + 2, dir, false); }
        }
        void placeAll (const Shared::Bus* bus, float (&o)[8][kBlock], bool main)
        {
            const bool dull = s.st->get (glob (uFarDull)) > 0.5f; sk::Bus b[kBlock]; for (auto& x : b) spatial.begin (x);
            alignas (32) float low[kBlock] {}; bool anyLow = false;
            for (int l = 0; l < kLayers; ++l)
            {
                auto& p = place[(size_t) l]; const auto& u = bus[l]; if (! u.any && ! main) continue;
                const auto w = spotOf (l); placeOne (p, u.any ? u.l + kBlock : nullptr, u.r + kBlock, w.angle, w.distance, w.width, val (layerS (l, sLfe)), dull, main, main ? p.lpL : p.dL, main ? p.lpR : p.dR, b, low, anyLow);
            }
            toSpeakers (b, low, anyLow, main ? lfeZ : lfeZ + 2, o, main);
        }
#if CABAL_FX
        // The Input: stereo stays stereo; a surround track keeps its own channels; a stereo track in a surround output has a place like a layer (30 degrees either side at first: the two front speakers)
        void placeInput (float (&o)[8][kBlock], int nch, bool fly)
        {
            const auto& x = input.x; auto& p = place[(size_t) kInput]; const int n = input.channels;
            if (fly) { flyInput (o, nch); return; }
            inPan.fresh = true;
            if (nch <= 2)
            {
                for (int i = 0; i < kBlock; ++i) { o[0][i] = x[0][i]; o[1][i] = x[1][i]; }
                if (n > 2) for (int i = 0; i < kBlock; ++i) { o[0][i] += 0.70710678f * (x[2][i] + x[4][i] + x[6][i]); o[1][i] += 0.70710678f * (x[2][i] + x[5][i] + x[7][i]); }
                return;
            }
            sk::Bus b[kBlock]; for (auto& y : b) spatial.begin (y); alignas (32) float low[kBlock] {}; bool anyLow = false;
            if (n > 2)
            {
                for (int c = 0; c < 8; ++c) for (int i = 0; i < kBlock; ++i) o[c][i] = x[c][i];
                if (nch == 6 && n > 6) for (int i = 0; i < kBlock; ++i) { o[4][i] += o[6][i]; o[5][i] += o[7][i]; o[6][i] = o[7][i] = 0; }
                return;
            }
            placeOne (p, x[0], x[1], val (inputS (iAzimuth)), val (inputS (iDistance)), val (inputS (iWidth)), val (inputS (iLfe)), s.st->get (glob (uFarDull)) > 0.5f, true, p.lpL, p.lpR, b, low, anyLow);
            toSpeakers (b, low, anyLow, inLow, o, false);
        }
        // the Input on the flight: folded to two, then as a layer. It is added after the gesture's gate like the still Input, so the final fade never touches it
        void flyInput (float (&o)[8][kBlock], int nch)
        {
            const auto& x = input.x; alignas (32) float two[2][kBlock], none[8][kBlock] {}; const int n = input.channels;
            for (int i = 0; i < kBlock; ++i) { two[0][i] = x[0][i]; two[1][i] = x[1][i]; }
            if (n > 2) for (int i = 0; i < kBlock; ++i) { two[0][i] += 0.70710678f * (x[2][i] + x[4][i] + x[6][i]); two[1][i] += 0.70710678f * (x[2][i] + x[5][i] + x[7][i]); }
            sk::Bus b[kBlock], unused[kBlock]; alignas (32) float low[kBlock] {}, lowNone[kBlock] {}; bool anyLow = false, anyNone = false;
            if (nch > 2) for (int i = 0; i < kBlock; ++i) { spatial.begin (b[i]); spatial.begin (unused[i]); }
            const float* in[4] = { two[0], two[1], nullptr, nullptr };
            flySlot (FlightRun::kIn, inPan, in, val (inputS (iAzimuth)), val (inputS (iDistance)), val (inputS (iWidth)), val (inputS (iLfe)), o, none, b, unused, low, lowNone, anyLow, anyNone);
            if (nch > 2) toSpeakers (b, low, anyLow, inLow, o, false);
        }
        float inLow[2] = {};
#endif

        Filters::Set hostSet (int f) const
        {
            Filters::Set x; const State& st = *s.st; const auto& h = hostBlock; x.on = st.get (filterS (f, gOn)) > 0.5f; x.type = (int) (st.get (filterS (f, gType)) + 0.5f);
            x.cutoffHz = h[(size_t) filterP (f, fCutoff)]; x.reso = h[(size_t) filterP (f, fReso)] * 0.01f; x.driveDb = h[(size_t) filterP (f, fDrive)]; x.own = h[(size_t) filterP (f, fOwn)] * 0.01f; x.mix = h[(size_t) filterP (f, fMix)] * 0.01f;
            x.pan = h[(size_t) filterP (f, fPan)] * 0.01f; x.levelDb = h[(size_t) filterP (f, fLevel)]; x.spread = h[(size_t) spreadP (f)] * 0.01f; return x;
        }
        // the output's spectrum, dB, for the window
        void spectrum (float* db, const float* hz)
        {
            constexpr int N = 2048; float re[N], im[N];
            for (int i = 0; i < N; ++i) { int j = 0; for (int b = 0; b < 11; ++b) j |= ((i >> b) & 1) << (10 - b); const float w = 0.5f - 0.5f * (i < 1024 ? cosT[(size_t) i] : -cosT[(size_t) (i - 1024)]); re[j] = spec[(size_t) ((specAt + i) & 2047)] * w; im[j] = 0; }
            for (int len = 2; len <= N; len *= 2) { const int h = len / 2, st = N / len; for (int a = 0; a < N; a += len) for (int k = 0; k < h; ++k) { const float c = cosT[(size_t) (k * st)], q = -sinT[(size_t) (k * st)], x = re[a + k + h] * c - im[a + k + h] * q, y = re[a + k + h] * q + im[a + k + h] * c; re[a + k + h] = re[a + k] - x; im[a + k + h] = im[a + k] - y; re[a + k] += x; im[a + k] += y; } }
            for (int i = 0; i < 128; ++i)
            {
                const float lo = hz[i] * 0.973f * N / (float) sr, hi = hz[i] * 1.028f * N / (float) sr; float m = 0;
                for (int k = std::max (1, (int) lo); k <= std::min (N / 2 - 1, std::max ((int) hi, (int) lo + 1)); ++k) m = std::max (m, re[k] * re[k] + im[k] * im[k]);
                db[i] = 10 * std::log10 (m * (16.0f / ((float) N * (float) N)) + 1e-12f);
            }
        }
    };
}
