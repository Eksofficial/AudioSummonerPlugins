#pragma once

// The Muster: plugins with a step pattern (SkSteps.h) that play together (plain C++, opt-in: Traits kMuster in SkProcessor.h).
//
// Every plugin of a project puts itself on a table all of them can read (the bus): its pattern, its clock, its level. From there:
//  - one start and stop: Play in one window starts every one that is included, bar 1 on the same sample, also when the host is not running;
//  - A to D change over in all of them on the same bar;
//  - reactions: a plugin can duck under the kick, be shaken by it, or be silenced when the roof falls. When the kick (or the roof) plays from its
//    pattern, the listener works the hits out from the same pattern and is exact to the sample; when it is played by MIDI, the listener hears of it
//    in the block it happens or in the next one;
//  - levels, mute, solo and shared controls, which any window can set.
//
// Clocks. When the host runs, everything follows its position, which is the same for all. When it does not, plugins share no clock, only the fact that
// a host asks each of them for one block in every round. Side::Sync compares block counts with the time of day and takes the answer most rounds agree on.
//
// Threads: begin() and tick() belong to the audio thread, everything else to the message thread. Nothing on the bus is ever waited for.
// Test: tests/muster_test.cpp. The host's side (the shared file, saving) is SkMusterHost.h, the window SkMusterUI.h.

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include "SkSteps.h"

namespace sk { namespace muster
{
    constexpr std::uint32_t kLayout = 3;   // 2: eight rows, and Palisade. 3: the lock against the dice, the order line
    constexpr int kSections = 16;
    constexpr int kMembers = 32, kGroups = 32, kOrders = 32, kShared = 4;
    enum Kind { kNoKind = 0, kKick, kHats, kBolt, kWall, kRow };
    enum Shared { sVolume = 0, sDrive, sYard, sWidth, sSwing };                         // what the shared dials move (the first four are parameters)
    enum Order { oNone = 0, oSet, oMove, oCell, oLength, oRate, oSave, oLoad, oRoll, oBack, oSong, oMark, oWas };   // oSet, oMove: which, 0..1; oCell: cell, on; oSave, oLoad: a file's number
                                                                                                                      // oMark: keep the steps for Undo; oWas: the order line as it was before a song (packLine)

    struct Command { std::atomic<std::uint32_t> ready; std::atomic<int> what, a; std::atomic<float> x; };
    struct Clock { std::atomic<std::uint32_t> turn; std::atomic<std::int64_t> sample; std::atomic<double> wall; std::atomic<int> block; };   // the start of its last block
    struct Struck { std::atomic<std::uint32_t> count; std::atomic<std::int64_t> at; std::atomic<float> velocity; };

    struct Member
    {
        std::atomic<std::uint64_t> id;                                                  // 0: free
        std::atomic<std::int64_t> seen;                                                 // ms, from the message thread: a plugin that is gone stops counting
        std::atomic<std::uint64_t> group; std::atomic<int> kind; std::atomic<std::uint32_t> named; char name[32], track[48];
        // what any window may set, and the plugin keeps with its session
        std::atomic<int> in, mute, solo, duck /* % */, duckMs, shake /* % */, roof, lock;
        // what it plays
        std::atomic<std::uint32_t> version; steps::Page page[steps::kSlots]; std::atomic<int> lanes, markAlone, slot, next; std::atomic<double> nextAt;
        std::atomic<int> withHost, runs /* 0 at rest, 1 by itself, 2 with the host */, step; std::atomic<double> pos, lead; std::atomic<float> level, value[kShared];
        Clock clock; Struck struck, shut;
        std::atomic<std::uint32_t> orders; Command order[kOrders];
    };
    struct Group { std::atomic<std::uint64_t> id; std::atomic<std::uint32_t> playTurn, slotTurn; std::atomic<int> playing, from; std::atomic<std::int64_t> start; std::atomic<int> slot; std::atomic<double> slotAt; std::atomic<int> ordered /* 0 off, else bars a section */, sections, section[kSections]; std::atomic<std::uint32_t> lineTurn; };
    struct Bus { std::atomic<std::uint32_t> layout; Group group[kGroups]; Member member[kMembers]; };
    // (a file of zeros is a valid, empty bus: nothing in it is ever constructed)
    inline constexpr std::int64_t kGone = 4000, kCrashed = 15000;                                          // ms without a sign of life

