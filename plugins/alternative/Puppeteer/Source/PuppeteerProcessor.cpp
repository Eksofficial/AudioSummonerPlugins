#include "PuppeteerProcessor.h"

using namespace sk::link;

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PuppeteerProcessor();
}

PuppeteerProcessor::PuppeteerProcessor()
{
    infoStore = std::make_unique<std::array<TargetInfo, kTargets>>();
    infos = infoStore.get();
    pupId = newId();
    mapBus();
    timerCallback();
    startTimerHz (15);
}

PuppeteerProcessor::~PuppeteerProcessor()
{
    stopTimer();
    if (auto* b = globalBus())
    {
        // take every thread out of the linked plugins, then free the slot
        if (pupSlot >= 0)
        {
            for (int t = 0; t < kTargets; ++t)
                if (b->t[t].bank[pupSlot].owner.load() == pupId) writeRoutes (*b, t, pupSlot, pupId, nullptr, 0);
            if (b->pups[pupSlot].id.load() == pupId) { b->pups[pupSlot].beat.store (0); b->pups[pupSlot].state.store (0u); }
        }
    }
}

//==============================================================================
const PuppeteerProcessor::Linked* PuppeteerProcessor::findLinked (uint64_t id) const
{
    for (auto& l : live) if (l.id == id) return &l;
    return nullptr;
}

bool PuppeteerProcessor::threadLive (const Thread& t) const
{
    if (auto* l = findLinked (t.target))
        for (auto& p : l->params) if (p.first == t.param) return true;
    return false;
}

juce::String PuppeteerProcessor::threadTitle (const Thread& t) const
{
    if (auto* l = findLinked (t.target))
        for (auto& p : l->params) if (p.first == t.param) return p.second;
    if (const auto k = known.find (t.target); k != known.end())
        if (const auto p = k->second.params.find (t.param); p != k->second.params.end() && p->second.isNotEmpty()) return p->second;
    return t.param;
}

juce::String PuppeteerProcessor::threadPlace (const Thread& t) const
{
    if (auto* l = findLinked (t.target)) return threadLive (t) ? l->title() : l->title() + " has no such knob";
    if (const auto k = known.find (t.target); k != known.end()) return k->second.plugin + (k->second.track.isNotEmpty() ? ", " + k->second.track : juce::String()) + " is not loaded now";
    return "This plugin is not loaded now";
}

juce::Colour PuppeteerProcessor::threadColour (const Thread& t) const
{
    if (auto* l = findLinked (t.target)) return l->colour;
    if (const auto k = known.find (t.target); k != known.end()) return k->second.colour;
    return {};
}

PuppeteerProcessor::Kept PuppeteerProcessor::threadKept (const Thread& t) const
{
    auto* l = findLinked (t.target);
    return l != nullptr ? keptBy (l->plugin, t.param) : Kept::no;
}

PuppeteerProcessor::Kept PuppeteerProcessor::keptBy (const juce::String& plugin, const juce::String& id)
{
    // measured: every control of every linked plugin from end to end, and the delay it reports
    static const std::map<juce::String, juce::StringArray> delays {
        { "Aether", { "quality", "mode", "lowdetail" } }, { "Herald", { "latency" } }, { "Leyline", { "look" } }, { "Revenant", { "mode" } },
        { "Temper", { "quality" } }, { "Thud", { "look" } },
        { "Sanctum", { "lowlat", "lm_in", "lm_look", "slot1", "slot2", "slot3", "slot4", "slot5", "slot6", "slot7", "slot8" } } };
    static const std::map<juce::String, juce::StringArray> still { { "Forsaken", { "way", "look", "through" } }, { "Reaver", { "mode" } } };
    if (const auto d = delays.find (plugin); d != delays.end() && d->second.contains (id)) return Kept::delay;
    if (const auto d = still.find (plugin); d != still.end() && d->second.contains (id)) return Kept::still;
    return Kept::no;
}

std::vector<uint64_t> PuppeteerProcessor::homesFor (const Thread& t) const
{
    std::vector<uint64_t> same, other;
    const auto k = known.find (t.target);
    for (auto& l : live)
    {
        if (l.id == t.target) continue;
        bool has = false;
        for (auto& p : l.params) has = has || p.first == t.param;
        if (! has) continue;
        (k != known.end() && k->second.plugin == l.plugin ? same : other).push_back (l.id);
    }
    // another plugin's control of the same id is only a guess: offered when nothing tells what the lost one was
    if (k == known.end()) same.insert (same.end(), other.begin(), other.end());
    return same;
}

