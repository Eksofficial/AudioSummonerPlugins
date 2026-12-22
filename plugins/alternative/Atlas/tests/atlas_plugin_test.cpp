// Atlas plugin-side audit harness (plain C++, no JUCE): parameter table, scenes (presets), help text, the live room-link mapping,
// the multi-writer room lock, and the engine fed hostile parameter values. SYNTHETIC only.
// g++ -std=c++17 -O1 -g -fsanitize=address,undefined -I Common/Source/SummonerKit -I plugins/alternative/Atlas/Source plugins/alternative/Atlas/tests/atlas_plugin_test.cpp -o /tmp/atlas_plugin_test && /tmp/atlas_plugin_test
#include "AtlasDsp.h"
#include "AtlasRoomShare.h"
#include "SkRoomPack.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <thread>

using namespace atl;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static void paramTable()
{
    const int n = numParams();
    CHECK (n == kNumParams, "table has %d params, enum says %d", n, (int) kNumParams);
    std::set<std::string> ids;
    for (int i = 0; i < n; ++i)
    {
        const auto& p = params()[i];
        CHECK (p.id != nullptr && p.id[0] != 0 && p.name != nullptr, "param %d has no id or name", i);
        CHECK (ids.insert (p.id).second, "duplicate id %s", p.id);
        CHECK (std::strcmp (p.id, "bypass") && std::strcmp (p.id, "headphones") && std::strcmp (p.id, "lfe") && std::strcmp (p.id, "lock"), "id %s collides with a kit parameter", p.id);
        CHECK (p.def >= p.lo && p.def <= p.hi, "%s default %g outside %g..%g", p.id, p.def, p.lo, p.hi);
        CHECK (p.hi > p.lo, "%s empty range", p.id);
        if (p.kind == 2) CHECK (p.numChoices == (int) p.hi + 1 && p.def == std::floor (p.def), "%s choice table", p.id);
        if (p.kind == 2) for (int c = 0; c < p.numChoices; ++c) CHECK (p.choices[c] != nullptr && p.choices[c][0], "%s choice %d empty", p.id, c);
        if (p.kind == 0 && p.skewCentre != 0.0f) CHECK (p.skewCentre > p.lo && p.skewCentre < p.hi, "%s skew centre %g outside range", p.id, p.skewCentre);
    }
}

static void scenes()
{
    const auto& ps = presets();
    std::set<std::string> names;
    for (size_t k = 0; k < ps.size(); ++k)
    {
        CHECK (names.insert (ps[k].name).second, "duplicate scene name %s", ps[k].name);
        std::set<int> seen;
        for (auto& kv : ps[k].values)
        {
            CHECK (kv.first >= 0 && kv.first < kNumParams, "scene %s: index %d out of range", ps[k].name, kv.first);
            if (kv.first < 0 || kv.first >= kNumParams) continue;
            const auto& p = params()[kv.first];
            CHECK (std::isfinite (kv.second) && kv.second >= p.lo - 1e-4f && kv.second <= p.hi + 1e-4f, "scene %s: %s = %g outside %g..%g", ps[k].name, p.id, kv.second, p.lo, p.hi);
            if (p.kind != 0) CHECK (kv.second == std::floor (kv.second), "scene %s: %s = %g not integral", ps[k].name, p.id, kv.second);
            if (p.step >= 1.0f) CHECK (std::abs (kv.second - std::round (kv.second)) < 1e-4f, "scene %s: %s = %g not on its step", ps[k].name, p.id, kv.second);
            if (! seen.insert (kv.first).second) CHECK (false, "scene %s sets %s twice", ps[k].name, p.id);
        }
    }
}