    inline Group* groupOf (Bus& b, std::uint64_t id)
    {
        const int from = (int) (id % (std::uint64_t) kGroups);
        for (int i = 0; i < kGroups; ++i) { auto& g = b.group[(from + i) % kGroups]; std::uint64_t was = g.id.load(); if (was == id || (was == 0 && (g.id.compare_exchange_strong (was, id) || was == id))) return &g; }
        // full of projects that were closed long ago: take one nobody is in
        for (int i = 0; i < kGroups; ++i) { auto& g = b.group[(from + i) % kGroups]; auto was = g.id.load(); bool used = false; for (const auto& m : b.member) used = used || (m.id.load() != 0 && m.group.load() == was); if (! used && g.id.compare_exchange_strong (was, id)) { g.playing.store (0); return &g; } }
        return nullptr;
    }

    // the order line in two numbers, to hand to every machine before a song replaces it
    inline void packLine (const Group& g, int& letters, int& shape)
    {
        std::uint32_t l = 0; for (int i = 0; i < kSections; ++i) l |= (std::uint32_t) (g.section[i].load() & 3) << (2 * i);
        letters = (int) l; shape = std::clamp (g.ordered.load(), 0, 4) * 32 + std::clamp (g.sections.load(), 0, kSections);
    }
    inline void unpackLine (Group& g, int letters, int shape)
    {
        const auto l = (std::uint32_t) letters; for (int i = 0; i < kSections; ++i) g.section[i].store ((int) ((l >> (2 * i)) & 3u));
        g.sections.store (std::clamp (shape % 32, 0, kSections)); g.ordered.store (std::clamp (shape / 32, 0, 4));
    }

    //==============================================================================
    class Side
    {
    public:
        // ---------- the message thread
        bool attach (Bus& b, std::uint64_t id, int kind, const char* name, std::uint64_t groupId, std::int64_t ms)
        {
            detach(); if (id == 0) id = 1;
            for (int round = 0; round < 2 && me == nullptr; ++round)
                for (auto& m : b.member)
                {
                    std::uint64_t was = m.id.load(); if (was != 0 && (round == 0 || ms - m.seen.load() < 10 * kGone)) continue;     // (first a free place, then one whose plugin crashed)
                    if (! m.id.compare_exchange_strong (was, id)) continue;
                    me = &m; break;
                }
            if (me == nullptr) return false;
            auto& m = *me; m.seen.store (ms); m.kind.store (kNoKind); m.group.store (groupId); m.in.store (1); m.lock.store (0); m.mute.store (0); m.solo.store (0); m.duck.store (0); m.duckMs.store (180); m.shake.store (0); m.roof.store (0);
            m.runs.store (0); m.step.store (-1); m.orders.store (0); for (auto& o : m.order) o.ready.store (0); m.struck.count.store (0); m.shut.count.store (0); m.clock.block.store (0); now.store (ms); m.track[0] = 0; setText (m, m.name, name); read = 0; sent = 0;
            bus = &b; myKind = kind; group.store (groupOf (b, groupId)); forgetIfAlone(); m.kind.store (kind); live.store (true, std::memory_order_release); return true;
        }
        void detach() { if (me != nullptr) { live.store (false); forgetIfAlone(); me->kind.store (kNoKind); me->group.store (0); me->id.store (0); } me = nullptr; bus = nullptr; group.store (nullptr); }
        bool attached() const { return me != nullptr; }
        Group* line() const { return group.load(); }   // where the order line lives
        Member* self() const { return me; }
        Bus* table() const { return bus; }
        void setGroup (std::uint64_t id) { if (me != nullptr && id != me->group.load()) { forgetIfAlone(); me->group.store (id); group.store (groupOf (*bus, id)); forgetIfAlone(); } }
        void setTrack (const char* t) { if (me != nullptr) setText (*me, me->track, t); }
        void heartbeat (std::int64_t ms) { if (me != nullptr) me->seen.store (ms); now.store (ms); }
        bool alive (const Member& m) const { return m.id.load() != 0 && m.kind.load() != kNoKind && now.load() - m.seen.load() < kGone; }
        bool mine (const Member& m) const { return me != nullptr && alive (m) && m.group.load() == me->group.load(); }
        static std::string text (const Member& m, const char* s, std::size_t n) { char c[64] {}; for (int i = 0; i < 4; ++i) { const auto v = m.named.load(); std::memcpy (c, s, std::min (n, sizeof c - 1)); if ((v & 1) == 0 && v == m.named.load()) break; } return c; }