void PuppeteerProcessor::repoint (uint64_t from, uint64_t to)
{
    const auto* l = findLinked (to);
    if (l == nullptr || from == to) return;
    int room = kRoutes - threadsInto (to);
    for (auto& t : routes)
    {
        if (t.target != from || room <= 0) continue;
        bool has = false, twice = false;
        for (auto& p : l->params) has = has || p.first == t.param;
        for (auto& o : routes) twice = twice || (o.target == to && o.src == t.src && o.param == t.param);
        if (has && ! twice) { t.target = to; --room; }
    }
    fromState = false;
    learnNames();
    store();
    pushRoutes();
}

int PuppeteerProcessor::threadsInto (uint64_t target) const
{
    int n = 0;
    for (auto& t : routes) if (t.target == target) ++n;
    return n;
}

juce::String PuppeteerProcessor::fullReason (uint64_t target) const
{
    if ((int) routes.size() >= 256) return "This Puppeteer holds 256 connections: remove some first.";
    if (threadsInto (target) >= kRoutes) return "A plugin takes at most " + juce::String (kRoutes) + " connections from one Puppeteer: remove one first.";
    return {};
}

bool PuppeteerProcessor::addThread (int src, uint64_t target, const juce::String& param, float amount)
{
    for (auto& t : routes)
        if (t.src == src && t.target == target && t.param == param) { store(); return true; }   // already there
    // the bus holds kRoutes threads per plugin: a 25th would show in the list and do nothing
    if ((int) routes.size() >= 256 || threadsInto (target) >= kRoutes) return false;
    routes.push_back ({ src, target, param, juce::jlimit (-1.0f, 1.0f, amount), 0.0f });
    fromState = false;
    learnNames();
    store();
    pushRoutes();
    return true;
}

void PuppeteerProcessor::removeThread (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) routes.size())) return;
    routes.erase (routes.begin() + index);
    fromState = false;
    store();
    pushRoutes();
}

void PuppeteerProcessor::setAmount (int index, float amount)
{
    if (! juce::isPositiveAndBelow (index, (int) routes.size())) return;
    routes[(size_t) index].amount = juce::jlimit (-1.0f, 1.0f, amount);
    fromState = false;
    store();
    pushRoutes();
}

void PuppeteerProcessor::setPhase (int index, float phase)
{
    if (! juce::isPositiveAndBelow (index, (int) routes.size())) return;
    phase -= std::floor (phase);
    routes[(size_t) index].phase = phase;
    fromState = false;
    store();
    pushRoutes();
}

void PuppeteerProcessor::setEar (int k, uint64_t target, const juce::String& signal)
{
    if (! juce::isPositiveAndBelow (k, 4)) return;
    ears[(size_t) k] = { target, signal };
    earSent[(size_t) k] = -2;
    store();
    pushEars();
}

void PuppeteerProcessor::keepCopy()
{
    heldBy = 0; fromState = false;
    apvts.state.setProperty ("copyKept", 1, nullptr);   // the two are meant to move the same knobs: not asked again when the project opens
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
    pushRoutes();
}

void PuppeteerProcessor::clearCopy()
{
    heldBy = 0; fromState = false;
    routes.clear();
    store();
    pushRoutes();
}

void PuppeteerProcessor::startLearn (int src)
{
    note.clear();
    learnSrc = juce::jlimit (0, ppt::kNumSources - 1, src);
    if (auto* b = globalBus())
    {
        for (int t = 0; t < kTargets; ++t) learnCount[(size_t) t] = b->t[t].touchCount.load();
        if (pupSlot >= 0) b->pups[pupSlot].learning.store (1);
    }
}

void PuppeteerProcessor::cancelLearn()
{
    learnSrc = -1;
    if (auto* b = globalBus()) if (pupSlot >= 0) b->pups[pupSlot].learning.store (0);
}

//==============================================================================
// saved in the state tree: "threads" = src|target(hex)|param|amount|phase;...  "ears" = target(hex)|signal;...
void PuppeteerProcessor::store()
{
    juce::StringArray rows;
    for (auto& t : routes)
        rows.add (juce::String (t.src) + "|" + juce::String::toHexString ((juce::int64) t.target) + "|" + t.param + "|"
                  + juce::String (t.amount, 4) + "|" + juce::String (t.phase, 4));
    juce::StringArray er;
    for (auto& e : ears) er.add (juce::String::toHexString ((juce::int64) e.target) + "|" + e.signal);
    const auto th = rows.joinIntoString (";"), es = er.joinIntoString (";");
    storeNames();
    apvts.state.setProperty ("threads", th, nullptr);
    apvts.state.setProperty ("ears", es, nullptr);
    lastSaved = th + "#" + es;
    // the threads live in the state tree, not in parameters: tell the host the session has changed (it offers to save)
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
}

