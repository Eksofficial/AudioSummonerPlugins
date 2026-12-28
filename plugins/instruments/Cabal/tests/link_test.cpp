// Summoner Link with Cabal's 615 controls (the link carries 384): every value the engine gets is a real one, a moved control moves alone,
// and what the link names is what it moves.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Cabal/Source plugins/instruments/Cabal/tests/link_test.cpp -o link_test
#include "SkLink.h"
#include "CabalTable.h"
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
using namespace sk::link;
static int bad = 0;
static void check (bool ok, const std::string& what) { if (! ok) { ++bad; std::printf ("FAULT %s\n", what.c_str()); } }

int main()
{
    const int N = cnc::kNumParams; const auto* P = cnc::controls();
    std::vector<int16_t> pick; for (int i = 0; i < N; ++i) if (! cnc::linkSkips (i)) pick.push_back ((int16_t) i);
    std::printf ("%d of %d controls on the link\n", (int) pick.size(), N);
    check ((int) pick.size() <= kParams, "more controls than the link carries");
    for (const char* id : { "main", "ceiling", "mac1", "mac8", "pad_x", "l1_d01", "l8_level", "f1_cutoff", "fx_rev_mix", "fx_rev_size", "lfo6_rate", "env2_a", "mod_amount", "fx_rev_shimmer", "f2_spread" })
    { bool there = false; for (int i : pick) there = there || id == std::string (P[i].id); check (there, std::string (id) + " is left out"); }

    auto bus = std::make_unique<Bus>(); std::memset ((void*) bus.get(), 0, sizeof (Bus));
    auto t = std::make_unique<Target>(); t->attach (bus.get(), 7, "Cabal", P, N, nullptr, 0, pick.data(), (int) pick.size());
    const int pup = claimPup (*bus, 5);
    TargetInfo info; check (readTarget (*bus, t->slotIndex(), info), "not on the link");
    check (info.numParams == (int) pick.size(), "the list's length");

    std::vector<float> v ((size_t) N), m ((size_t) N);
    for (int i = 0; i < N; ++i) v[(size_t) i] = P[i].kind == 0 ? P[i].lo + 0.3f * (P[i].hi - P[i].lo) : P[i].def;
    for (int k = 0; k < info.numParams; ++k)
    {
        const int own = pick[(size_t) k];
        check (std::string (info.params[k].id) == std::string (P[own].id).substr (0, 23), "the name at " + std::to_string (k));
        Route r; r.src = 0; r.param = (int16_t) k; r.amount = 0.4f;
        writeRoutes (*bus, t->slotIndex(), pup, 5, &r, 1);
        bus->pups[pup].value[0].store (1.0f); PupWriter::beat (*bus, pup); t->heartbeat();
        check (t->beginBlock (48000, false, 120, 0), "not moved");
        for (int i = 0; i < 4096; i += kSub)
        {
            for (auto& x : m) x = -12345.0f;
            t->modulate (v.data(), m.data(), i);
            for (int j = 0; j < N; ++j)
                if (j != own && m[(size_t) j] != v[(size_t) j]) { check (false, std::string (P[own].id) + " also moved " + P[j].id); break; }
        }
        t->endBlock (4096);
        check (P[own].kind != 0 || std::abs (m[(size_t) own] - v[(size_t) own]) > 1.0e-4f * (P[own].hi - P[own].lo), std::string (P[own].id) + " did not move");
        check (t->offsetOf (own) != 0.0f, std::string (P[own].id) + " shows no movement");
        t->touched (own); check (bus->t[t->slotIndex()].touchParam.load() == k, std::string (P[own].id) + " touched");
    }
    const auto before = bus->t[t->slotIndex()].touchCount.load();
    for (int i = 0; i < N; ++i) if (cnc::linkSkips (i)) { t->touched (i); check (t->offsetOf (i) == 0.0f, "a control left out shows movement"); }
    check (bus->t[t->slotIndex()].touchCount.load() == before, "a control left out can be picked");
    std::printf (bad ? "%d faults\n" : "all well\n", bad);
    return bad != 0;
}