        // the pattern, when it has changed
        void publish (const steps::Pattern& p)
        {
            if (me == nullptr) return;
            std::uint32_t h = 2166136261u; auto mix = [&h] (int v) { h = (h ^ (std::uint32_t) v) * 16777619u; }; const int now0 = p.slot.load(); mix (now0); mix (p.lanes()); mix (p.withHost.load());
            auto pageOf = [&] (int s) -> const steps::Page& { if (s == now0) return p; return p.kept[s]; };
            for (int s = 0; s < steps::kSlots; ++s) { const auto& q = pageOf (s); mix (q.length.load()); mix (q.rate.load()); mix (q.swing.load()); for (int c = 0; c < p.lanes() * steps::kMax; ++c) mix (q.on[c] + 2 * q.mark[c] + 4 * q.velocity[c] + 1024 * q.repeats[c] + 32768 * q.chance[c] + 4194304 * q.slide[c]); }
            if (h == sent || p.slot.load() != now0) return;
            sent = h; me->version.fetch_add (1); for (int s = 0; s < steps::kSlots; ++s) me->page[s].copy (pageOf (s)); me->lanes.store (p.lanes()); me->markAlone.store (p.markAlone ? 1 : 0); me->withHost.store (p.withHost.load() ? 1 : 0);
            if (p.slot.load() != now0) sent = 0;                                         // (it changed over while it was copied: again next time)
            me->version.fetch_add (1);
        }
        // an order for a plugin; it is carried out by that plugin's own timer
        static void tell (Member& m, int what, int a = 0, float x = 0.0f) { const auto n = m.orders.fetch_add (1); auto& c = m.order[n % (std::uint32_t) kOrders]; c.ready.store (0); c.what.store (what); c.a.store (a); c.x.store (x); c.ready.store (n + 1); }
        template <class F> void obey (F&& f)
        {
            if (me == nullptr) return;
            const auto n = me->orders.load(); if (n - read > (std::uint32_t) kOrders) read = n - (std::uint32_t) kOrders;
            for (; read != n; ++read) { auto& c = me->order[read % (std::uint32_t) kOrders]; const auto r = c.ready.load(); if (r != read + 1) { if (r == 0 || r < read + 1) break; continue; } f (c.what.load(), c.a.load(), c.x.load()); }
        }
        // pattern A to D for every one that is included; false: this plugin is on its own, do it here
        bool changeAll (int slot)
        {
            auto* g = group.load(); if (g == nullptr || me == nullptr || me->in.load() == 0) return false;
            double at = -1.0; for (const auto& m : bus->member) if (mine (m) && m.in.load() && m.runs.load() != 0) { at = (std::floor ((m.pos.load() + 0.25) / steps::kBar + 1.0e-9) + 1.0) * steps::kBar; if (m.runs.load() == 2) break; }
            g->slot.store (slot); g->slotAt.store (at); g->slotTurn.fetch_add (1); return true;
        }

