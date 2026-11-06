#pragma once

// Sporedom simulation (plain C++, no JUCE, no allocation after construction, deterministic).
//
// A village of mushroom folk that grows only while audio plays. The engine calls step() every
// 0.1 s of *audio* time that was loud enough to count and the village is not paused; nothing else
// moves it (the editor animates the folk by itself so they never freeze, but that is only drawing).
//
//   Prosperity P (0..1)  runs from an empty clearing to the fullest village in about an hour of
//                        playing audio at Growth 100% when the folk are in a good mood; a gloomy
//                        village is slower (about 25%), a cheerful one faster. Every building in
//                        the table below unlocks at its own P; builders then put it up.
//   Folk                 up to 24, each with a trait, a job, needs (hunger, rest, company), a mood,
//                        and an affinity to every other (their chemistry is fixed by their ids;
//                        time spent together moves affinity toward it: friends, rivals, couples).
//   Seasons              spring, summer, autumn, winter; Season Length is in seconds of audio.
//   Events               loud peaks build a storm that damages one building (never destroys it:
//                        builders repair it); a festival in autumn when the market is running.
//   Output               smoothed activity of every kind of building, the mood, the season, etc.
//                        (see Out), which the audio engine maps to its effect chain.
//
// Everything is a plain struct, so the whole state can be saved and restored as text.