void PuppeteerProcessor::storeNames()
{
    // the names of what the connections move, for a day when it is not here ("threads" itself keeps the form older versions read)
    juce::StringArray kn;
    const auto plain = [] (const juce::String& s) { return s.removeCharacters ("|;=\n"); };
    for (auto& [id, k] : known)
    {
        juce::StringArray ps;
        for (auto& t : routes) if (t.target == id) if (const auto p = k.params.find (t.param); p != k.params.end()) ps.addIfNotAlreadyThere (p->first + "=" + plain (p->second));
        if (! ps.isEmpty()) kn.add (juce::String::toHexString ((juce::int64) id) + "|" + plain (k.plugin) + "|" + plain (k.track) + "|" + juce::String::toHexString ((int) k.colour.getARGB()) + "|" + ps.joinIntoString ("|"));
    }
    apvts.state.setProperty ("names", kn.joinIntoString (";"), nullptr);
}

void PuppeteerProcessor::restoreIfChanged()
{
    const auto th = apvts.state.getProperty ("threads").toString();
    const auto es = apvts.state.getProperty ("ears").toString();
    if (th + "#" + es == lastSaved) return;
    lastSaved = th + "#" + es;
    routes.clear();
    for (auto& row : juce::StringArray::fromTokens (th, ";", ""))
    {
        const auto f = juce::StringArray::fromTokens (row, "|", "");
        if (f.size() < 5) continue;
        Thread t;
        t.src = juce::jlimit (0, ppt::kNumSources - 1, f[0].getIntValue());
        t.target = (uint64_t) f[1].getHexValue64();
        t.param = f[2];
        t.amount = juce::jlimit (-1.0f, 1.0f, f[3].getFloatValue());
        t.phase = f[4].getFloatValue();
        routes.push_back (t);
    }
    const auto er = juce::StringArray::fromTokens (es, ";", "");
    for (int k = 0; k < 4; ++k)
    {
        ears[(size_t) k] = {};
        if (k < er.size())
        {
            const auto f = juce::StringArray::fromTokens (er[k], "|", "");
            if (f.size() >= 2) ears[(size_t) k] = { (uint64_t) f[0].getHexValue64(), f[1] };
        }
        earSent[(size_t) k] = -2;
    }
    known.clear();
    for (auto& row : juce::StringArray::fromTokens (apvts.state.getProperty ("names").toString(), ";", ""))
    {
        const auto f = juce::StringArray::fromTokens (row, "|", "");
        if (f.size() < 5) continue;
        Known k { f[1], f[2], juce::Colour ((juce::uint32) f[3].getHexValue32()), {} };
        for (int i = 4; i < f.size(); ++i) k.params[f[i].upToFirstOccurrenceOf ("=", false, false)] = f[i].fromFirstOccurrenceOf ("=", false, false);
        known[(uint64_t) f[0].getHexValue64()] = k;
    }
    fromState = ! routes.empty() && (int) apvts.state.getProperty ("copyKept", 0) == 0; pushed = false; heldBy = 0;
    cancelLearn();
    learnNames();   // of the plugins that are already here
}

// the plugins the connections point at, by name: kept up to date while they are here
void PuppeteerProcessor::learnNames()
{
    for (auto& t : routes)
        if (auto* l = findLinked (t.target))
        {
            auto& k = known[t.target];
            k.plugin = l->plugin; k.track = l->track; k.colour = l->colour;
            for (auto& p : l->params) if (p.first == t.param) k.params[t.param] = p.second;
        }
    // saved at once (a project from before 2.0 has no names); not over a state that has just been loaded and is not read yet
    if (apvts.state.getProperty ("threads").toString() + "#" + apvts.state.getProperty ("ears").toString() == lastSaved) storeNames();
}