        // ---------- the audio thread
        // before the engine's setTransport(). lead: how early the engine starts its hits (quarter notes)
        void begin (steps::Pattern& p, double lead, double sampleRate, double bpm, double ppq, bool hostPlaying, int n, double wall)
        {
            stopNow = false; shakeNow = 0.0f; auto* g = group.load(); if (! live.load (std::memory_order_acquire) || g == nullptr || me == nullptr) { active = false; return; }
            auto& m = *me; sr = sampleRate > 0.0 ? sampleRate : 48000.0; inc = std::clamp (bpm, 5.0, 2000.0) / 60.0 / sr; count += block; block = n; at = 0; const std::int64_t here = count;
            m.clock.turn.fetch_add (1); m.clock.sample.store (here); m.clock.wall.store (wall); m.clock.block.store (n); m.clock.turn.fetch_add (1); m.lead.store (lead);
            const bool with = hostPlaying && p.withHost.load(), in = m.in.load() != 0; if (g != wasGroup || ! active || in != wasIn) { wasGroup = g; wasIn = in; playTurn = g->playTurn.load(); slotTurn = g->slotTurn.load(); wasPlay = p.play.load(); waiting = false; joinIn = 8; }
            active = true; bool anchored = false;
            if (in)
            {
                if (const auto t = g->slotTurn.load(); t != slotTurn) { slotTurn = t; const int s = g->slot.load(); const double w = g->slotAt.load(); p.want (s, w); for (auto* q : { &kick, &roof }) if (q->on) q->pat.want (s, w); }
                const bool play = p.play.load();
                if (hostPlaying) { wasPlay = play; waiting = false; playTurn = g->playTurn.load(); if (with) g->playing.store (0); }
                else if (const auto t = g->playTurn.load(); t != playTurn)
                {
                    playTurn = t; p.play.store (g->playing.load() != 0); wasPlay = p.play.load(); waiting = wasPlay; from = g->from.load(); zero = g->start.load(); sync[0].clear();
                }
                else if (play != wasPlay)
                {   // Play or stop in this window: for all of them, from a moment that every one of them can still reach
                    wasPlay = play; const int i = (int) (me - bus->member);
                    if (play) { double most = lead; for (const auto& o : bus->member) if (o.id.load() != 0 && o.in.load() && o.group.load() == m.group.load()) most = std::max (most, o.lead.load()); zero = here + (std::int64_t) std::ceil (std::max (0.06 * sr, 4.0 * n) + std::min (most, 16.0) / inc); from = i; g->from.store (i); g->start.store (zero); waiting = true; }
                    g->playing.store (play ? 1 : 0); playTurn = g->playTurn.fetch_add (1) + 1;
                }
                else if (! play && g->playing.load() != 0 && joinIn > 0 && --joinIn == 0)
                {   // a plugin loaded while the others play falls in with them
                    for (int i = 0; i < kMembers; ++i) if (auto& o = bus->member[i]; &o != me && o.id.load() != 0 && o.group.load() == m.group.load() && o.runs.load() == 1) { joining = i; sync[0].clear(); joinIn = -8; break; }
                }
                if (joinIn < 0)
                {
                    auto& o = bus->member[joining]; std::int64_t s; double q; if (o.runs.load() != 1) joinIn = 0;
                    else if (sync[0].hear (o, here, wall, sr, &s, &q) && ++joinIn == 0) { p.play.store (true); wasPlay = true; p.from.store (q + (double) (here - (s + sync[0].off)) * inc); mine_ = p.from.load(); anchored = true; }
                }
            }
            if (waiting)
            {   // counted down in this plugin's own samples, better known with every block
                const bool own = from == (int) (me - bus->member); if (! own && from >= 0 && from < kMembers) sync[0].hear (bus->member[from], here, wall, sr);
                mine_ = (double) (here - (zero + (own ? 0 : sync[0].off))) * inc; p.from.store (mine_); anchored = true; if (mine_ >= -std::max (lead, 0.0) - 2.0 * n * inc) waiting = false;
            }
            const bool plays = p.play.load() && ! with; if (plays && ! anchored) mine_ += moved; moved = inc * n;
            // the order line: each section its letter, from the place in the song; the next one is armed for the exact quarter note
            if (const int bars = g->ordered.load(), many = std::clamp (g->sections.load(), 0, kSections); bars > 0 && many > 0 && in && (with || plays))
            {
                const double len = steps::kBar * std::clamp (bars, 1, 4), here_ = std::max (0.0, with ? ppq : mine_); const auto part = (std::int64_t) std::floor ((here_ + 1.0e-6) / len);
                auto letter = [&] (std::int64_t k) { return std::clamp (g->section[(int) (k % many)].load(), 0, steps::kSlots - 1); };
                // (hits that start early have changed over already, a lead before the end of the section: that is not to be taken back)
                const bool ahead = lead > 0.0 && p.slot.load() == letter (part + 1) && here_ >= (double) (part + 1) * len - lead - 1.0e-6;
                if (ahead) { p.next.store (-1); p.nextAt.store (-1.0); }
                else if (p.slot.load() != letter (part)) p.change (letter (part));
                if (ahead) {}
                else if (letter (part + 1) != letter (part)) p.want (letter (part + 1), (double) (part + 1) * len); else { p.next.store (-1); p.nextAt.store (-1.0); }
            }
            const double pos = hostPlaying ? ppq : mine_; m.runs.store (with ? 2 : plays ? 1 : 0); m.pos.store (pos); m.slot.store (p.slot.load()); m.next.store (p.next.load()); m.nextAt.store (p.nextAt.load()); m.step.store (p.now.load());

            // the reactions: the kick's and the roof's patterns, followed from here
            bool solo = false; Member* k = nullptr; Member* r = nullptr; const auto mineIs = m.group.load();
            for (auto& o : bus->member) if (o.id.load() != 0 && o.group.load() == mineIs && now.load() - o.seen.load() < kCrashed) { if (o.solo.load()) solo = true; if (o.in.load() == 0 || &o == me) continue; if (o.kind.load() == kKick && k == nullptr) k = &o; if (o.kind.load() == kWall && r == nullptr) r = &o; }
            const bool wantKick = in && k != nullptr && (m.duck.load() > 0 || m.shake.load() > 0), wantRoof = in && r != nullptr && m.roof.load() != 0;
            depth = 0.01 * m.duck.load(); back = std::exp (-1.0 / (sr * 0.001 * std::max (10, m.duckMs.load()) * 0.35)); shakeBy = 0.01f * (float) m.shake.load();
            kick.follow (wantKick ? k : nullptr, 0.0, false, bpm, pos, hostPlaying, sr); roof.follow (wantRoof ? r : nullptr, 0.006 * sr * inc, true, bpm, pos, hostPlaying, sr);
            if (wantKick) kick.midi (sync[1], *k, k->struck, here, wall, sr); if (wantRoof) roof.midi (sync[2], *r, r->shut, here, wall, sr);
            open = (m.mute.load() != 0 || (solo && m.solo.load() == 0)) ? 0.0 : 1.0; plain = open == 1.0 && door == 1.0 && ! wantKick && ! wantRoof && env == 0.0 && fade < 0;
        }
        // a key was pressed at this sample of the block: the kick's or the roof's, for those that listen
        void struckAt (int offset, float velocity) { if (active) { auto& s = me->struck; s.at.store (count + offset); s.velocity.store (velocity); s.count.fetch_add (1); } }
        void shutAt (int offset) { if (active) { auto& s = me->shut; s.at.store (count + offset); s.velocity.store (1.0f); s.count.fetch_add (1); } }
        void playedAt (int offset) { lastKey = count + offset; }                         // (any key of this plugin's own)