#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace spd
{
    constexpr int kMaxVill = 24, kMaxThing = 48;
    constexpr double kDt = 0.1, kDayLen = 90.0, kFullHour = 3600.0;

    enum Kind : uint8_t { kNone, kCampfire, kWell, kCottage, kTall, kBarn, kStall, kStore, kBakery, kForge, kTavern, kTower, kMill, kField, kNumKinds };
    enum Job : uint8_t { jIdle, jFarmer, jBaker, jMerchant, jSmith, jMiller, jPriest, jKeeper, jBuilder, jNumJobs };
    enum Task : uint8_t { tIdle, tWork, tEat, tRest, tSocial, tWander, tArgue, tFlee, kNumTasks };
    enum Trait : uint8_t { trHardworking, trSocial, trGrumpy, trDreamy };
    enum Season : uint8_t { sSpring, sSummer, sAutumn, sWinter };
    // indices of Out::v
    enum OutIndex { oWell, oBakery, oStall, oStore, oForge, oTavern, oTower, oMill, oBarn, oFarm, oHomes, oMood, oBusy, oNight, oStorm, oFestival, oFriends, kNumOut };

    struct Slot { Kind kind; uint8_t layer; int16_t x; float unlock; uint8_t crop; };
    // layer 0 = front street, 1 = mid terrace, 2 = far hills; x in scene pixels (0..447)
    inline const Slot kSlots[] =
    {
        { kField, 1, 34, 0.00f, 0 },  { kCampfire, 0, 66, 0.00f, 0 },
        { kWell, 0, 22, 0.02f, 0 },   { kCottage, 1, 126, 0.04f, 0 }, { kField, 1, 90, 0.06f, 1 },   { kCottage, 1, 186, 0.08f, 0 }, { kBarn, 1, 40, 0.10f, 0 },
        { kStall, 0, 130, 0.14f, 0 }, { kField, 1, 139, 0.16f, 2 },   { kBakery, 0, 270, 0.18f, 0 }, { kCottage, 1, 352, 0.20f, 0 }, { kStall, 0, 170, 0.22f, 0 },
        { kField, 1, 185, 0.24f, 3 }, { kStore, 1, 262, 0.27f, 0 },   { kTall, 0, 326, 0.30f, 0 },    { kField, 1, 226, 0.33f, 4 },   { kForge, 0, 376, 0.36f, 0 },
        { kStall, 0, 210, 0.38f, 0 }, { kTall, 1, 306, 0.40f, 0 },    { kField, 1, 43, 0.42f, 5 },    { kTavern, 1, 400, 0.45f, 0 },  { kField, 1, 118, 0.48f, 6 },
        { kCottage, 1, 444, 0.50f, 0 }, { kTower, 0, 424, 0.55f, 0 }, { kField, 1, 199, 0.58f, 7 },
        { kCottage, 2, 96, 0.62f, 0 }, { kMill, 2, 52, 0.64f, 0 },    { kCottage, 2, 162, 0.68f, 0 }, { kTall, 2, 130, 0.70f, 0 },    { kCottage, 2, 262, 0.74f, 0 },
        { kBarn, 2, 214, 0.76f, 0 },  { kCottage, 2, 342, 0.80f, 0 }, { kTall, 2, 384, 0.84f, 0 },    { kCottage, 2, 424, 0.86f, 0 }, { kTower, 2, 300, 0.90f, 0 },
    };
    constexpr int kNumSlots = (int) (sizeof (kSlots) / sizeof (kSlots[0]));
    static_assert (kNumSlots <= kMaxThing, "too many slots");

    // seconds of builders' work (one builder) to put a building up
    inline double buildSeconds (Kind k)
    {
        switch (k) { case kCampfire: return 1; case kWell: return 25; case kField: return 15; case kStall: return 20; case kCottage: return 40; case kBarn: return 45; case kStore: return 50;
                     case kBakery: return 55; case kForge: return 60; case kTall: return 70; case kTavern: return 70; case kMill: return 80; case kTower: return 100; default: return 30; }
    }
    inline bool isHome (Kind k) { return k == kCottage || k == kTall; }
    inline int homeCapacity (Kind k) { return k == kCottage ? 2 : (k == kTall ? 4 : 0); }
    inline Job jobFor (Kind k)
    {
        switch (k) { case kField: return jFarmer; case kBakery: return jBaker; case kStall: case kStore: return jMerchant; case kForge: return jSmith;
                     case kMill: return jMiller; case kTower: return jPriest; case kTavern: return jKeeper; default: return jIdle; }
    }

    struct Thing { float progress = 0, damage = 0, staff = 0, workerMood = 0.5f; };
    struct Vill
    {
        float x = 0, targetX = 0, hunger = 0.2f, tired = 0.1f, social = 0.6f, mood = 0.3f, taskT = 0, scared = 0, event = 0;
        uint8_t alive = 0, layer = 0, targetLayer = 0, job = jIdle, task = tIdle, trait = 0, cap = 0;
        int8_t home = -1, work = -1, partner = -1, dir = 1;
    };
    struct Out { float v[kNumOut] = {}; int season = 0; float seasonT = 0; };
    struct State
    {
        uint32_t version = 1, rng = 1u, seed = 1u;
        double time = 0, seasonT = 0, dayT = 0, stormT = 0, stormCool = 0, festT = 0, spawnT = 0, assignT = 0;
        float P = 0, food = 1.0f, goods = 0, coin = 0, stormCharge = 0;
        int32_t season = 0, year = 0, festYear = -1;
        Thing things[kMaxThing];
        Vill v[kMaxVill];
        float aff[kMaxVill][kMaxVill];
        Out out;
    };

    struct In { double growth = 1.0, seasonLen = 480.0; float lean = 0.0f, peak = 0.0f; };

    struct View
    {
        float P = 0, mood = 0, food = 0, dayT = 0, seasonT = 0, storm = 0, festival = 0;
        int season = 0, year = 0, pop = 0, built = 0, total = kNumSlots, friends = 0, rivals = 0;
        float progress[kMaxThing] = {}, damage[kMaxThing] = {};
        struct V { float x, mood, scared; uint8_t layer, task, job, cap, trait; int8_t dir; uint8_t alive; } v[kMaxVill] = {};
        int pairA[4] = { -1, -1, -1, -1 }, pairB[4] = { -1, -1, -1, -1 };
        float out[kNumOut] = {};
    };

    class Sim
    {
    public:
        Sim() { reset (1u); }

        void reset (uint32_t seed)
        {
            s = State();
            s.seed = seed ? seed : 1u; s.rng = s.seed * 2654435761u + 12345u; if (s.rng == 0) s.rng = 1u;
            for (int i = 0; i < kMaxVill; ++i) for (int j = 0; j < kMaxVill; ++j) s.aff[i][j] = 0.0f;
            for (int i = 0; i < kNumSlots; ++i) s.things[i] = Thing();
            s.things[0].progress = 1.0f; s.things[1].progress = 1.0f;     // the wheat field and the campfire
            for (int i = 0; i < 3; ++i) spawn();
            s.spawnT = 0.0;
        }

        const State& state() const { return s; }

        // Calm: everyone is soothed (moods, fright, any storm); buildings and relationships stay as they are.
        void calm()
        {
            for (auto& v : s.v) if (v.alive) { v.scared = 0.0f; v.event = 0.0f; if (v.mood < 0.3f) v.mood = 0.3f; if (v.hunger > 0.5f) v.hunger = 0.5f; }
            s.stormT = 0.0; s.stormCharge = 0.0f; s.stormCool = std::fmax (s.stormCool, 60.0);
        }

        // One tick of 0.1 s of audio time.
        void step (const In& in)
        {
            const double dt = kDt;
            s.time += dt;
            const double sl = in.seasonLen < 30.0 ? 30.0 : in.seasonLen;
            s.seasonT += dt;
            if (s.seasonT >= sl) { s.seasonT -= sl; s.season = (s.season + 1) & 3; if (s.season == 0) ++s.year; }
            s.dayT += dt / kDayLen; if (s.dayT >= 1.0) s.dayT -= 1.0;
            const bool night = s.dayT > 0.78;

            // prosperity: a happy, fed village grows faster
            const float mood = villageMood();
            const float health = clamp (0.5f + 0.5f * mood, 0.0f, 1.0f) * (s.food > 0.05f ? 1.0f : 0.6f);
            const double f = (0.6 + 0.4 * health) / (0.6 + 0.4 * 0.75);
            s.P = (float) std::fmin (1.0, (double) s.P + in.growth / kFullHour * f * dt);

            // storms: a few seconds of loud peaks gather a storm
            s.stormCool = std::fmax (0.0, s.stormCool - dt);
            if (in.peak > 0.9f) s.stormCharge += (float) (0.25 * dt); else s.stormCharge = std::fmax (0.0f, s.stormCharge - (float) (0.05 * dt));
            if (s.stormCharge >= 1.0f && s.stormCool <= 0.0 && s.stormT <= 0.0) startStorm();
            if (s.stormT > 0.0) { s.stormT -= dt; if (s.stormT <= 0.0) s.stormT = 0.0; }
            // the autumn festival
            if (s.season == sAutumn && s.festYear != s.year && s.festT <= 0.0 && mood > 0.25f && countBuilt (kStall) >= 2) { s.festT = 60.0; s.festYear = s.year; }
            if (s.festT > 0.0) s.festT = std::fmax (0.0, s.festT - dt);

            // population and jobs
            s.spawnT += dt;
            const int target = 3 + (int) std::lround (s.P * 18.0f);
            if (alive() < target && s.food >= 0.3f && s.spawnT >= 20.0) { spawn(); s.spawnT = 0.0; }
            s.assignT += dt;
            if (s.assignT >= 5.0) { s.assignT = 0.0; assignJobs(); assignHomes(); }

            construct (dt);
            for (int i = 0; i < kMaxVill; ++i) if (s.v[i].alive) updateVill (i, in, night, dt);
            produce (dt);
            relationships (dt);
            outputs (in, dt);
        }

        // advance by an amount of audio time (the engine keeps the remainder)
        void fillView (View& vw) const
        {
            vw.P = s.P; vw.mood = villageMood(); vw.food = s.food; vw.dayT = (float) s.dayT; vw.season = s.season; vw.year = s.year;
            vw.seasonT = s.out.seasonT; vw.storm = s.stormT > 0.0 ? 1.0f : 0.0f; vw.festival = s.festT > 0.0 ? 1.0f : 0.0f;
            vw.pop = alive(); vw.built = 0; vw.friends = 0; vw.rivals = 0;
            for (int i = 0; i < kNumSlots; ++i) { vw.progress[i] = s.things[i].progress; vw.damage[i] = s.things[i].damage; if (s.things[i].progress >= 1.0f) ++vw.built; }
            for (int i = 0; i < kMaxVill; ++i)
            {
                const Vill& a = s.v[i]; auto& o = vw.v[i];
                o = { a.x, a.mood, a.scared, a.layer, a.task, a.job, a.cap, a.trait, a.dir, a.alive };
            }
            float best[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
            for (int i = 0; i < kMaxVill; ++i) for (int j = i + 1; j < kMaxVill; ++j)
            {
                if (! (s.v[i].alive && s.v[j].alive)) continue;
                const float a = s.aff[i][j];
                if (a > 0.5f) ++vw.friends;
                if (a < -0.3f) ++vw.rivals;
                for (int k = 0; k < 4; ++k) if (a > best[k]) { for (int m = 3; m > k; --m) { best[m] = best[m - 1]; vw.pairA[m] = vw.pairA[m - 1]; vw.pairB[m] = vw.pairB[m - 1]; } best[k] = a; vw.pairA[k] = i; vw.pairB[k] = j; break; }
            }
            for (int i = 0; i < kNumOut; ++i) vw.out[i] = s.out.v[i];
        }

        //======================================================================
        // Save / load as text: every field in a fixed order, little-endian, as hex (so it does not depend on the
        // compiler's struct layout and a project opens the same on every system).
        std::string save() const { return encode (s); }
        static std::string encode (State copy)
        {
            Writer w; visit (w, copy);
            static const char* hexd = "0123456789abcdef";
            std::string r = "spd2:"; r.reserve (5 + w.bytes.size() * 2);
            for (unsigned char c : w.bytes) { r += hexd[c >> 4]; r += hexd[c & 15]; }
            return r;
        }
        bool load (const std::string& t)
        {
            State n;
            if (! parse (t, n)) return false;
            s = n;
            return true;
        }
        // The same, in two steps, so the slow part can run on another thread: parse() allocates, adopt() does not.
        static bool parse (const std::string& t, State& n)
        {
            if (t.size() < 5 || t.compare (0, 5, "spd2:") != 0 || ((t.size() - 5) & 1) != 0) return false;
            auto hv = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
            Reader r; r.bytes.resize ((t.size() - 5) / 2);
            for (size_t i = 0; i < r.bytes.size(); ++i)
            {
                const int a = hv (t[5 + 2 * i]), b = hv (t[6 + 2 * i]);
                if (a < 0 || b < 0) return false;
                r.bytes[i] = (unsigned char) (a * 16 + b);
            }
            n = State();
            visit (r, n);
            return ! r.failed && r.pos == r.bytes.size() && sane (n);
        }
        void adopt (const State& n) { s = n; }

    private:
        State s;

        struct Writer
        {
            std::vector<unsigned char> bytes;
            template <class T> void io (T& x) { unsigned char b[sizeof (T)]; std::memcpy (b, &x, sizeof (T)); bytes.insert (bytes.end(), b, b + sizeof (T)); }
        };
        struct Reader
        {
            std::vector<unsigned char> bytes; size_t pos = 0; bool failed = false;
            template <class T> void io (T& x) { if (pos + sizeof (T) > bytes.size()) { failed = true; return; } std::memcpy (&x, &bytes[pos], sizeof (T)); pos += sizeof (T); }
        };
        template <class A> static void visit (A& a, State& st)
        {
            a.io (st.version); a.io (st.rng); a.io (st.seed);
            a.io (st.time); a.io (st.seasonT); a.io (st.dayT); a.io (st.stormT); a.io (st.stormCool); a.io (st.festT); a.io (st.spawnT); a.io (st.assignT);
            a.io (st.P); a.io (st.food); a.io (st.goods); a.io (st.coin); a.io (st.stormCharge);
            a.io (st.season); a.io (st.year); a.io (st.festYear);
            for (auto& t : st.things) { a.io (t.progress); a.io (t.damage); a.io (t.staff); a.io (t.workerMood); }
            for (auto& v : st.v)
            {
                a.io (v.x); a.io (v.targetX); a.io (v.hunger); a.io (v.tired); a.io (v.social); a.io (v.mood); a.io (v.taskT); a.io (v.scared); a.io (v.event);
                a.io (v.alive); a.io (v.layer); a.io (v.targetLayer); a.io (v.job); a.io (v.task); a.io (v.trait); a.io (v.cap);
                a.io (v.home); a.io (v.work); a.io (v.partner); a.io (v.dir);
            }
            for (auto& r : st.aff) for (auto& x : r) a.io (x);
            for (auto& o : st.out.v) a.io (o);
            a.io (st.out.season); a.io (st.out.seasonT);
        }

        static float clamp (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
        static bool fin (double x) { return std::isfinite (x); }

        // a loaded state must never break the simulation
        static bool sane (State& n)
        {
            if (n.version != 1u || ! fin (n.time) || ! fin (n.seasonT) || ! fin (n.dayT) || ! fin (n.P)) return false;
            n.P = clamp (n.P, 0.0f, 1.0f); n.food = clamp (fin (n.food) ? n.food : 0.0f, 0.0f, 100.0f);
            n.season &= 3; if (n.year < 0 || n.year > 100000) n.year = 0;
            if (n.rng == 0) n.rng = 1u;
            n.dayT = n.dayT < 0.0 || n.dayT >= 1.0 ? 0.0 : n.dayT;
            for (auto& t : n.things) { t.progress = clamp (fin (t.progress) ? t.progress : 0.0f, 0.0f, 1.0f); t.damage = clamp (fin (t.damage) ? t.damage : 0.0f, 0.0f, 1.0f); t.staff = clamp (fin (t.staff) ? t.staff : 0.0f, 0.0f, 1.0f); t.workerMood = clamp (fin (t.workerMood) ? t.workerMood : 0.5f, 0.0f, 1.0f); }
            for (auto& v : n.v)
            {
                if (! fin (v.x) || ! fin (v.targetX)) { v.x = v.targetX = 60.0f; }
                v.x = clamp (v.x, 0.0f, 447.0f); v.targetX = clamp (v.targetX, 0.0f, 447.0f);
                if (v.layer > 2) v.layer = 0;
                if (v.targetLayer > 2) v.targetLayer = 0;
                if (v.job >= jNumJobs) v.job = jIdle;
                if (v.task >= kNumTasks) v.task = tIdle;
                v.trait &= 3; v.cap %= 7;
                v.hunger = clamp (fin (v.hunger) ? v.hunger : 0.0f, 0.0f, 1.0f); v.tired = clamp (fin (v.tired) ? v.tired : 0.0f, 0.0f, 1.0f);
                v.social = clamp (fin (v.social) ? v.social : 0.0f, 0.0f, 1.0f); v.mood = clamp (fin (v.mood) ? v.mood : 0.0f, -1.0f, 1.0f);
                v.scared = clamp (fin (v.scared) ? v.scared : 0.0f, 0.0f, 30.0f); v.event = clamp (fin (v.event) ? v.event : 0.0f, -1.0f, 1.0f); v.taskT = clamp (fin (v.taskT) ? v.taskT : 0.0f, 0.0f, 100.0f);
                if (v.home < -1 || v.home >= kNumSlots) v.home = -1;
                if (v.work < -1 || v.work >= kNumSlots) v.work = -1;
                if (v.partner < -1 || v.partner >= kMaxVill) v.partner = -1;
                v.dir = v.dir < 0 ? -1 : 1; v.alive = v.alive ? 1 : 0;
            }
            for (auto& r : n.aff) for (auto& a : r) a = clamp (fin (a) ? a : 0.0f, -1.0f, 1.0f);
            for (auto& o : n.out.v) o = clamp (fin (o) ? o : 0.0f, -1.0f, 1.0f);
            n.out.season &= 3; n.out.seasonT = clamp (fin (n.out.seasonT) ? n.out.seasonT : 0.0f, 0.0f, 1.0f);
            return true;
        }

        uint32_t rnd() { uint32_t x = s.rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s.rng = x; return x; }
        float uni() { return (float) (rnd() >> 8) * (1.0f / 16777216.0f); }

        int alive() const { int n = 0; for (auto& v : s.v) n += v.alive; return n; }
        int countBuilt (Kind k) const { int n = 0; for (int i = 0; i < kNumSlots; ++i) if (kSlots[i].kind == k && s.things[i].progress >= 1.0f) ++n; return n; }
        float villageMood() const
        {
            float m = 0; int n = 0;
            for (auto& v : s.v) if (v.alive) { m += v.mood; ++n; }
            return n ? m / (float) n : 0.0f;
        }
        static float chem (int a, int b)
        {
            if (a > b) { const int t = a; a = b; b = t; }
            uint32_t h = ((uint32_t) a * 73856093u) ^ ((uint32_t) b * 19349663u) ^ 0x9e3779b9u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            const float u = (float) (h >> 8) * (1.0f / 16777216.0f);
            if (u < 0.12f) return -0.9f + 0.5f * (u / 0.12f);
            if (u < 0.55f) return -0.1f + 0.5f * ((u - 0.12f) / 0.43f);
            return 0.4f + 0.5f * ((u - 0.55f) / 0.45f);
        }

        void spawn()
        {
            for (int i = 0; i < kMaxVill; ++i) if (! s.v[i].alive)
            {
                Vill v; v.alive = 1; v.x = 66.0f + (uni() - 0.5f) * 20.0f; v.targetX = v.x; v.layer = 0; v.targetLayer = 0;
                v.trait = (uint8_t) (rnd() & 3); v.cap = (uint8_t) (i % 7); v.hunger = 0.1f + uni() * 0.3f; v.tired = uni() * 0.3f; v.social = 0.4f + uni() * 0.4f;
                v.mood = 0.3f; v.taskT = uni() * 3.0f;
                s.v[i] = v;
                for (int j = 0; j < kMaxVill; ++j) { s.aff[i][j] = s.aff[j][i] = 0.0f; }
                return;
            }
        }

        void startStorm()
        {
            s.stormT = 20.0; s.stormCharge = 0.0f; s.stormCool = 180.0;
            int cand[kMaxThing], n = 0;
            for (int i = 0; i < kNumSlots; ++i) if (s.things[i].progress >= 1.0f && kSlots[i].kind != kCampfire) cand[n++] = i;
            if (n) { Thing& t = s.things[cand[rnd() % (uint32_t) n]]; t.damage = clamp (t.damage + 0.4f, 0.0f, 1.0f); }
            for (auto& v : s.v) if (v.alive) { v.scared = 20.0f; }
        }

        //======================================================================
        void assignJobs()
        {
            // forget jobs whose workplace is gone; builders only while there is something to build
            int orders = 0;
            for (int i = 0; i < kNumSlots; ++i) if (s.P >= kSlots[i].unlock && s.things[i].progress < 1.0f) ++orders;
            int builders = 0, damaged = 0;
            for (int i = 0; i < kNumSlots; ++i) if (s.things[i].progress >= 1.0f && s.things[i].damage > 0.05f) ++damaged;
            const int pop = alive();
            const int wantBuilders = (orders + damaged) > 0 ? (int) clamp ((float) (pop / 3), 1.0f, 5.0f) : 0;
            for (auto& v : s.v) if (v.alive)
            {
                if (v.job == jBuilder) { if (builders < wantBuilders) ++builders; else { v.job = jIdle; v.work = -1; } }
                else if (v.work >= 0 && (s.things[v.work].progress < 1.0f || jobFor (kSlots[v.work].kind) != v.job)) { v.job = jIdle; v.work = -1; }
            }
            int pool[kMaxVill], np = 0;
            for (int i = 0; i < kMaxVill; ++i) if (s.v[i].alive && s.v[i].job == jIdle) pool[np++] = i;
            auto take = [&] (Trait pref) -> int
            {
                int bi = -1;
                for (int k = 0; k < np; ++k) if (pool[k] >= 0 && (bi < 0 || (s.v[pool[k]].trait == pref && s.v[pool[bi]].trait != pref))) bi = k;
                if (bi < 0) return -1;
                const int r = pool[bi]; pool[bi] = -1; return r;
            };
            for (; builders < wantBuilders; ++builders) { const int i = take (trHardworking); if (i < 0) break; s.v[i].job = jBuilder; s.v[i].work = -1; }
            static const Kind order[] = { kField, kBakery, kStall, kStore, kTavern, kForge, kTower, kMill };
            for (int pass = 0; pass < 2; ++pass)
                for (Kind k : order)
                    for (int t = 0; t < kNumSlots; ++t)
                    {
                        if (kSlots[t].kind != k || s.things[t].progress < 1.0f) continue;
                        bool taken = false;
                        for (auto& v : s.v) if (v.alive && v.work == t) taken = true;
                        if (taken) continue;
                        const Trait pref = k == kStall || k == kStore || k == kTavern ? trSocial : (k == kForge || k == kField ? trHardworking : trDreamy);
                        const int i = take (pref); if (i < 0) goto done;
                        s.v[i].job = jobFor (k); s.v[i].work = (int8_t) t;
                    }
        done:
            return;
        }

        void assignHomes()
        {
            int used[kMaxThing] = {};
            for (auto& v : s.v) if (v.alive && v.home >= 0) { if (s.things[v.home].progress >= 1.0f && used[v.home] < homeCapacity (kSlots[v.home].kind)) ++used[v.home]; else v.home = -1; }
            for (auto& v : s.v) if (v.alive && v.home < 0)
                for (int t = 0; t < kNumSlots; ++t)
                    if (isHome (kSlots[t].kind) && s.things[t].progress >= 1.0f && used[t] < homeCapacity (kSlots[t].kind)) { v.home = (int8_t) t; ++used[t]; break; }
        }

        // builders raise what P has unlocked; they also repair
        void construct (double dt)
        {
            for (int i = 0; i < kNumSlots; ++i)
            {
                Thing& t = s.things[i];
                const bool order = s.P >= kSlots[i].unlock && t.progress < 1.0f;
                const bool repair = t.progress >= 1.0f && t.damage > 0.0f;
                if (! order && ! repair) continue;
                int present = 0;
                for (auto& v : s.v) if (v.alive && v.job == jBuilder && v.layer == kSlots[i].layer && std::fabs (v.x - (float) kSlots[i].x) < 18.0f && v.task == tWork) ++present;
                if (order)
                {
                    double rate = (double) present / buildSeconds (kSlots[i].kind);
                    if (s.P - kSlots[i].unlock > 0.02f) rate = std::fmax (rate, 0.4 / buildSeconds (kSlots[i].kind));   // overdue: the whole village pitches in
                    t.progress = (float) std::fmin (1.0, (double) t.progress + rate * dt);
                }
                else
                {
                    t.damage = (float) std::fmax (0.0, (double) t.damage - (0.012 * present + 0.0008) * dt);
                }
            }
        }

        //======================================================================
        // where a villager wants to be, and what it does there
        void goTo (Vill& v, int layer, float x) { v.targetLayer = (uint8_t) layer; v.targetX = clamp (x, 2.0f, 445.0f); }

        void chooseTask (int idx, bool night)
        {
            Vill& v = s.v[idx];
            const float tw = v.trait == trHardworking ? 1.3f : (v.trait == trDreamy ? 0.7f : 1.0f);
            const float ts = v.trait == trSocial ? 1.4f : (v.trait == trGrumpy ? 0.5f : 1.0f);
            float uWork = night ? 0.0f : 1.0f * tw, uRest = v.tired * 1.5f + (night ? 1.2f : 0.0f), uEat = v.hunger > 0.5f ? v.hunger * 2.0f : 0.0f;
            float uSoc = (1.0f - v.social) * ts * (night ? 0.6f : 1.0f) + 0.2f, uWan = 0.15f + (v.trait == trDreamy ? 0.25f : 0.0f);
            if (v.job == jIdle) uWork = 0.1f;
            if (s.stormT > 0.0) { uRest += 2.0f; uWork = 0.0f; }
            if (v.scared > 0.0f) { v.task = tFlee; v.taskT = 4.0f; goTo (v, v.layer, v.x); if (v.home >= 0) goTo (v, kSlots[v.home].layer, (float) kSlots[v.home].x); return; }
            uWork += uni() * 0.15f; uRest += uni() * 0.15f; uSoc += uni() * 0.15f; uWan += uni() * 0.15f;
            struct C { float u; Task t; } c[5] = { { uWork, tWork }, { uRest, tRest }, { uEat, tEat }, { uSoc, tSocial }, { uWan, tWander } };
            int best = 0; for (int i = 1; i < 5; ++i) if (c[i].u > c[best].u) best = i;
            v.task = c[best].t; v.taskT = 8.0f + uni() * 12.0f;
            switch (v.task)
            {
                case tWork:
                    if (v.job == jBuilder)
                    {
                        int site = -1; float bd = 1e9f;
                        for (int i = 0; i < kNumSlots; ++i)
                            if ((s.P >= kSlots[i].unlock && s.things[i].progress < 1.0f) || (s.things[i].progress >= 1.0f && s.things[i].damage > 0.05f))
                            { const float d = std::fabs ((float) kSlots[i].x - v.x) + 40.0f * (float) std::abs (kSlots[i].layer - v.layer); if (d < bd) { bd = d; site = i; } }
                        if (site >= 0) { goTo (v, kSlots[site].layer, (float) kSlots[site].x + (uni() - 0.5f) * 14.0f); break; }
                    }
                    else if (v.work >= 0) { goTo (v, kSlots[v.work].layer, (float) kSlots[v.work].x + (uni() - 0.5f) * 10.0f); break; }
                    else if (v.job == jIdle) { int f = -1; for (int i = 0; i < kNumSlots; ++i) if (kSlots[i].kind == kField && s.things[i].progress >= 1.0f) { f = i; break; } if (f >= 0) { goTo (v, 1, (float) kSlots[f].x); break; } }
                    v.task = tWander; goTo (v, v.layer, v.x + (uni() - 0.5f) * 60.0f); break;
                case tRest: if (v.home >= 0) goTo (v, kSlots[v.home].layer, (float) kSlots[v.home].x); else goTo (v, 0, 66.0f + (uni() - 0.5f) * 16.0f); break;
                case tEat: goTo (v, 0, 66.0f + (uni() - 0.5f) * 30.0f); break;
                case tSocial:
                {
                    int p = -1; float bs = -9;
                    for (int j = 0; j < kMaxVill; ++j) if (j != idx && s.v[j].alive) { const float sc = s.aff[idx][j] + uni() * 0.8f + (s.v[j].task == tSocial ? 0.3f : 0.0f); if (sc > bs) { bs = sc; p = j; } }
                    if (p >= 0) { v.partner = (int8_t) p; goTo (v, s.v[p].layer, s.v[p].x); } else { v.task = tWander; goTo (v, v.layer, v.x + (uni() - 0.5f) * 60.0f); }
                    break;
                }
                default: goTo (v, v.layer, v.x + (uni() - 0.5f) * 80.0f); break;
            }
        }

        void updateVill (int idx, const In& in, bool night, double dt)
        {
            Vill& v = s.v[idx];
            v.hunger = clamp (v.hunger + (float) (dt / 200.0), 0.0f, 1.0f);
            if (v.task == tRest) v.tired = clamp (v.tired - (float) (dt / 50.0), 0.0f, 1.0f); else v.tired = clamp (v.tired + (float) (dt / 260.0), 0.0f, 1.0f);
            if (v.task != tSocial) v.social = clamp (v.social - (float) (dt / 150.0), 0.0f, 1.0f);
            v.scared = (float) std::fmax (0.0, (double) v.scared - dt);
            v.event *= (float) (1.0 - dt / 40.0);
            v.taskT -= (float) dt;
            if (v.taskT <= 0.0f) { v.task = tIdle; chooseTask (idx, night); }

            // move (between layers the path crosses the stairs at x = 250)
            const float speed = v.scared > 0.0f ? 28.0f : 16.0f;
            float goal = v.targetX;
            if (v.layer != v.targetLayer) goal = 250.0f;
            const float dx = goal - v.x, step = speed * (float) dt;
            if (std::fabs (dx) <= step) { v.x = goal; if (v.layer != v.targetLayer) v.layer = v.targetLayer; }
            else { v.x += dx > 0 ? step : -step; v.dir = dx > 0 ? 1 : -1; }
            const bool there = v.layer == v.targetLayer && std::fabs (v.x - v.targetX) < 3.0f;

            if (there)
            {
                if (v.task == tEat) { if (s.food >= 0.05f) { s.food -= 0.05f; v.hunger = 0.0f; v.event = std::fmin (1.0f, v.event + 0.1f); } v.task = tIdle; v.taskT = 0.0f; }
                else if (v.task == tSocial) v.social = clamp (v.social + (float) (dt / 20.0), 0.0f, 1.0f);
            }
            // the mood this villager is heading for
            float m = -0.25f + 0.55f * (1.0f - v.hunger) + 0.25f * (1.0f - v.tired) + 0.25f * v.social;
            m += v.trait == trGrumpy ? -0.25f : (v.trait == trSocial ? 0.1f : 0.0f);
            m += in.lean * 0.8f + v.event - v.scared * 0.025f + (s.festT > 0.0 ? 0.25f : 0.0f) + (v.home < 0 ? -0.1f : 0.05f);
            if (v.task == tArgue) m -= 0.4f;
            v.mood += (clamp (m, -1.0f, 1.0f) - v.mood) * (float) (dt / 10.0);
            v.mood = clamp (v.mood, -1.0f, 1.0f);
        }

        void produce (double dt)
        {
            static const float yield[4] = { 0.5f, 1.0f, 1.5f, 0.05f };
            float food = 0.0f;
            for (int i = 0; i < kNumSlots; ++i)
            {
                Thing& t = s.things[i];
                if (t.progress < 1.0f) { t.staff = (float) (t.staff * (1.0 - dt / 20.0)); continue; }
                const Kind k = kSlots[i].kind;
                float present = 0.0f, wm = t.workerMood;
                for (auto& v : s.v) if (v.alive && v.work == i && v.layer == kSlots[i].layer && std::fabs (v.x - (float) kSlots[i].x) < 16.0f && v.task == tWork) { present = 1.0f; wm = 0.5f + 0.5f * v.mood; }
                t.staff += (present - t.staff) * (float) (dt / 20.0);
                t.workerMood += (wm - t.workerMood) * (float) (dt / 20.0);
                if (k == kField) food += t.staff * 0.02f * yield[s.season] * (1.0f - t.damage);
            }
            const float cap = 5.0f + 5.0f * (float) (countBuilt (kBarn));
            s.food = clamp (s.food + food * (float) dt, 0.0f, cap);
            s.goods += (float) (dt * 0.01) * s.things[0].staff; s.coin += (float) (dt * 0.01);
        }

        // affinity moves toward the pair's chemistry while they are together; rivals sometimes argue
        void relationships (double dt)
        {
            for (int i = 0; i < kMaxVill; ++i)
            {
                if (! s.v[i].alive) continue;
                for (int j = i + 1; j < kMaxVill; ++j)
                {
                    if (! s.v[j].alive) continue;
                    Vill& a = s.v[i]; Vill& b = s.v[j];
                    const bool near = a.layer == b.layer && std::fabs (a.x - b.x) < 14.0f;
                    float& af = s.aff[i][j];
                    if (near)
                    {
                        const float rate = 0.004f + 0.008f * (a.task == tSocial || b.task == tSocial ? 1.0f : 0.0f) + 0.002f * (a.trait == trSocial) + 0.002f * (b.trait == trSocial);
                        af += (chem (i, j) - af) * rate * (float) dt;
                        if (af < -0.45f && a.task != tArgue && uni() < 0.01f * (float) dt)
                        {
                            a.task = tArgue; b.task = tArgue; a.taskT = b.taskT = 6.0f; a.event = std::fmax (-1.0f, a.event - 0.4f); b.event = std::fmax (-1.0f, b.event - 0.4f);
                        }
                        if (af > 0.6f) { a.event = std::fmin (1.0f, a.event + (float) (0.002 * dt)); b.event = std::fmin (1.0f, b.event + (float) (0.002 * dt)); }
                    }
                    else af *= (float) (1.0 - 0.0002 * dt);
                    s.aff[j][i] = af;
                }
            }
        }

        void outputs (const In& in, double dt)
        {
            float t[kNumOut] = {};
            auto act = [&] (Kind k, int& n, float& sum)
            {
                for (int i = 0; i < kNumSlots; ++i) if (kSlots[i].kind == k && s.things[i].progress >= 1.0f)
                { ++n; sum += s.things[i].staff * (0.6f + 0.4f * s.things[i].workerMood) * (1.0f - s.things[i].damage); }
            };
            auto one = [&] (Kind k, OutIndex o) { int n = 0; float sum = 0; act (k, n, sum); t[o] = n ? sum / (float) n : 0.0f; if (n == 0) t[o] = 0.0f; };
            one (kWell, oWell); one (kBakery, oBakery); one (kStore, oStore); one (kForge, oForge); one (kTavern, oTavern); one (kMill, oMill);
            { int n = 0; float sum = 0; act (kTower, n, sum); t[oTower] = n ? sum / (float) n : 0.0f; }
            { int n = 0; float sum = 0; act (kStall, n, sum); t[oStall] = sum / 3.0f; }
            t[oBarn] = countBuilt (kBarn) > 0 ? 1.0f : 0.0f;
            {
                static const float crop[4] = { 0.5f, 0.8f, 1.0f, 0.1f };
                int n = 0; float sum = 0; act (kField, n, sum);
                t[oFarm] = (n ? sum / 8.0f : 0.0f) * crop[s.season];
            }
            t[oHomes] = (float) (countBuilt (kCottage) + countBuilt (kTall)) / 14.0f;
            t[oMood] = villageMood();
            int working = 0, pop = alive(); for (auto& v : s.v) if (v.alive && v.task == tWork) ++working;
            t[oBusy] = pop ? (float) working / (float) pop : 0.0f;
            t[oNight] = s.dayT > 0.78 ? 1.0f : 0.0f;
            t[oStorm] = s.stormT > 0.0 ? 1.0f : 0.0f;
            t[oFestival] = s.festT > 0.0 ? 1.0f : 0.0f;
            int fr = 0; for (int i = 0; i < kMaxVill; ++i) for (int j = i + 1; j < kMaxVill; ++j) if (s.v[i].alive && s.v[j].alive && s.aff[i][j] > 0.5f) ++fr;
            t[oFriends] = clamp ((float) fr / 12.0f, 0.0f, 1.0f);
            const float k = (float) (dt / 20.0);
            for (int i = 0; i < kNumOut; ++i) s.out.v[i] += (clamp (t[i], -1.0f, 1.0f) - s.out.v[i]) * k;
            s.out.season = s.season; s.out.seasonT = (float) (s.seasonT / (in.seasonLen < 30.0 ? 30.0 : in.seasonLen));
        }
    };
}