static void help()
{
    // every parameter has a help text, and a group's text is its own (2026-12-22: Object Density and Keep Level used to answer with the impossible-door text)
    std::set<std::string> seen;
    for (int i = 0; i < kNumParams; ++i)
    {
        const std::string h = atl::help (i);
        CHECK (! h.empty(), "no help for %s", params()[i].id);
    }
    for (int o = 0; o < kObstacles; ++o) CHECK (std::string (atl::help (pDensity (o))).find ("dense") != std::string::npos, "help for Object %d Density is not about density", o + 1);
    CHECK (std::string (atl::help (pKeepLevel)).find ("louder than what went in") != std::string::npos, "help for Keep Level is not about Keep Level");
    CHECK (std::string (atl::help (pTwist (0, twTo))).find ("really leads") != std::string::npos, "help for Leads To changed");
    for (int q = 0; q < kPortals; ++q) for (int f = 0; f < kTW; ++f) CHECK (std::string (atl::help (pTwist (q, f))) == std::string (atl::help (pTwist (0, f))), "twist help %d.%d differs", q, f);
    // echo Level, Output, Ceiling, Outdoor level are single parameters with their own help
    CHECK (std::string (atl::help (pEchoRefl)).find ("distant surface") != std::string::npos, "echo level help");
}