// A linked plugin took on another id while it stayed where it is: a preset saved by the host in another instance carries that one's id. The connections go
// with the plugin, unless the other id has connections of its own here (then it is that one coming back).
void PuppeteerProcessor::followMoved (int slot, uint64_t was, uint64_t now, const juce::String& plugin)
{
    auto* b = globalBus();
    if (was == 0 || now == 0 || was == now || pupSlot < 0 || threadsInto (was) == 0 || threadsInto (now) > 0) return;
    if (b->t[slot].bank[pupSlot].owner.load() != pupId) return;              // the slot was given up and taken by another instance: its banks are clear
    if (const auto k = known.find (was); k != known.end() && k->second.plugin != plugin) return;
    if (findTarget (*b, was, nowUs()) >= 0) return;
    for (auto& t : routes) if (t.target == was) t.target = now;
    for (auto& e : ears) if (e.target == was) e.target = now;
    if (const auto k = known.find (was); k != known.end()) { known[now] = k->second; known.erase (was); }
    store();
}

// Is this Puppeteer a copy of another one that is running? Its connections, as they would be written, are already there under the other's name.
void PuppeteerProcessor::findCopy()
{
    auto* b = globalBus();
    const auto now = nowUs();
    if (heldBy != 0)
    {
        bool there = false;
        for (int p = 0; p < kPups; ++p) there = there || (pupLive (*b, p, now) && b->pups[p].id.load() == heldBy);
        if (! there) { heldBy = 0; fromState = false; }
        return;
    }
    if (! fromState) return;
    for (int p = 0; p < kPups; ++p)
    {
        if (p == pupSlot || ! pupLive (*b, p, now) || (pushed && pupSlot < p)) continue;   // (both started at once: the later slot gives way)
        const uint64_t other = b->pups[p].id.load();
        int same = 0; bool differs = false;
        for (auto& l : live)
        {
            Route mine[kRoutes], theirs[kRoutes]; int n = buildRoutes (l.slot, mine), m = 0; uint64_t owner = 0;
            auto& B = b->t[l.slot].bank[p];
            if (! seqRead (B.seq, [&] { owner = B.owner.load(); m = juce::jlimit (0, (int) kRoutes, (int) B.count); std::memcpy (theirs, B.r, sizeof theirs); })) { differs = true; break; }
            if (owner != other) m = 0;
            if (n != m) { differs = true; break; }
            for (int i = 0; i < n; ++i)
                differs = differs || mine[i].src != theirs[i].src || mine[i].param != theirs[i].param || std::abs (mine[i].amount - theirs[i].amount) > 1.0e-3f || std::abs (mine[i].phase - theirs[i].phase) > 1.0e-3f;
            same += n;
        }
        if (! differs && same > 0) { heldBy = other; cancelLearn(); return; }
    }
}

//==============================================================================
void PuppeteerProcessor::timerCallback()
{
    auto* b = globalBus();
    if (b == nullptr) return;
    restoreIfChanged();

    // our slot (taken again if this process slept and another took it)
    if (pupSlot < 0 || b->pups[pupSlot].id.load() != pupId || b->pups[pupSlot].state.load() != 2u)
    {
        pupSlot = claimPup (*b, pupId);
        for (auto& w : wrote) w = true;   // write every bank again
    }
    if (pupSlot != postedSlot && postEvent (ppt::evSlot, (float) pupSlot)) postedSlot = pupSlot;
    if (pupSlot < 0) return;
    b->pups[pupSlot].beat.store (nowUs());   // alive even while the host does not process audio

    refreshLive();

    // LINK: the first control you touch in a linked plugin
    if (learnSrc >= 0)
        for (auto& l : live)
        {
            const uint32_t c = b->t[l.slot].touchCount.load();
            if (c != learnCount[(size_t) l.slot])
            {
                learnCount[(size_t) l.slot] = c;
                const int p = b->t[l.slot].touchParam.load();
                if (juce::isPositiveAndBelow (p, (int) l.params.size()))
                {
                    const auto& q = l.params[(size_t) p];
                    if (const auto k = keptBy (l.plugin, q.first); k != Kept::no)   // it goes on waiting for another knob
                    {
                        note = k == Kept::delay ? l.plugin + "'s " + q.second + " changes its delay, so it is best left still. Move another knob."
                                                : l.plugin + "'s " + q.second + " only moves by hand. Move another knob.";
                        break;
                    }
                    const int src = learnSrc;
                    cancelLearn();
                    if (! addThread (src, l.id, q.first)) note = fullReason (l.id);
                    break;
                }
            }
        }

    findCopy();
    pushRoutes();
    pushEars();
}

