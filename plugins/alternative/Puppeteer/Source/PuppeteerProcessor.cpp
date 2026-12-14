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
    return t.param;
}

juce::String PuppeteerProcessor::threadPlace (const Thread& t) const
{
    if (auto* l = findLinked (t.target)) return l->title();
    return "not loaded";
}

int PuppeteerProcessor::threadsInto (uint64_t target) const
{
    int n = 0;
    for (auto& t : routes) if (t.target == target) ++n;
    return n;
}

juce::String PuppeteerProcessor::fullReason (uint64_t target) const
{
    if ((int) routes.size() >= 256) return "This Puppeteer holds 256 threads: remove some first.";
    if (threadsInto (target) >= kRoutes) return "A plugin takes at most " + juce::String (kRoutes) + " threads from one Puppeteer: remove one first.";
    return {};
}

bool PuppeteerProcessor::addThread (int src, uint64_t target, const juce::String& param, float amount)
{
    for (auto& t : routes)
        if (t.src == src && t.target == target && t.param == param) { store(); return true; }   // already there
    // the bus holds kRoutes threads per plugin: a 25th would show in the list and do nothing
    if ((int) routes.size() >= 256 || threadsInto (target) >= kRoutes) return false;
    routes.push_back ({ src, target, param, juce::jlimit (-1.0f, 1.0f, amount), 0.0f });
    store();
    pushRoutes();
    return true;
}

void PuppeteerProcessor::removeThread (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) routes.size())) return;
    routes.erase (routes.begin() + index);
    store();
    pushRoutes();
}

void PuppeteerProcessor::setAmount (int index, float amount)
{
    if (! juce::isPositiveAndBelow (index, (int) routes.size())) return;
    routes[(size_t) index].amount = juce::jlimit (-1.0f, 1.0f, amount);
    store();
    pushRoutes();
}

void PuppeteerProcessor::setPhase (int index, float phase)
{
    if (! juce::isPositiveAndBelow (index, (int) routes.size())) return;
    phase -= std::floor (phase);
    routes[(size_t) index].phase = phase;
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

void PuppeteerProcessor::startLearn (int src)
{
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
    apvts.state.setProperty ("threads", th, nullptr);
    apvts.state.setProperty ("ears", es, nullptr);
    lastSaved = th + "#" + es;
    // the threads live in the state tree, not in parameters: tell the host the session has changed (it offers to save)
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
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
    cancelLearn();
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
                    const int src = learnSrc;
                    cancelLearn();
                    addThread (src, l.id, l.params[(size_t) p].first);
                    break;
                }
            }
        }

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
    const int64_t now = nowUs();
    for (int t = 0; t < kTargets; ++t)
    {
        if (! targetLive (*b, t, now)) { seenId[(size_t) t] = 0; continue; }
        auto& info = (*infos)[(size_t) t];
        const uint32_t seq = b->t[t].descSeq.load();
        const uint64_t id = b->t[t].id.load();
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
        }
        for (int s = 0; s < info.numSignals; ++s) l.signals.add (juce::String::fromUTF8 (info.signalName[s]));
        live.push_back (std::move (l));
    }
}

void PuppeteerProcessor::pushRoutes()
{
    auto* b = globalBus();
    if (b == nullptr || pupSlot < 0) return;
    for (int t = 0; t < kTargets; ++t)
    {
        Route r[kRoutes];
        int n = 0;
        const Linked* l = nullptr;
        for (auto& x : live) if (x.slot == t) { l = &x; break; }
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
        if (n > 0 || wrote[(size_t) t])
        {
            writeRoutes (*b, t, pupSlot, pupId, r, n);
            wrote[(size_t) t] = n > 0;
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
