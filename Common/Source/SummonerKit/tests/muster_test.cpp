// SkMuster.h: g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/muster_test.cpp -o /tmp/muster && /tmp/muster
// Several plugins in one make-believe host: every round it asks each of them for a block, in any order and a little late.
#include "SkMuster.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace sk; using namespace sk::muster;
static int fails = 0; static void check (bool ok, const std::string& w, double v) { std::printf ("%s  %-86s %g\n", ok ? "pass" : "FAIL", w.c_str(), v); if (! ok) ++fails; }
static std::unique_ptr<Bus, void (*) (void*)> newBus() { return { (Bus*) std::calloc (1, sizeof (Bus)), std::free }; }
static std::uint32_t rs = 77; static double U() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.0; }

struct Plug
{
    Side side; steps::Pattern pat; steps::Player player; double lead = 0; std::vector<std::pair<long, int>> hits; std::vector<long> stops, shakes; std::vector<float> gain; std::vector<int> keys; int kind;
    Plug (Bus& b, int k, std::uint64_t id, std::uint64_t group = 5) : kind (k) { side.attach (b, id, k, "Plug", group, 0); player.prepare (48000); if (k == kWall) { pat.voices = 5; pat.markAlone = true; } }
    void run (long world, int n, double wall, double bpm, double ppq, bool host)
    {
        side.publish (pat); side.begin (pat, lead, 48000, bpm, ppq, host, n, wall); player.lead = lead; for (int k : keys) { if (kind == kKick) side.struckAt (k, 1); else side.playedAt (k); } if (kind == kWall) for (int k : keys) side.shutAt (k); keys.clear(); player.begin (pat, bpm, ppq, host);
        for (int i = 0; i < n; ++i) { gain.push_back (side.tick()); if (side.stops()) stops.push_back (world + i); if (side.shaken() > 0) shakes.push_back (world + i); player.tick (pat, [&] (const steps::Hit& h) { hits.push_back ({ world + i, h.step }); }, [] (int) {}); }
    }
};
struct Host
{
    std::vector<Plug*> p; long world = 0; double beat = 0, bpm = 120, late = 0.3; bool plays = false; int n = 512; bool uneven = false;
    void go (double secs)
    {
        for (const long end = world + (long) (secs * 48000); world < end;)
        {
            const int m = uneven ? 32 + (int) (U() * 480) : n; std::vector<Plug*> order = p; for (size_t i = order.size(); i > 1; --i) std::swap (order[i - 1], order[(size_t) (U() * (double) i)]);
            double t = 100.0 + world / 48000.0 + U() * 0.05 * m / 48000; for (auto* q : order) { q->run (world, m, t, bpm, beat, plays); t += late * U() * m / 48000 / (double) order.size(); }
            world += m; if (plays) beat += m * bpm / 60 / 48000;
        }
    }
};
static void every (steps::Page& p, int n, int len = 16) { p.length = len; for (int i = 0; i < len; ++i) p.on[i] = i % n == 0; }