        // every sample, before the engine's. The gain for its output; then see stops() and shaken()
        float tick()
        {
            if (plain) return 1.0f;
            stopNow = false; shakeNow = 0.0f; const std::int64_t t = count + at; ++at;
            kick.tick (t, [this] (float v, double) { rise = std::max (0.4 + 0.6 * v, env); shakeNow = v * shakeBy; });
            roof.tick (t, [this, t] (float, double early) { if (early > 0.0 || t - lastKey > (std::int64_t) (0.03 * sr)) { fade = fades = std::max (1, (int) std::ceil (early * sr - 0.01)); if (early <= 0.0) fade = fades = (int) (0.004 * sr); } });
            if (rise > env) { env = std::min (rise, env + 1.0 / (0.0015 * sr)); if (env >= rise) rise = 0.0; } else { rise = 0.0; env *= back; if (env < 1.0e-5) env = 0.0; }
            door += (open - door) * (1.0 / (0.004 * sr)); if (std::abs (door - open) < 1.0e-4) door = open;
            double g = door * (1.0 - depth * env);
            if (fade > 0) { g *= (double) (fade - 1) / fades; --fade; } else if (fade == 0) { fade = -1; stopNow = true; }     // what rang is gone, and a hit that falls on this very sample is heard whole
            return (float) g;
        }
        bool stops() const { return stopNow; }
        float shaken() const { return shakeNow; }