void PuppeteerProcessor::refreshLive()
{
    auto* b = globalBus();
    // The list is rebuilt every tick (15 Hz) but an entry whose description has not changed is moved over as it is:
    // a plugin with 100+ controls is 200+ strings, and 60 of them would be allocated again every tick.
    std::vector<Linked> old (std::move (live));
    live.clear();
    bool anew = false;
    const int64_t now = nowUs();
    for (int t = 0; t < kTargets; ++t)
    {
        if (! targetLive (*b, t, now)) { seenId[(size_t) t] = 0; continue; }
        auto& info = (*infos)[(size_t) t];
        const uint32_t seq = b->t[t].descSeq.load();
        const uint64_t id = b->t[t].id.load();
        const uint64_t was = seenId[(size_t) t];
        const bool changed = seq != seenSeq[(size_t) t] || id != seenId[(size_t) t] || info.id != id;
        if (! changed)
        {
            bool reused = false;
            for (auto& o : old)
                if (o.slot == t && o.id == id && o.seq == seenSeq[(size_t) t]) { live.push_back (std::move (o)); reused = true; break; }
            if (reused) continue;
        }
        else
        {
            if (! readTarget (*b, t, info)) continue;
            seenSeq[(size_t) t] = seq;
            seenId[(size_t) t] = id;
            if (was != 0 && was != id) followMoved (t, was, id, juce::String::fromUTF8 (info.plugin));
        }
        Linked l;
        l.slot = t;
        l.id = info.id;
        l.seq = seenSeq[(size_t) t];
        l.plugin = juce::String::fromUTF8 (info.plugin);
        l.track = juce::String::fromUTF8 (info.track);
        l.colour = juce::Colour (info.trackColour);
        for (int i = 0; i < info.numParams; ++i)
        {
            l.params.push_back ({ juce::String::fromUTF8 (info.params[i].id), juce::String::fromUTF8 (info.params[i].name) });
            l.ranges.push_back ({ info.params[i].kind, info.params[i].numChoices, info.params[i].lo, info.params[i].hi });
            l.kept.push_back (keptBy (l.plugin, l.params.back().first) != Kept::no);
        }
        for (int s = 0; s < info.numSignals; ++s) l.signals.add (juce::String::fromUTF8 (info.signalName[s]));
        live.push_back (std::move (l));
        anew = true;
    }
    if (anew || live.size() != old.size())
    {
        // a number for the second of two that would read the same
        for (size_t i = 0; i < live.size(); ++i)
        {
            live[i].twin = 0;
            if (live[i].track.isNotEmpty()) continue;
            int n = 1;
            for (size_t j = 0; j < i; ++j) if (live[j].plugin == live[i].plugin && live[j].track.isEmpty()) ++n;
            live[i].twin = n;
        }
        learnNames();
    }
}

// the connections into the plugin at a slot, as the bus carries them
int PuppeteerProcessor::buildRoutes (int slot, Route* r) const
{
    const Linked* l = nullptr;
    int n = 0;
    for (auto& x : live) if (x.slot == slot) { l = &x; break; }
    if (l != nullptr)
        for (auto& th : routes)
        {
            if (th.target != l->id || n >= kRoutes) continue;
            for (int i = 0; i < (int) l->params.size(); ++i)
                if (l->params[(size_t) i].first == th.param)
                {
                    r[n++] = { (int16_t) th.src, (int16_t) i, th.amount, th.phase };
                    break;
                }
        }
    return n;
}

void PuppeteerProcessor::pushRoutes()
{
    auto* b = globalBus();
    if (b == nullptr || pupSlot < 0) return;
    for (int t = 0; t < kTargets; ++t)
    {
        Route r[kRoutes];
        const int n = heldBy != 0 ? 0 : buildRoutes (t, r);
        if (n > 0 || wrote[(size_t) t])
        {
            writeRoutes (*b, t, pupSlot, pupId, r, n);
            wrote[(size_t) t] = n > 0;
            pushed = pushed || n > 0;
        }
    }
}

void PuppeteerProcessor::pushEars()
{
    for (int k = 0; k < 4; ++k)
    {
        int slotNow = -1, sig = -1;
        if (auto* l = findLinked (ears[(size_t) k].target))
        {
            sig = l->signals.indexOf (ears[(size_t) k].signal);
            if (sig >= 0) slotNow = l->slot;
        }
        if (slotNow != earSent[(size_t) k] || sig != earSig[(size_t) k])
        {
            if (postEvent (ppt::evListen, (float) k, (float) slotNow, (float) juce::jmax (0, sig)))
            {
                earSent[(size_t) k] = slotNow;
                earSig[(size_t) k] = sig;
            }
        }
    }
}