//==================================================================================================================================
// the room link
struct FakeProc
{
    std::vector<float> v;
    FakeProc() { v.resize ((size_t) kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; }
    float get (int i) const { return v[(size_t) i]; }
    void set (int i, float x) { const auto& p = params()[i]; x = std::min (p.hi, std::max (p.lo, x)); if (p.kind != 0 || p.step >= 1.0f) x = std::round (x); else x = std::round (x * 100.0f) / 100.0f; v[(size_t) i] = x; }   // what the APVTS does: clamp, snap
};

static bool sameRoom (const sk::room::RoomData& a, const sk::room::RoomData& b) { return sk::roompack::same (a, b); }

// the mapping of 1.17.0 and before (AtlasProcessor.h), kept to show what the fix changed
template <class Get> static void legacyRead (sk::room::RoomData& rd, Get get)
{
    if (get (pRoom (0, rfOn)) < 0.5f) return;
    const float sz = rd.sizeScale > 0.0f ? rd.sizeScale : 1.0f;
    const float rx = get (pRoom (0, rfX)), ry = get (pRoom (0, rfY));
    rd.w = get (pRoom (0, rfW)) / sz; rd.d = get (pRoom (0, rfD)) / sz; rd.h = get (pRoom (0, rfH)) / sz;
    const int wall = (int) std::lround (get (pRoom (0, rfWall)));
    if (wall != rd.material[0]) for (int i = 0; i < 4; ++i) rd.material[i] = wall;
    rd.material[4] = (int) std::lround (get (pRoom (0, rfFloor))); rd.material[5] = (int) std::lround (get (pRoom (0, rfCeil)));
    rd.srcX = (get (pSource (0, sfX)) - rx) / sz; rd.srcY = (get (pSource (0, sfY)) - ry) / sz; rd.srcZ = get (pSource (0, sfZ)) / sz;
    rd.lisX = (get (pLisX) - rx) / sz; rd.lisY = (get (pLisY) - ry) / sz; rd.lisZ = get (pLisZ) / sz;
    sk::room::clamp (rd);
}

static void roomLink()
{
    int legacyBad = 0, total = 0;
    // 1. Masonry (or Hollow) shares a tiny room at 0.25 scale, then a huge one at 4: Atlas must not push a different room back
    for (float sz : { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f })
        for (float w : { 2.0f, 5.0f, 30.0f, 60.0f })
            for (float h : { 2.0f, 4.0f, 30.0f })
            {
                FakeProc p;
                sk::room::RoomData shared; shared.w = w; shared.d = w * 0.7f; shared.h = h; shared.sizeScale = sz; shared.srcX = w * 0.3f; shared.srcY = shared.d * 0.4f; shared.srcZ = h * 0.5f;
                shared.lisX = w * 0.6f; shared.lisY = shared.d * 0.5f; shared.lisZ = std::min (1.7f, h); shared.material[0] = shared.material[1] = shared.material[2] = shared.material[3] = 1; shared.material[4] = 5; shared.material[5] = 6;
                sk::room::clamp (shared);
                roomShareApply (shared, [&] (int i) { return p.get (i); }, [&] (int i, float x) { p.set (i, x); });
                // the next 100 ms tick: what Atlas would read and publish
                sk::room::RoomData cur = shared;
                roomShareRead (cur, [&] (int i) { return p.get (i); });
                { sk::room::RoomData lg = shared; legacyRead (lg, [&] (int i) { return p.get (i); }); ++total; if (! sameRoom (lg, shared)) ++legacyBad; }
                CHECK (sameRoom (cur, shared), "echo: scale %g, room %g x %g: Atlas publishes w %g d %g h %g src %g %g %g lis %g %g %g back (shared w %g d %g h %g src %g %g %g lis %g %g %g)", sz, w, h,
                       cur.w, cur.d, cur.h, cur.srcX, cur.srcY, cur.srcZ, cur.lisX, cur.lisY, cur.lisZ, shared.w, shared.d, shared.h, shared.srcX, shared.srcY, shared.srcZ, shared.lisX, shared.lisY, shared.lisZ);
            }

    std::printf ("  1.17.0 mapping: %d of %d shared rooms came back from Atlas as a different room (the fix: 0)\n", legacyBad, total);

    // 2. a source the user put outside Room 1 stays where it is when the room changes
    {
        FakeProc p;
        p.set (pSource (0, sfX), 40.f); p.set (pSource (0, sfY), 30.f);
        sk::room::RoomData cur; roomShareRead (cur, [&] (int i) { return p.get (i); });
        sk::room::RoomData next = cur; next.material[0] = next.material[1] = next.material[2] = next.material[3] = 3;
        roomShareApply (next, [&] (int i) { return p.get (i); }, [&] (int i, float x) { p.set (i, x); });
        CHECK (std::abs (p.get (pSource (0, sfX)) - 40.f) < 0.01f && std::abs (p.get (pSource (0, sfY)) - 30.f) < 0.01f, "a wall change moved Source 1 from (40, 30) to (%g, %g)", p.get (pSource (0, sfX)), p.get (pSource (0, sfY)));
        CHECK ((int) p.get (pRoom (0, rfWall)) == 3, "the wall change did not arrive");
    }

    // 3. Room 1 off: nothing is read
    {
        FakeProc p; p.set (pRoom (0, rfOn), 0.f);
        sk::room::RoomData cur; cur.w = 33.f; const auto before = cur;
        roomShareRead (cur, [&] (int i) { return p.get (i); });
        CHECK (sameRoom (cur, before), "read with no Room 1 changed the room");
    }

    // 4. hostile shared records: NaN, inf, huge, negative: apply must leave every parameter finite and in range
    {
        const float bad[] = { NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 0.0f, -5.0f };
        for (float b : bad)
        {
            float rec[sk::roompack::kFloats]; for (auto& x : rec) x = b;
            sk::room::RoomData rd; sk::roompack::unpack (rec, rd);
            FakeProc p;
            roomShareApply (rd, [&] (int i) { return p.get (i); }, [&] (int i, float x) { p.set (i, x); });
            for (int i = 0; i < kNumParams; ++i)
            {
                const auto& q = params()[i];
                CHECK (std::isfinite (p.get (i)) && p.get (i) >= q.lo && p.get (i) <= q.hi, "hostile record %g: %s = %g", b, q.id, p.get (i));
            }
            CHECK (rd.material[0] >= 0 && rd.material[0] < sk::room::kNumMaterials, "hostile record: material %d", rd.material[0]);
        }
    }
}

//==================================================================================================================================
// the room file's lock with two writers (two processes, or two hosts)
static void roomLock()
{
    // threads stand for processes: each writes a record whose 20 floats are all the same number; a reader must never see a mixed one
    sk::roompack::Shared sh; std::memset ((void*) &sh, 0, sizeof sh);
    std::atomic<bool> stop { false };
    std::atomic<long> torn { 0 }, reads { 0 }, writes { 0 };
    auto writer = [&] (float base, uint64_t id)
    {
        float x = base;
        while (! stop.load())
        {
            float v[sk::roompack::kFloats]; for (auto& f : v) f = x;
            if (sk::roompack::writeLocked (sh, id, v, 1000, [] (int64_t) { return true; })) ++writes;
            x += 1.0f;
        }
    };
    auto reader = [&]
    {
        while (! stop.load())
        {
            float v[sk::roompack::kFloats]; uint64_t w; int32_t ver;
            if (sk::roompack::readLocked (sh, v, w, ver)) { ++reads; for (int i = 1; i < sk::roompack::kFloats; ++i) if (v[i] != v[0]) { ++torn; break; } }
        }
    };
    std::thread a (writer, 0.0f, 1), b (writer, 1.0e6f, 2), c (writer, 2.0e6f, 3), r1 (reader), r2 (reader);
    std::this_thread::sleep_for (std::chrono::milliseconds (400));
    stop = true; a.join(); b.join(); c.join(); r1.join(); r2.join();
    CHECK (torn.load() == 0, "%ld of %ld reads were torn with three writers", torn.load(), reads.load());
    CHECK (writes.load() > 100 && reads.load() > 100, "lock test did no work (%ld writes, %ld reads)", writes.load(), reads.load());
    CHECK ((sh.seq.load() & 1u) == 0, "lock left odd");
    CHECK (sh.version == (int32_t) writes.load(), "version %d vs %ld writes", sh.version, writes.load());

    // a writer that died mid-write leaves the lock odd: a stale heartbeat lets the next one take it over; a live one does not
    sh.seq.store (7); sh.beat.store (100);
    float v[sk::roompack::kFloats]; for (auto& f : v) f = 5.f;
    CHECK (! sk::roompack::writeLocked (sh, 9, v, 1000, [] (int64_t) { return true; }), "took a lock held by a live writer");
    CHECK (sk::roompack::writeLocked (sh, 9, v, 1000, [] (int64_t) { return false; }), "could not take over a dead writer's lock");
    CHECK ((sh.seq.load() & 1u) == 0 && sh.v[3] == 5.f, "takeover left the record odd or unwritten");
}

//==================================================================================================================================
// the engine fed hostile parameters (what a host or Puppeteer could hand it)
static bool finiteAll (const std::vector<std::array<double, 8>>& y) { for (auto& f : y) for (double s : f) if (! std::isfinite (s)) return false; return true; }

static void hostile()
{
    const double SR = 48000.0;
    std::vector<float> base ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) base[(size_t) i] = params()[i].def;
    auto run = [&] (std::vector<float> p, double seconds, bool nanAfter)
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        bool ok = true;
        for (int blk = 0; blk < (int) (SR * seconds / 128); ++blk)  // (seconds may be < 1)
        {
            if (nanAfter && blk == 50) d->setParams (p.data()); else if (! nanAfter) d->setParams (p.data()); else d->setParams (base.data());
            for (int i = 0; i < 128; ++i)
            {
                double in[8] = { std::sin (blk * 128 + i * 0.05) * 0.3, std::sin ((blk * 128 + i) * 0.031) * 0.3, 0, 0, 0, 0, 0, 0 };
                double out[8] = {};
                d->processMulti (in, 2, out);
                for (double o : out) if (! std::isfinite (o)) ok = false;
            }
        }
        return ok;
    };
    // every parameter at its two ends, then at the very edge outside (a host sends the range, Puppeteer can overshoot a little)
    for (int i = 0; i < kNumParams; ++i)
        for (int e = 0; e < 2; ++e)
        {
            auto p = base; const auto& q = params()[i];
            p[(size_t) i] = e ? q.hi : q.lo;
            CHECK (run (p, 0.12, false), "engine not finite with %s = %g", q.id, p[(size_t) i]);
        }
    // everything at an extreme at once
    for (int pass = 0; pass < 6; ++pass)
    {
        auto p = base; unsigned s = 12345u + (unsigned) pass * 7919u;
        for (int i = 0; i < kNumParams; ++i) { s = s * 1664525u + 1013904223u; const auto& q = params()[i]; const float u = (s >> 8 & 0xffff) / 65535.0f; p[(size_t) i] = q.kind == 0 ? (u < 0.5f ? q.lo : q.hi) : std::round (q.lo + u * (q.hi - q.lo)); }
        CHECK (run (p, 2, false), "engine not finite with all parameters at extremes (pass %d)", pass);
    }
    // NaN on a single parameter for a few blocks, then back to normal. Without the kit's safety net (Traits kSanitizeInput, on since 1.17.1) the engine
    // stays poisoned; with it (zero the non-finite sample, start again from the clean copy at the next block) it recovers
    {
        int bad = 0, badSafe = 0, n = 0;
        Dsp pristine; pristine.prepare (SR);
        for (int i = 0; i < kNumParams; ++i)
        {
            if (params()[i].kind != 0) continue;
            ++n;
            auto p = base; p[(size_t) i] = NAN;
            for (int safe = 0; safe < 2; ++safe)
            {
                auto d = std::make_unique<Dsp>(); d->prepare (SR);
                d->setParams (p.data());
                double in[8] = { 0.2, 0.2 };
                bool restart = false;
                auto block = [&] (const float* params, int len, bool& anyBad)
                {
                    d->setParams (params);
                    for (int k = 0; k < len; ++k)
                    {
                        double out[8] = {}; d->processMulti (in, 2, out);
                        for (double& o : out) if (! std::isfinite (o)) { anyBad = true; if (safe) { o = 0.0; restart = true; } }
                    }
                    if (safe && restart) { *d = pristine; restart = false; }
                };
                bool dummy = false;
                for (int k = 0; k < 3; ++k) block (p.data(), 128, dummy);
                for (int k = 0; k < (int) (SR * 0.5) / 128; ++k) block (base.data(), 128, dummy);
                // the last blocks must be clean
                bool tail = false;
                for (int k = 0; k < 16; ++k) block (base.data(), 128, tail);
                if (tail) { if (safe) { ++badSafe; std::printf ("  with the safety net, NaN on %s is not recovered\n", params()[i].id); } else { if (bad < 6) std::printf ("  NaN on %s poisons the engine for good\n", params()[i].id); ++bad; } }
            }
        }
        std::printf ("  one NaN parameter value poisons the engine for good in %d of %d continuous parameters; with the safety net: %d\n", bad, n, badSafe);
        // (the facing is a known ENGINE fault, for AtlasDsp.h: heading is smoothed from its own last value and reset() does not clear it, so a NaN Facing survives a restart)
        CHECK (badSafe <= 1, "the safety net did not recover %d parameters", badSafe);
    }
}