    private:
        // how far another plugin's count of samples is from this one's
        struct Sync
        {
            std::int64_t got[16] {}, off = 0; int n = 0; std::uint64_t whose = 0;
            void clear() { n = 0; off = 0; whose = 0; }
            bool hear (const Member& o, std::int64_t here, double wall, double sr, std::int64_t* sample = nullptr, double* pos = nullptr)
            {
                if (const auto i = o.id.load(); i != whose) { clear(); whose = i; }
                for (int tries = 0; tries < 4; ++tries)
                {
                    const auto t = o.clock.turn.load(); const auto s = o.clock.sample.load(); const auto w = o.clock.wall.load(); const int b = o.clock.block.load(); const double q = o.pos.load(); if ((t & 1) != 0 || b <= 0 || t != o.clock.turn.load()) continue;
                    if (sample != nullptr) *sample = s; if (pos != nullptr) *pos = q;
                    const std::int64_t rounds = std::llround ((wall - w) * sr / b); if (std::abs ((double) rounds) > 1.0e6) return n > 0;
                    got[n++ & 15] = here - s - rounds * b; if (n >= 32) n -= 16;
                    const int m = std::min (n, 16); int best = 0; for (int i = 0; i < m; ++i) { int same = 0; for (int j = 0; j < m; ++j) same += got[j] == got[i]; if (same > best) { best = same; off = got[i]; } }
                    return true;
                }
                return n > 0;
            }
        };
        // another plugin's pattern, played here for its hits alone
        struct Shadow
        {
            steps::Pattern pat; steps::Player player; std::uint32_t version = 0, heard = 0; std::uint64_t whose = 0; bool on = false, marks = false, running = false; int astray = 0; std::int64_t due = -1; float dueVel = 0.0f; double rateWas = 0.0;
            void follow (Member* o, double lead, bool roofs, double bpm, double pos, bool hostPlaying, double sr)
            {
                if (o == nullptr) { if (on) { on = false; player.reset(); pat.play.store (false); due = -1; } whose = 0; return; }
                if (! on || o->id.load() != whose || sr != rateWas) { on = true; whose = o->id.load(); version = 0; heard = o->shut.count.load(); if (! roofs) heard = o->struck.count.load(); player.prepare (sr); rateWas = sr; marks = roofs; astray = 0; pat.next.store (-1); due = -1; }
                if (const auto v = o->version.load(); v != version && (v & 1) == 0)
                {
                    pat.voices = std::clamp (o->lanes.load(), 1, steps::kLanes); pat.markAlone = false; if (version == 0) pat.slot.store (std::clamp (o->slot.load(), 0, steps::kSlots - 1));
                    for (int s = 0; s < steps::kSlots; ++s) { steps::Page& d = s == pat.slot.load() ? static_cast<steps::Page&> (pat) : pat.kept[s]; d.copy (o->page[s]); for (int c = 0; roofs && c < steps::kCells; ++c) { d.on[c].store (o->page[s].mark[c].load()); d.repeats[c].store (1); } }
                    if (o->version.load() == v) version = v;
                }
                if (const int n = o->next.load(); n >= 0 && pat.next.load() < 0 && n != pat.slot.load()) pat.want (n, o->nextAt.load());
                if (const int s = o->slot.load(); s != pat.slot.load() && pat.next.load() < 0) { if (++astray > 8) { pat.change (std::clamp (s, 0, steps::kSlots - 1)); astray = 0; } } else astray = 0;
                const int runs = o->runs.load(); const bool with = o->withHost.load() != 0; pat.withHost.store (with); pat.play.store (! hostPlaying && runs == 1); player.lead = lead; player.gate = 0.1;
                player.begin (pat, bpm, pos, hostPlaying, &pos); running = player.isRunning();
            }
            void midi (Sync& s, const Member& o, const Struck& e, std::int64_t here, double wall, double sr)
            {
                s.hear (o, here, wall, sr); const auto c = e.count.load(); if (c == heard) return;
                heard = c; due = std::max (here, e.at.load() + s.off); dueVel = e.velocity.load();
            }
            template <class F> void tick (std::int64_t t, F&& f)
            {
                if (! on) return;
                if (due >= 0 && t >= due) { due = -1; f (dueVel, 0.0); }
                if (running) player.tick (pat, [&] (const steps::Hit& h) { f ((float) h.velocity / 127.0f, h.early); }, [] (int) {});
            }
        };