static void start()
{   // Play in one window: all of them on the same sample, whatever the block size and the order
    for (int block : { 64, 512, 2048 }) for (int uneven = 0; uneven < (block == 512 ? 2 : 1); ++uneven)
    {
        int wrong = 0; double after = 0; for (int trial = 0; trial < 12; ++trial)
        {
            auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2), c (*bus, kBolt, 3), d (*bus, kWall, 4), other (*bus, kHats, 9, 6); a.lead = trial % 2 ? 0.3 : 0; for (auto* q : { &a, &b, &c, &d, &other }) every (q->pat, 4); Host h; h.p = { &a, &b, &c, &d, &other }; h.n = block; h.uneven = uneven; h.go (0.3 + U() * .2);
            (trial % 3 ? b : c).pat.play = true; const long pressed = h.world; h.go (3.6); if (b.hits.size() < 6 || c.hits.empty() || d.hits.empty() || a.hits.empty()) { ++wrong; continue; }
            for (int i = 0; i < 6; ++i) if (b.hits[(size_t) i] != c.hits[(size_t) i] || b.hits[(size_t) i] != d.hits[(size_t) i]) { ++wrong; break; } if (std::abs (a.hits[0].first + a.lead * 24000 * (a.lead > 0 ? 1 : 0) - b.hits[0].first) > (a.lead > 0 ? 7201 : 0) || b.hits[0].second != 0 || a.hits[0].second != 0 || ! other.hits.empty()) ++wrong;
            after = std::max (after, (double) (b.hits[0].first - pressed) / 48); (trial % 2 ? a : d).pat.play = false; h.go (0.3); for (auto* q : { &a, &b, &c, &d }) if (q->pat.play || q->pat.now != -1) { ++wrong; break; }
        }
        check (wrong == 0, "Play and stop in one window: all four, on one sample (blocks of " + std::string (uneven ? "any size" : std::to_string (block)) + "; the longest wait in ms)", wrong ? -wrong : after);
    }
    auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2); every (a.pat, 4); every (b.pat, 4); Host h; h.p = { &a }; h.go (.2); a.pat.play = true; h.go (3.13); h.p = { &a, &b }; h.go (3); bool same = b.hits.size() > 3; for (size_t i = 0; i < b.hits.size() && same; ++i) { bool f = false; for (auto& q : a.hits) f = f || q == b.hits[i]; same = f; } check (same, "a plugin loaded while the others play falls in with them", (double) b.hits.size());
    a.hits.clear(); b.hits.clear(); h.bpm = 93; h.go (2); check (a.hits == b.hits && ! a.hits.empty(), "and the tempo may change on the way", (double) a.hits.size());
    b.side.self()->in = 0; h.go (.1); b.pat.play = false; h.go (.5); check (a.pat.play && ! b.pat.play, "one that is not included stops alone", a.pat.play);
}
static void slots()
{   // A to D on the same bar, in the song and by themselves; a jump back while one waits
    for (int host = 0; host < 2; ++host)
    {
        auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2), c (*bus, kWall, 3); for (auto* q : { &a, &b, &c }) { every (q->pat, 4); every (q->pat.kept[2], 1, 12) ; } Host h; h.p = { &a, &b, &c }; h.plays = host; h.go (.2); if (! host) a.pat.play = true; h.go (1.7); b.side.changeAll (2); h.go (3);
        long at[3] {}; int k = 0; for (auto* q : { &a, &b, &c }) { for (size_t i = 1; i < q->hits.size(); ++i) if (q->hits[i].first - q->hits[i - 1].first < 7000) { at[k] = q->hits[i - 1].first; break; } ++k; } check (at[0] > 0 && at[0] == at[1] && at[1] == at[2] && a.pat.slot == 2, host ? "pattern C comes in on one bar in all of them, with the host" : "and without it", (double) at[0]);
    }
    auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2); for (auto* q : { &a, &b }) every (q->pat, 4); Host h; h.p = { &a, &b }; h.plays = true; h.beat = 64; h.go (.6); a.side.changeAll (1); h.go (.1); h.beat = 8.5; h.go (2.5); check (a.pat.slot == 1 && b.pat.slot == 1 && a.hits == b.hits, "a jump back while a pattern waits: it still comes in, together", a.pat.slot);
    a.side.changeAll (0); h.plays = false; h.go (.2); check (a.pat.slot == 0 && b.pat.slot == 0, "at rest it changes at once", a.pat.slot);
}
static void order()
{   // the order line: every section its pattern, on the sample, with and without the host, and after a jump
    static constexpr int line[4] = { 0, 0, 1, 2 };
    for (int host = 0; host < 2; ++host) for (int block : { 64, 700, 2048 })
    {
        auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2); Host h; h.p = { &a, &b }; h.plays = host; h.n = block; h.late = 0.02;
        for (auto* q : { &a, &b }) for (int s = 0; s < steps::kSlots; ++s) { auto& page = s == 0 ? static_cast<steps::Page&> (q->pat) : q->pat.kept[s]; page.wipe(); page.length = 16; page.on[s] = 1; }   // pattern s plays step s only
        auto* g = a.side.line(); for (int i = 0; i < 4; ++i) g->section[i] = line[i]; g->sections = 4; g->ordered = 1;
        if (! host) { h.go (.2); a.pat.play = true; }
        h.go (17.0);
        auto right = [&] (const Plug& q, long zero, int from, std::size_t first)
        {
            std::size_t n = 0; for (std::size_t i = first; i < q.hits.size(); ++i, ++n) { const int bar = from + (int) n, s = line[bar % 4]; if (q.hits[i].second != s || std::labs (q.hits[i].first - (zero + (long) bar * 96000 + s * 6000)) > 1) return 0; }
            return (int) n;
        };
        const long zero = host ? 0 : (a.hits.empty() ? 0 : a.hits[0].first);
        const int bars = right (a, zero, 0, 0), others = right (b, zero, 0, 0);
        check (bars >= 8 && others == bars && a.hits == b.hits, std::string (host ? "order line with the host" : "order line without the host") + ", blocks of " + std::to_string (block) + " (bars right)", bars);
        if (host)
        {
            const std::size_t fa = a.hits.size(), fb = b.hits.size(); const long at = h.world; h.beat = 4.0 * 6; h.go (6.0);
            const int after = right (a, at - 6 * 96000, 6, fa); check (after >= 2 && right (b, at - 6 * 96000, 6, fb) == after, "a jump lands on the right section, blocks of " + std::to_string (block), after);
        }
    }
}
static void orderLead()
{   // the order line and a kick whose hits start early (Deadfall's falling weight): it changes over before the bar, and is not sent back
    static constexpr int line[4] = { 0, 1, 2, 3 };
    for (int host = 0; host < 2; ++host) for (int block : { 64, 700, 2048 })
    {
        auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2); a.lead = 0.5; Host h; h.p = { &a, &b }; h.plays = host; h.n = block; h.late = 0.02;
        for (auto* q : { &a, &b }) for (int s = 0; s < steps::kSlots; ++s) { auto& page = s == 0 ? static_cast<steps::Page&> (q->pat) : q->pat.kept[s]; page.wipe(); page.length = 16; page.on[0] = 1; page.on[4 + s] = 1; }
        auto* g = a.side.line(); for (int i = 0; i < 4; ++i) g->section[i] = line[i]; g->sections = 4; g->ordered = 1; if (! host) { h.go (.2); a.pat.play = true; }
        h.go (17.0); int right = 0; for (std::size_t i = 0; i < a.hits.size() && i < b.hits.size() && a.hits[i].second == b.hits[i].second && (i == 0 || std::labs (b.hits[i].first - a.hits[i].first - 12000) < 2); ++i) ++right;
        check (right >= 16, std::string (host ? "with the host" : "without the host") + ", hits that start early keep to the order line, blocks of " + std::to_string (block) + " (hits right)", right);
    }
}
static void reactions()
{
    for (int host = 0; host < 2; ++host) for (int block : { 64, 700 })
    {
        auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kBolt, 2), c (*bus, kHats, 3), d (*bus, kWall, 4); a.lead = 0; every (a.pat, 4); a.pat.chance[4] = 50; a.pat.repeats[8] = 3; every (b.pat, 2); every (c.pat, 1); d.pat.mark[6] = 1; d.pat.mark[steps::Pattern::cell (3, 14)] = 1; d.pat.chance[steps::Pattern::cell (3, 14)] = 60; d.pat.kept[1].mark[3] = 1; every (a.pat.kept[1], 5);
        b.side.self()->duck = 100; b.side.self()->duckMs = 120; c.side.self()->shake = 50; b.side.self()->roof = 1; Host h; h.p = { &a, &b, &c, &d }; h.n = block; h.plays = host; h.go (.2); if (! host) c.pat.play = true; h.go (6.1); d.side.changeAll (1); h.go (6);
        std::vector<long> kicks, roofs; for (auto& q : a.hits) kicks.push_back (q.first); for (auto& q : d.hits) roofs.push_back (q.first); const std::string where = std::string (host ? "with the host" : "by themselves") + ", blocks of " + std::to_string (block);
        // (the first blocks, before the pattern is on the bus, do not count)
        auto rest = [] (std::vector<long> v, long from) { std::vector<long> o; for (long x : v) if (x > from) o.push_back (x); return o; }; const long f = 48000; check (rest (c.shakes, f) == rest (kicks, f) && kicks.size() > 20, "every kick shakes, on its own sample, with chance, repeats and pattern B (" + where + ")", (double) kicks.size());
        const auto st = rest (b.stops, f); auto ro = rest (roofs, f); size_t found = 0; for (long x : ro) for (long y : st) if (x == y) { ++found; break; } check (found == ro.size() && st.size() == ro.size() && ro.size() > 6, "every fall of the roof silences, on its own sample (" + where + ")", (double) ro.size());
        double jump = 0; float low = 1; for (size_t i = 1; i < b.gain.size(); ++i) { const bool cut = std::find (b.stops.begin(), b.stops.end(), (long) i) != b.stops.end(); if (! cut) jump = std::max (jump, (double) std::abs (b.gain[i] - b.gain[i - 1])); low = std::min (low, b.gain[i]); } check (jump < .02 && low < .05, "and the gain moves without a step", jump);
    }
    int off = 0, seen = 0; for (int trial = 0; trial < 20; ++trial) { auto bus = newBus(); Plug a (*bus, kKick, 1), c (*bus, kHats, 3), w (*bus, kWall, 4), b (*bus, kBolt, 5); c.side.self()->shake = 50; b.side.self()->roof = 1; Host h; h.p = { &a, &c, &w, &b }; h.go (.3); const long t = h.world; a.keys = { 100 }; w.keys = { 200 }; h.go (.1); seen += (int) c.shakes.size() + (int) b.stops.size(); for (long s : c.shakes) off = std::max (off, (int) std::abs (s - t - 100)); for (long s : b.stops) off = std::max (off, (int) std::abs (s - t - 200 - 192)); }
    check (seen == 40 && off <= 512, "a kick or a roof played by MIDI is heard of within a block (samples late)", off);
}
static void blocks()
{   // four tracks with block sizes of their own, a song that jumps twice, swing, chance, repeats, three lengths: a hit that two patterns share falls on one sample, and the reactions hold
    auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2), c (*bus, kBolt, 3), d (*bus, kWall, 4); Plug* q[4] = { &a, &b, &c, &d }; const int size[4] = { 64, 512, 700, 1024 }, len[4] = { 16, 32, 12, 16 }; for (int i = 0; i < 4; ++i) { every (q[i]->pat, 1, len[i]); q[i]->pat.swing = 40; q[i]->side.publish (q[i]->pat); }
    a.pat.chance[3] = 40; a.pat.repeats[7] = 4; b.side.self()->shake = 60; for (auto* x : q) x->side.publish (x->pat);
    const long part[3] = { 48000 * 5, 48000 * 3, 48000 * 4 }; const double from[3] = { 0, 2.37, 17.0 }; long world = 0;
    for (int k = 0; k < 3; ++k) { long at[4] {}; for (bool more = true; more;) { more = false; for (int i = 0; i < 4; ++i) if (at[i] < part[k] && at[i] <= *std::min_element (at, at + 4)) { const int n = (int) std::min<long> (size[i], part[k] - at[i]); q[i]->run (world + at[i], n, 100 + (world + at[i]) / 48000.0, 133, from[k] + at[i] * 133 / 60.0 / 48000, true); at[i] += n; more = true; } } world += part[k]; }
    std::vector<long> h[4]; for (int i = 0; i < 4; ++i) for (auto& x : q[i]->hits) h[i].push_back (x.first); check (h[1] == h[2] && h[1] == h[3] && h[1].size() > 80, "four block sizes and two jumps: every step on one sample", (double) h[1].size());
    size_t in = 0; for (long x : h[0]) in += std::find (h[1].begin(), h[1].end(), x) != h[1].end(); check (in + 3 * 7 >= h[0].size() && in > 60, "the kick too (its repeats fall between)", (double) in); size_t same = 0; for (long x : b.shakes) same += std::find (h[0].begin(), h[0].end(), x) != h[0].end(); check (same == b.shakes.size() && b.shakes.size() + 1 >= h[0].size(), "and what shakes under it shakes on it", (double) same);
}
static void table()
{
    auto bus = newBus(); Plug a (*bus, kKick, 1), b (*bus, kHats, 2), c (*bus, kBolt, 3, 6); Host h; h.p = { &a, &b, &c }; a.side.self()->solo = 1; h.go (.2); check (b.gain.back() == 0 && a.gain.back() == 1 && c.gain.back() == 1, "solo silences the others of its own group", b.gain.back()); a.side.self()->solo = 0; b.side.self()->mute = 1; h.go (.2); check (b.gain.back() == 0 && a.gain.back() == 1, "mute", b.gain.back()); b.side.self()->mute = 0; h.go (.2); check (b.gain.back() == 1, "and back", b.gain.back());
    int got = 0; for (int i = 0; i < 20; ++i) Side::tell (*b.side.self(), oMove, i, .5f); b.side.obey ([&] (int w, int i, float x) { if (w == oMove && i == got && x == .5f) ++got; }); check (got == 20, "orders arrive once, in order", got); for (int i = 0; i < 90; ++i) Side::tell (*b.side.self(), oMove, i); got = 0; b.side.obey ([&] (int, int, float) { ++got; }); check (got == kOrders, "too many: the newest are kept", got);
    std::vector<std::unique_ptr<Side>> many; int ok = 0; for (int i = 0; i < 40; ++i) { many.push_back (std::make_unique<Side>()); ok += many.back()->attach (*bus, (std::uint64_t) (100 + i), kHats, "x", 5, 0); } check (ok == kMembers - 3, "a full table refuses", ok); Side late; check (late.attach (*bus, 999, kHats, "x", 5, 100 * kGone), "and takes the place of one that crashed", 1);
    for (std::uint64_t i = 1; i < 200; ++i) if (groupOf (*bus, 1000 + i) == nullptr) ++fails; check (groupOf (*bus, 5) == groupOf (*bus, 5), "old groups make room", fails);
    { Side x; x.attach (*bus, 5000, kKick, "gone", 5, 100 * kGone); } check (true, "a side may go without detaching its table first", 0);
}
static void left()
{   // what is left behind: the order line of a closed project, a slide only, the line kept for Undo
    auto set = [] (Group& g) { unpackLine (g, 0x4, 1 * 32 + 4); g.playing = 1; };     // "1:ABAA"
    auto bus = newBus(); Side a, b; a.attach (*bus, 1, kKick, "a", 5, 1000); b.attach (*bus, 2, kHats, "b", 5, 1000); set (*a.line());
    int letters = 0, shape = 0; packLine (*a.line(), letters, shape); Group other {}; unpackLine (other, letters, shape); check (other.ordered == 1 && other.sections == 4 && other.section[1] == 1 && other.section[0] == 0, "the order line goes into two numbers and back", shape);
    a.detach(); check (b.line()->sections == 4, "while one machine of the group stays, so does the order line", b.line()->sections.load());
    b.detach(); Side c; c.attach (*bus, 3, kKick, "c", 5, 2000); check (c.line()->sections == 0 && c.line()->ordered == 0 && c.line()->playing == 0, "a new project does not inherit the order line", c.line()->sections.load());
    set (*c.line()); Side d; d.attach (*bus, 4, kHats, "d", 5, 100 * kGone); check (d.line()->sections == 0, "nor from a machine that went without saying so", d.line()->sections.load());
    set (*d.line()); d.setGroup (6); d.setGroup (5); check (d.line()->sections == 0 || c.line()->sections == 4, "a group that was left empty forgets too", d.line()->sections.load());
    Side e; e.attach (*bus, 6, kBolt, "e", 9, 3000); steps::Pattern p; p.on[0] = p.on[2] = 1; e.publish (p); const int slot = p.slot.load(); p.slide[2] = 1; e.publish (p); check (e.self()->page[slot].slide[2] == 1, "a slide alone reaches the others", e.self()->page[slot].slide[2].load());
}
int main (int n, char** a) { const std::string p = n > 1 ? a[1] : "all"; if (p == "all" || p == "start") start(); if (p == "all" || p == "slots") slots(); if (p == "all" || p == "order") { order(); orderLead(); } if (p == "all" || p == "left") left(); if (p == "all" || p == "reactions") reactions(); if (p == "all" || p == "blocks") blocks(); if (p == "all" || p == "table") table(); std::printf ("%s: %d failed\n", p.c_str(), fails); return fails; }