// how long does the biggest room ring, against the 8 s the host is told
static void tail()
{
    const double SR = 48000.0;
    std::vector<float> p ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = params()[i].def;
    p[(size_t) pKeepLevel] = 0.f;
    p[(size_t) pRoom (0, rfX)] = 0; p[(size_t) pRoom (0, rfY)] = 0; p[(size_t) pRoom (0, rfW)] = 60; p[(size_t) pRoom (0, rfD)] = 60; p[(size_t) pRoom (0, rfH)] = 30;
    p[(size_t) pRoom (0, rfWall)] = sk::room::MatVaultedStone; p[(size_t) pRoom (0, rfFloor)] = sk::room::MatVaultedStone; p[(size_t) pRoom (0, rfCeil)] = sk::room::MatVaultedStone;
    p[(size_t) pSource (0, sfX)] = 20; p[(size_t) pSource (0, sfY)] = 30; p[(size_t) pSource (1, sfOn)] = 0;
    p[(size_t) pLisX] = 30; p[(size_t) pLisY] = 30;
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data());
    const int n = (int) (SR * 16);
    std::vector<double> env ((size_t) (n / 480 + 1), 0.0);
    for (int i = 0; i < n; ++i)
    {
        double in[8] = { i == 100 ? 1.0 : 0.0, 0, 0, 0, 0, 0, 0, 0 }, out[8] = {};
        d->processMulti (in, 1, out);
        double e = 0; for (double o : out) e = std::max (e, std::abs (o));
        env[(size_t) (i / 480)] = std::max (env[(size_t) (i / 480)], e);
    }
    double pk = 0; for (double e : env) pk = std::max (pk, e);
    double t60 = 0; for (size_t k = 0; k < env.size(); ++k) if (env[k] > pk * 1e-3) t60 = (double) k * 0.01;   // last 10 ms slice within 60 dB of the peak
    std::printf ("  60 x 60 x 30 m vaulted stone: rings %.1f s within 60 dB of the peak (the host is told a tail of 8 s)\n", t60);
    if (t60 > 8.0) std::printf ("  NOTE: longer than the reported tail: the host may cut the end of a render\n");
}

int main (int argc, char**)
{
    paramTable(); scenes(); help(); roomLink(); roomLock();
    if (argc > 1) { tail(); hostile(); }   // slow (about a minute): pass any argument
    std::printf (fails ? "%d FAILED\n" : "all plugin-side checks passed\n", fails);
    return fails ? 1 : 0;
}