        // Nobody else is in this group (one that gave no sign of life for long counts as gone): what its last project agreed on is forgotten,
        // the order line above all, so that the next project does not play by it
        void forgetIfAlone()
        {
            auto* g = group.load(); if (g == nullptr || me == nullptr || bus == nullptr) return;
            const auto mineIs = me->group.load(); for (const auto& o : bus->member) if (&o != me && o.id.load() != 0 && o.group.load() == mineIs && now.load() - o.seen.load() < 10 * kGone) return;
            g->ordered.store (0); g->sections.store (0); for (auto& x : g->section) x.store (0); g->playing.store (0); g->slot.store (0); g->slotAt.store (-1.0);
        }
        static void setText (Member& m, char* to, const char* s) { m.named.fetch_add (1); const std::size_t room = to == m.name ? sizeof m.name : sizeof m.track; std::strncpy (to, s == nullptr ? "" : s, room - 1); to[room - 1] = 0; m.named.fetch_add (1); }

        Bus* bus = nullptr; Member* me = nullptr; std::atomic<Group*> group { nullptr }; std::atomic<bool> live { false }; int myKind = 0; std::atomic<std::int64_t> now { 0 }; std::uint32_t read = 0, sent = 0;
        // the audio thread's
        Group* wasGroup = nullptr; bool active = false, wasIn = false, wasPlay = false, waiting = false, stopNow = false, plain = true; std::uint32_t playTurn = 0, slotTurn = 0; int from = 0, joinIn = 8, joining = 0, at = 0, block = 0, fade = -1, fades = 1;
        std::int64_t count = 0, zero = 0, lastKey = -1000000; double sr = 48000.0, inc = 0.0, mine_ = 0.0, moved = 0.0, depth = 0.0, back = 0.999, env = 0.0, rise = 0.0, open = 1.0, door = 1.0; float shakeNow = 0.0f, shakeBy = 0.0f;
        Sync sync[3]; Shadow kick, roof;
    };
}}
