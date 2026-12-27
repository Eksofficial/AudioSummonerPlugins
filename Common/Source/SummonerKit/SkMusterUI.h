#pragma once

// The Muster's window (SkMuster.h, SkMusterHost.h) for a Rite (SkRite.h): a small button, and the panel it opens over the stage.
//   sk::muster::Door door;   door.open (proc, *this, panelBounds, strip);   door.setBounds (...)   // in the constructor and in resized()
// The panel has a row for every machine of the project: ticked in or not, its steps (click them), level, mute, solo and its reactions; one Play, A to D,
// the group, the whole set as one file, and five dials that move every ticked machine together.

#include "SkRite.h"
#include "SkMusterHost.h"
#include "SkStepsUI.h"

namespace sk { namespace muster
{
    class Panel : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        Panel (SkProcessorBase& p, Host& h, steps::Pattern& own, steps::Strip& s) : proc (p), host (h), pat (own), strip (s) { setOpaque (true); host.refreshNow(); startTimerHz (24); }
        ~Panel() override { stopTimer(); }
        std::function<void()> onClose;

        void paint (juce::Graphics& g) override
        {
            const auto& P = rite::pal(); g.fillAll (P.bg); g.setColour (P.line); g.drawRect (getLocalBounds(), 1); if (host.side.table() == nullptr) return;
            const auto rows = layout(); auto* b = host.side.table();
            g.setColour (P.ink); g.setFont (rite::cinzel (13.0f).withExtraKerningFactor (0.14f)); g.drawText ("MUSTER", 14, 10, 90, 20, juce::Justification::centredLeft, false);
            for (const auto& z : zones)
            {
                const bool over = z.what == hot.what && z.member == hot.member && z.index == hot.index; const auto r = z.r;
                auto box = [&] (const juce::String& t, bool lit, bool faint = false) { g.setColour (lit ? P.accent.withAlpha (0.28f) : over ? P.accent.withAlpha (0.12f) : P.panel.withAlpha (0.5f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (lit || over ? P.accent.withAlpha (0.85f) : P.line); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f); g.setColour (lit ? P.ink : faint ? P.dim.withAlpha (0.6f) : P.accent2.withAlpha (0.9f)); g.setFont (rite::cinzel (9.5f).withExtraKerningFactor (0.08f)); g.drawFittedText (t.toUpperCase(), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.8f); };
                auto bar = [&] (const juce::String& t, const juce::String& v, float u) { g.setColour (P.panel.withAlpha (0.5f)); g.fillRoundedRectangle (r, 3.0f); g.setColour (P.accent.withAlpha (over ? 0.4f : 0.26f)); g.fillRoundedRectangle (r.withWidth (juce::jmax (0.0f, r.getWidth() * juce::jlimit (0.0f, 1.0f, u))), 3.0f); g.setColour (over ? P.accent.withAlpha (0.85f) : P.line); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f); g.setFont (rite::cinzel (8.5f).withExtraKerningFactor (0.06f)); g.setColour (P.dim); g.drawText (t.toUpperCase(), r.reduced (5.0f, 0.0f), juce::Justification::centredLeft, false); g.setFont (rite::mono (8.5f)); g.setColour (P.ink); g.drawText (v, r.reduced (5.0f, 0.0f), juce::Justification::centredRight, false); };
                if (z.member < 0)
                {
                    switch (z.what)
                    {
                        case zPlay:  { box ({}, playing()); juce::Path t; const auto c = r.getCentre(); if (playing()) t.addRectangle (juce::Rectangle<float> (8, 8).withCentre (c)); else t.addTriangle (c.x - 4, c.y - 5, c.x - 4, c.y + 5, c.x + 5, c.y); g.setColour (P.ink); g.fillPath (t); break; }
                        case zSlot:  box (juce::String::charToString ((juce::juce_wchar) ('A' + z.index)), pat.slot.load() == z.index || (pat.next.load() == z.index && blink()), pat.slotEmpty (z.index)); break;
                        case zGroup: box (host.groupChoice() == 0 ? juce::String ("This project") : "Group " + juce::String (host.groupChoice()), false); break;
                        case zSave:  box ("Save set", false); break;
                        case zOpen:  box ("Open set", false); break;
                        case zClose: box ("X", false); break;
                        case zAll:   { static const char* const n[5] = { "Volume", "Drive", "Yard", "Width", "Swing" }; const float d = drag.what == zAll && drag.index == z.index ? moved : 0.0f; bar (n[z.index], d == 0.0f ? juce::String() : (d > 0 ? "+" : "") + juce::String (juce::roundToInt (d * 100.0f)), 0.0f);
                                       const float mid = r.getCentreX(), to = mid + d * 0.5f * r.getWidth(); g.setColour (P.accent.withAlpha (0.4f)); g.fillRect (juce::jmin (mid, to), r.getY() + 1.0f, std::abs (to - mid), r.getHeight() - 2.0f); g.setColour (P.accent2.withAlpha (0.8f)); g.fillRect (to - 0.75f, r.getBottom() - 6.0f, 1.5f, 5.0f); break; }
                        case zWhat:  { static const char* const n[4] = { "Patterns", "Pitch", "Sounds", "Feel" }; box (n[z.index], (host.rollWhat & (1 << z.index)) != 0); break; }
                        case zFar:   { static const char* const n[3] = { "Nudge", "Vary", "All new" }; box (n[juce::jlimit (0, 2, host.rollStrength)], false); break; }
                        case zRoll:
                        {
                            box ({}, false); const auto d = juce::Rectangle<float> (11.0f, 11.0f).withCentre ({ r.getX() + 13.0f, r.getCentreY() }); g.setColour (P.accent2); g.drawRoundedRectangle (d, 2.5f, 1.2f);
                            for (int q = -1; q <= 1; ++q) g.fillEllipse (juce::Rectangle<float> (2.2f, 2.2f).withCentre (d.getCentre().translated (2.8f * (float) q, 2.8f * (float) q)));
                            g.setColour (P.ink); g.setFont (rite::cinzel (10.0f).withExtraKerningFactor (0.1f)); g.drawText ("Roll", r.withTrimmedLeft (18.0f), juce::Justification::centred, false); break;
                        }
                        case zUndo:  box ("Undo", false); break;
                        case zSongs: box ("Songs", false); break;
                        case zLine:  box ("Order", lineBars() > 0); break;
                        case zPart:  { auto* q = host.side.line(); box (juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 3, q->section[z.index].load()))), z.index == playingPart(), lineBars() == 0); break; }
                        case zMore:  box ("+", false); break;
                        case zBars:  box (juce::String (juce::jmax (1, lineBars())) + (lineBars() > 1 ? " bars" : " bar"), false, lineBars() == 0); break;
                        default: break;
                    }
                    continue;
                }
                const auto& m = b->member[z.member]; const bool in = m.in.load() != 0; const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (view()); if (! in) g.setOpacity (0.5f);
                switch (z.what)
                {
                    case zIn:    { box ({}, in); if (in) { juce::Path t; t.startNewSubPath (r.getX() + 3.5f, r.getCentreY()); t.lineTo (r.getX() + 6.0f, r.getBottom() - 4.0f); t.lineTo (r.getRight() - 3.0f, r.getY() + 4.0f); g.setColour (P.accent2); g.strokePath (t, juce::PathStrokeType (1.6f)); } break; }
                    case zMute:  box ("M", m.mute.load() != 0); break;
                    case zSolo:  box ("S", m.solo.load() != 0); break;
                    case zLevel: bar ("Level", juce::String (juce::roundToInt (m.value[sVolume].load() * 100.0f)), m.value[sVolume].load()); break;
                    case zLong:  box (juce::String (page (m).length.load()) + " x " + steps::rateName (page (m).rate.load()), false); break;
                    case zDuck:  bar ("Ducks under the kick", juce::String (m.duck.load()) + " %", (float) m.duck.load() * 0.01f); break;
                    case zBack:  bar ("Comes back in", juce::String (m.duckMs.load()) + " ms", (float) m.duckMs.load() * 0.001f); break;
                    case zShake: bar ("Shaken by the kick", juce::String (m.shake.load()) + " %", (float) m.shake.load() * 0.01f); break;
                    case zRoof:  box ("The roof stops it", m.roof.load() != 0); break;
                    case zLock:
                    {
                        const bool shut = m.lock.load() != 0; box ({}, shut); const auto c = r.getCentre(); g.setColour (shut ? P.ink : P.dim);
                        juce::Path arc; arc.addCentredArc (c.x + (shut ? 0.0f : 2.5f), c.y - 1.5f, 2.8f, 3.2f, 0.0f, -1.57f, 1.57f, true); g.strokePath (arc, juce::PathStrokeType (1.2f)); g.fillRoundedRectangle (c.x - 4.0f, c.y - 1.5f, 8.0f, 6.0f, 1.0f); break;
                    }
                    default: break;
                }
            }
            for (const auto& q : rows)
            {
                const auto& m = b->member[q.member]; const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (view()); const float a = m.in.load() ? 1.0f : 0.4f; const bool here = &m == host.side.self();
                const auto tint = colourOf (m.kind.load()); g.setColour (tint.interpolatedWith (P.ink, here ? 0.1f : 0.45f).withMultipliedAlpha (a)); g.setFont (rite::cinzel (11.0f).withExtraKerningFactor (0.1f)); g.drawText (juce::String::fromUTF8 (Side::text (m, m.name, sizeof m.name).c_str()).toUpperCase(), q.r.withHeight (18.0f).withTrimmedLeft (22.0f), juce::Justification::centredLeft, false);
                g.setColour (P.dim.withMultipliedAlpha (a)); g.setFont (rite::mono (8.5f)); const auto track = juce::String::fromUTF8 (Side::text (m, m.track, sizeof m.track).c_str()); g.drawText (here && track.isEmpty() ? juce::String ("this window") : track, juce::Rectangle<float> (q.r.getX() + 112.0f, q.r.getY(), 116.0f, 18.0f), juce::Justification::centredLeft, true);
                const auto& p = page (m); const int len = juce::jlimit (1, steps::kMax, p.length.load()), now = m.step.load();
                for (int l = 0; l < q.lanes; ++l) for (int i = 0; i < steps::kMax; ++i)
                {
                    const int c = steps::Pattern::cell (l, i); const auto r = cellBox (q, l, i); const bool on = p.on[c].load() != 0, mark = p.mark[c].load() != 0, in = i < len;
                    g.setColour ((on ? tint.interpolatedWith (P.bg, 0.5f * (1.0f - (float) p.velocity[c].load() / 127.0f)) : (i / 4) % 2 ? P.line.interpolatedWith (juce::Colour (0xff8a3a55), 0.3f) : P.line).withMultipliedAlpha (a * (in ? 1.0f : 0.25f) * (on ? 0.45f + 0.0055f * (float) p.chance[c].load() : 1.0f))); g.fillRoundedRectangle (r, 1.5f);
                    if (mark) { g.setColour (P.accent2.withMultipliedAlpha (a)); g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (r.getCentre())); }
                    if (in && i == now) { g.setColour (P.accent2.withMultipliedAlpha (0.8f * a)); g.drawRoundedRectangle (r.expanded (0.5f), 1.5f, 1.0f); }
                }
                g.setColour (P.line.withAlpha (0.6f)); g.fillRect (q.r.getX(), q.r.getBottom() - 4.0f, q.r.getWidth(), 0.7f);
            }
            g.setColour (P.dim); g.setFont (rite::mono (9.0f)); g.drawText (said.isNotEmpty() ? said : rows.size() < 2 ? juce::String ("Load Deadfall, Caltrop, Springald, Testudo or Palisade on another track and it joins by itself") : juce::String ("These move every ticked machine together"), juce::Rectangle<float> (14.0f, (float) getHeight() - 54.0f, (float) getWidth() - 28.0f, 14.0f), juce::Justification::centredLeft, false);
        }

        void mouseMove (const juce::MouseEvent& e) override { const auto z = at (e.position); if (z.what != hot.what || z.member != hot.member || z.index != hot.index) { hot = z; setTooltip (tip (z)); repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { if (drag.what == zNone) { hot = {}; repaint(); } }
        void mouseDown (const juce::MouseEvent& e) override
        {
            auto* b = host.side.table(); if (b == nullptr) return; said.clear(); if (int m = -1, c = -1; stepAt (e.position, m, c)) { painting = page (b->member[m]).on[c].load() == 0 && ! e.mods.isPopupMenu(); drag = { zStep, m, c, {} }; Side::tell (b->member[m], oMark); Side::tell (b->member[m], oCell, c, painting ? 1.0f : 0.0f); return; }
            const auto z = at (e.position); auto* m = z.member >= 0 ? &b->member[z.member] : nullptr; drag = z; moved = 0.0f;
            auto flip = [] (std::atomic<int>& a) { a.store (a.load() ? 0 : 1); };
            switch (z.what)
            {
                case zAll:   if (z.index == sSwing) for (int i : host.members()) if (b->member[i].in.load()) Side::tell (b->member[i], oMark); break;
                case zPlay:  pat.play.store (! pat.play.load()); break;
                case zSlot:  strip.choose (z.index); break;
                case zGroup: groupMenu(); break;
                case zSave:  save(); break;
                case zOpen:  open(); break;
                case zClose: if (onClose) onClose(); return;
                case zIn:    flip (m->in); break;
                case zMute:  flip (m->mute); break;
                case zSolo:  flip (m->solo); break;
                case zRoof:  flip (m->roof); break;
                case zLock:  flip (m->lock); break;
                case zWhat:  host.rollWhat ^= 1 << z.index; break;
                case zFar:   host.rollStrength = (host.rollStrength + 1) % 3; break;
                case zRoll:  rollAll(); break;
                case zUndo:
                    if (int letters = 0, shape = 0; host.songLine (letters, shape)) if (auto* q = host.side.line()) unpackLine (*q, letters, shape);
                    host.forgetSong(); for (int i : host.members()) Side::tell (b->member[i], oBack); said = "Undone."; break;
                case zSongs: songMenu (z.r); break;
                case zLine:  if (auto* q = host.side.line()) { if (q->sections.load() == 0) { q->section[0].store (0); q->sections.store (1); } q->ordered.store (q->ordered.load() > 0 ? 0 : 1); } break;
                case zPart:
                    if (auto* q = host.side.line())
                    {
                        const int n = q->sections.load();
                        if (! e.mods.isPopupMenu()) q->section[z.index].store ((q->section[z.index].load() + 1) % steps::kSlots);
                        else { for (int i = z.index; i + 1 < n; ++i) q->section[i].store (q->section[i + 1].load()); q->sections.store (juce::jmax (0, n - 1)); if (n <= 1) q->ordered.store (0); }
                    }
                    break;
                case zMore:  if (auto* q = host.side.line()) if (const int n = q->sections.load(); n < kSections) { q->section[n].store (n > 0 ? q->section[n - 1].load() : 0); q->sections.store (n + 1); } break;
                case zBars:  if (auto* q = host.side.line()) if (const int n = q->ordered.load(); n > 0) q->ordered.store (n >= 4 ? 1 : n * 2); break;
                case zLong:  longMenu (z); break;
                case zLevel: case zDuck: case zShake: case zBack: slide (e); break;
                default: break;
            }
            repaint();
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            auto* b = host.side.table(); if (b == nullptr) return;
            if (drag.what == zStep) { if (int m = -1, c = -1; stepAt (e.position, m, c) && m == drag.member && c != drag.index) { drag.index = c; Side::tell (b->member[m], oCell, c, painting ? 1.0f : 0.0f); } }
            else if (drag.what == zAll)
            {
                const float want = juce::jlimit (-1.0f, 1.0f, (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 200.0f), by = want - moved; if (std::abs (by) < 0.01f) return;
                moved = want; for (int i : host.members()) if (b->member[i].in.load()) Side::tell (b->member[i], oMove, drag.index, by); repaint();
            }
            else slide (e);
        }
        void mouseUp (const juce::MouseEvent&) override { drag = {}; moved = 0.0f; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const auto z = at (e.position); if (z.member < 0) return; auto& m = host.side.table()->member[z.member]; if (z.what == zDuck) m.duck.store (0); if (z.what == zShake) m.shake.store (0); if (z.what == zBack) m.duckMs.store (180); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { scroll = juce::jlimit (0.0f, juce::jmax (0.0f, tall - (float) view().getHeight()), scroll - w.deltaY * 160.0f); repaint(); }

    private:
        enum What { zNone = 0, zPlay, zSlot, zGroup, zSave, zOpen, zClose, zAll, zIn, zMute, zSolo, zLevel, zLong, zDuck, zBack, zShake, zRoof, zStep, zLock, zWhat, zFar, zRoll, zUndo, zSongs, zLine, zPart, zMore, zBars };
        struct Zone { int what = zNone, member = -1, index = 0; juce::Rectangle<float> r; };
        struct Row { int member = 0, lanes = 1; juce::Rectangle<float> r; };
        juce::Rectangle<int> view() const { return { 1, 38, getWidth() - 2, getHeight() - 38 - kFoot }; }
        static constexpr int kFoot = 106;
        static const steps::Page& page (const Member& m) { return m.page[juce::jlimit (0, steps::kSlots - 1, m.slot.load())]; }
        juce::Rectangle<float> cellBox (const Row& q, int lane, int step) const { const float w = 324.0f / (float) steps::kMax; return { q.r.getX() + w * (float) step + (float) (step / 4) * 1.0f, q.r.getY() + 21.0f + 9.0f * (float) lane, w - 1.5f, 7.5f }; }
        // each machine in the colour of its own window
        static juce::Colour colourOf (int kind) { return juce::Colour (kind == kKick ? 0xff4fcab4u : kind == kHats ? 0xff6db8f2u : kind == kBolt ? 0xfff2788cu : kind == kRow ? 0xff9cc65au : 0xffeab04eu); }
        bool playing() const { return pat.now.load() >= 0 || pat.play.load(); }
        static bool blink() { return (juce::Time::getMillisecondCounter() / 250) % 2 == 0; }

        std::vector<Row> layout()
        {
            zones.clear(); std::vector<Row> rows; const float W = (float) getWidth(); auto add = [this] (int what, int member, int index, juce::Rectangle<float> r) { zones.push_back ({ what, member, index, r }); };
            add (zPlay, -1, 0, { 92, 10, 26, 20 }); for (int i = 0; i < steps::kSlots; ++i) add (zSlot, -1, i, { 126.0f + 21.0f * (float) i, 10, 19, 20 }); add (zGroup, -1, 0, { 222, 10, 96, 20 }); add (zSave, -1, 0, { 326, 10, 74, 20 }); add (zOpen, -1, 0, { 406, 10, 74, 20 }); add (zClose, -1, 0, { W - 36.0f, 10, 22, 20 });
            for (int i = 0; i < 5; ++i) { const float w = (W - 28.0f - 4.0f * 6.0f) / 5.0f; add (zAll, -1, i, { 14.0f + (w + 6.0f) * (float) i, (float) getHeight() - 34.0f, w, 22.0f }); }
            {
                {
                    const float ly = (float) getHeight() - 104.0f; add (zLine, -1, 0, { 14, ly, 54, 18 }); const int n = host.side.line() != nullptr ? juce::jlimit (0, kSections, host.side.line()->sections.load()) : 0;
                    for (int i = 0; i < n; ++i) add (zPart, -1, i, { 74.0f + 23.0f * (float) i, ly, 21, 18 });
                    if (n < kSections) add (zMore, -1, 0, { 74.0f + 23.0f * (float) n, ly, 21, 18 });
                    add (zBars, -1, 0, { 456, ly, 52, 18 });
                }
                const float ry = (float) getHeight() - 80.0f; for (int i = 0; i < 4; ++i) { static constexpr float x[4] = { 14, 84, 132, 188 }, wd[4] = { 66, 44, 52, 40 }; add (zWhat, -1, i, { x[i], ry, wd[i], 18 }); }
                add (zFar, -1, 0, { 232, ry, 60, 18 }); add (zRoll, -1, 0, { 296, ry, 62, 18 }); add (zUndo, -1, 0, { 362, ry, 46, 18 }); add (zSongs, -1, 0, { 412, ry, 54, 18 });
            }
            float y = (float) view().getY() + 4.0f - scroll; const float top = y; auto* b = host.side.table(); if (b == nullptr) return rows;
            for (int i : host.members())
            {
                const auto& m = b->member[i]; const int kind = m.kind.load(), lanes = juce::jlimit (1, steps::kLanes, m.lanes.load()); const int lines = kind == kKick ? 1 : kind == kHats || kind == kRow ? 4 : kind == kWall ? 2 : 3; const float h = 21.0f + juce::jmax (9.0f * (float) lanes, 16.0f * (float) lines) + 9.0f;
                const Row q { i, lanes, { 14.0f, y, W - 28.0f, h } }; rows.push_back (q); const float x = q.r.getX(), R = q.r.getRight();
                add (zIn, i, 0, { x, y + 1.5f, 15, 15 }); add (zLock, i, 0, { R - 179.0f, y + 1.0f, 18, 16 }); add (zLong, i, 0, { x + 236.0f, y + 1.0f, 76, 16 }); add (zMute, i, 0, { R - 158.0f, y + 1.0f, 18, 16 }); add (zSolo, i, 0, { R - 137.0f, y + 1.0f, 18, 16 }); add (zLevel, i, 0, { R - 114.0f, y + 1.0f, 114, 16 });
                float yy = y + 21.0f; auto line = [&] (int what) { add (what, i, 0, { R - 158.0f, yy, 158, 14 }); yy += 16.0f; };
                if (kind != kKick) { line (zDuck); line (zBack); } if (kind == kHats || kind == kRow) line (zShake); if (kind != kWall) line (zRoof);
                y += h;
            }
            tall = y - top + 4.0f; return rows;
        }
        Zone at (juce::Point<float> p) { layout(); for (const auto& z : zones) if (z.r.contains (p) && (z.member < 0 || view().toFloat().contains (p))) return z; return {}; }
        bool stepAt (juce::Point<float> p, int& member, int& c) { if (! view().toFloat().contains (p)) return false; for (const auto& q : layout()) if (q.r.contains (p)) for (int l = 0; l < q.lanes; ++l) for (int i = 0; i < page (host.side.table()->member[q.member]).length.load(); ++i) if (cellBox (q, l, i).expanded (0.75f).contains (p)) { member = q.member; c = steps::Pattern::cell (l, i); return true; } return false; }
        int lineBars() const { auto* q = host.side.line(); return q == nullptr ? 0 : q->ordered.load(); }
        int playingPart() const
        {
            auto* q = host.side.line(); auto* m = host.side.self(); if (q == nullptr || m == nullptr || lineBars() == 0 || q->sections.load() <= 0 || m->runs.load() == 0) return -1;
            return (int) ((std::int64_t) (juce::jmax (0.0, m->pos.load()) / (steps::kBar * lineBars())) % q->sections.load());
        }
        void songMenu (juce::Rectangle<float> r)
        {
            juce::PopupMenu m;
            for (int i = 0; i < songs::kSongs; ++i) { if (i == songs::kMedieval) m.addSectionHeader ("Medieval"); m.addItem (i + 1, juce::String (songs::song (i).name) + "  (" + juce::String (songs::song (i).bpm) + " BPM)"); }
            menu (m, r, [this] (int k) { loadSong (k - 1); }); drag = {};
        }
        void loadSong (int which)
        {
            auto* b = host.side.table(); if (b == nullptr) return; const auto& s = songs::song (which);
            int letters = 0, shape = -1; if (auto* q = host.side.line()) packLine (*q, letters, shape); host.setLine ("1:" + juce::String (s.order));
            bool open[kRow + 1] {}; for (int i : host.members()) { open[juce::jlimit (0, (int) kRow, b->member[i].kind.load())] = true; if (shape >= 0) Side::tell (b->member[i], oWas, letters, (float) shape); Side::tell (b->member[i], oSong, which); }
            static constexpr const char* names[5] = { "Deadfall", "Caltrop", "Springald", "Testudo", "Palisade" };
            juce::StringArray missing; for (int k = 0; k < 5; ++k) if (! open[k + 1]) missing.add (names[k]);
            said = juce::String (s.name) + ": " + juce::String (s.bpm) + " BPM" + (missing.isEmpty() ? ". Set your project to that tempo." : ". Not open: " + missing.joinIntoString (", "));
        }
        // one seed for all: the same key, scale, rhythm and length everywhere
        void rollAll()
        {
            auto* b = host.side.table(); if (host.rollWhat == 0) { said = "Tick what to roll."; return; }
            const auto seed = Host::newSeed(); const auto band = roll::band (seed);
            for (int i : host.members()) Side::tell (b->member[i], oRoll, (int) seed, (float) (host.rollWhat + 16 * host.rollStrength));
            static constexpr const char* key[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
            said = juce::String ("Rolled: ") + key[band.key] + " " + roll::modeName (band.mode) + ", " + roll::styleName (band.style);
        }
        void slide (const juce::MouseEvent& e)
        {
            if (drag.member < 0) return;
            auto& m = host.side.table()->member[drag.member]; const float u = juce::jlimit (0.0f, 1.0f, (e.position.x - drag.r.getX()) / drag.r.getWidth());
            if (drag.what == zLevel) Side::tell (m, oSet, sVolume, u); else if (drag.what == zDuck) m.duck.store (juce::roundToInt (u * 100.0f)); else if (drag.what == zShake) m.shake.store (juce::roundToInt (u * 100.0f)); else if (drag.what == zBack) m.duckMs.store (juce::jmax (20, juce::roundToInt (u * 100.0f) * 10)); else return;
            repaint();
        }
        juce::String tip (const Zone& z) const
        {
            switch (z.what)
            {
                case zPlay:  return "Starts and stops every ticked machine together, on step 1. When your project plays, they follow it.";
                case zSlot:  return "Four patterns: every ticked machine changes over at the same bar.";
                case zGroup: return "Which machines belong together: those in this project, or a numbered group. Choose the same number in each if your host runs plugins apart, or if two open projects should not meet.";
                case zSave:  return "One file for the whole set: every ticked machine with its sound, its patterns and its place here.";
                case zOpen:  return "Gives the ticked machines the sounds and patterns of a saved set. A machine that is not loaded is left out.";
                case zAll:   return "Drag: moves this in every ticked machine, from where each one is.";
                case zIn:    return "Ticked: it starts, stops, changes patterns and reacts with the others.";
                case zMute:  return "Mute."; case zSolo: return "Solo: the others here are silent.";
                case zLong:  return "How many steps, and how long a step is.";
                case zDuck:  return "How far it steps back at every kick of Deadfall.";
                case zBack:  return "How long it takes to come back.";
                case zShake: return "How hard each kick shakes it: the loose things on Caltrop's drum, the stakes and stones of Palisade.";
                case zLock:  return "Locked: the dice in the Muster leave this machine as it is.";
                case zWhat:  { static const char* const n[4] = { "Patterns: the steps, accents, chance and repeats of the pattern in use.", "Pitch: notes, key, scale and tuning.", "Sounds: what is struck and the sound controls.", "Feel: swing, strengths and random amounts." }; return n[z.index]; }
                case zFar:   return "How far to go. Nudge changes a little, Vary about half, All new starts over.";
                case zRoll:  return "Rolls every ticked, unlocked machine together: one key, scale and rhythm. Volume is never touched.";
                case zUndo:  return "Puts back what every machine was before the last roll.";
                case zSongs: return "Twenty-four whole songs, eight of them medieval: sounds, four patterns and an order for every machine that is open. Undo takes one back.";
                case zLine:  return "On: the machines change pattern by themselves, in this order, while they play.";
                case zPart:  return "One section of the song. Click for the next letter, right-click to remove it.";
                case zMore:  return "Adds a section.";
                case zBars:  return "How long each section is.";
                case zRoof:  return "When Testudo's roof falls, this stops too.";
                default: return {};
            }
        }
        template <class F> void menu (juce::PopupMenu& m, juce::Rectangle<float> r, F&& f) { m.setLookAndFeel (&getLookAndFeel()); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (r.toNearestInt())), [safe = juce::Component::SafePointer<Panel> (this), f] (int r2) { if (r2 > 0 && safe != nullptr) { f (r2); safe->repaint(); } }); }
        void groupMenu() { juce::PopupMenu m; m.addItem (1, "This project", true, host.groupChoice() == 0); for (int i = 1; i <= 8; ++i) m.addItem (i + 1, "Group " + juce::String (i), true, host.groupChoice() == i); auto* h = &host; menu (m, drag.r, [h] (int r) { h->setGroupChoice (r - 1); }); drag = {}; }
        void longMenu (const Zone& z)
        {
            juce::PopupMenu m; auto* q = &host.side.table()->member[z.member]; static constexpr int n[] = { 4, 6, 8, 12, 16, 20, 24, 28, 32 }; for (int i : n) m.addItem (i, juce::String (i) + " steps", true, page (*q).length.load() == i); m.addSeparator(); for (int i = 0; i < steps::kRates; ++i) m.addItem (100 + i, steps::rateName (i), true, page (*q).rate.load() == i);
            menu (m, z.r, [q] (int r) { Side::tell (*q, oMark); if (r >= 100) Side::tell (*q, oRate, r - 100); else Side::tell (*q, oLength, r); }); drag = {};
        }
        static juce::File folder() { auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Audio Summoner").getChildFile ("Muster sets"); f.createDirectory(); return f; }
        void save()
        {
            drag = {}; chooser = std::make_unique<juce::FileChooser> ("Save the set", folder().getChildFile ("Set.muster"), "*.muster"); chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting, [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& c)
            { if (safe == nullptr || c.getResult() == juce::File()) return; safe->host.saveSet (c.getResult().withFileExtension ("muster"), [safe] (juce::String s) { if (safe != nullptr) { safe->said = s; safe->repaint(); } }); });
        }
        void open()
        {
            drag = {}; chooser = std::make_unique<juce::FileChooser> ("Open a set", folder(), "*.muster"); chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe = juce::Component::SafePointer<Panel> (this)] (const juce::FileChooser& c)
            { if (safe == nullptr || c.getResult() == juce::File()) return; safe->said = safe->host.loadSet (c.getResult()); safe->repaint(); });
        }
        void timerCallback() override { repaint(); }

        SkProcessorBase& proc; Host& host; steps::Pattern& pat; steps::Strip& strip; std::vector<Zone> zones; Zone hot, drag; float scroll = 0.0f, tall = 0.0f, moved = 0.0f; bool painting = true; juce::String said; std::unique_ptr<juce::FileChooser> chooser;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Panel)
    };

    // the small button; it says how many machines are at the table
    class Door : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        void open (SkProcessorBase& p, juce::Component& window, juce::Rectangle<int> panelArea, steps::Pattern& pattern, steps::Strip& s)
        {
            host = p.muster(); if (host == nullptr) return;
            proc = &p; area = panelArea; pat = &pattern; strip = &s; window.addAndMakeVisible (*this); setTooltip ("Every machine of the project in one place: play them together, their steps, levels and how they react to each other.");
            s.onSlot = [this] (int k) { if (! host->side.changeAll (k)) pat->want (k); }; startTimerHz (4);
            s.dice = [this] (bool menu, juce::Rectangle<int> at) { rollHere (menu, at); };
        }
        ~Door() override { stopTimer(); }
        void toggle()
        {
            if (panel != nullptr) { panel.reset(); repaint(); return; }
            if (host == nullptr || getParentComponent() == nullptr) return;
            panel = std::make_unique<Panel> (*proc, *host, *pat, *strip); getParentComponent()->addAndMakeVisible (*panel); panel->setBounds (area); panel->toFront (false);
            panel->onClose = [safe = juce::Component::SafePointer<Door> (this)] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr && safe->panel != nullptr) safe->toggle(); }); }; repaint();
        }
        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            sk::gm::tab (g, getLocalBounds().toFloat().reduced (1.0f), "Muster" + (many > 1 ? " " + juce::String (many) : juce::String()), panel != nullptr, isMouseOver());
            return;
           #endif
            const auto& P = rite::pal(); const auto r = getLocalBounds().toFloat().reduced (1.0f); const bool lit = panel != nullptr, over = isMouseOver(); g.setColour (lit ? P.accent.withAlpha (0.28f) : over ? P.accent.withAlpha (0.12f) : P.bg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 4.0f); g.setColour (lit || over ? P.accent : P.line); g.drawRoundedRectangle (r, 4.0f, 1.2f);
            g.setColour (lit || over ? P.ink : P.accent2.withAlpha (0.85f)); g.setFont (rite::cinzel (10.0f).withExtraKerningFactor (0.1f)); g.drawText ("MUSTER" + (many > 1 ? " " + juce::String (many) : juce::String()), r, juce::Justification::centred, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) toggle(); }
        void resized() override {}
    private:
        void rollNow() { proc->rollOwn ({ host->rollWhat, host->rollStrength, Host::newSeed() }); }
        void rollHere (bool menu, juce::Rectangle<int> at)
        {
            if (! menu) { rollNow(); return; }
            juce::PopupMenu m; m.addItem (1, "Roll"); m.addItem (2, "Undo", proc->rollCanUndo()); m.addSeparator();
            static const char* const what[4] = { "Patterns", "Pitch", "Sounds", "Feel" }; static const char* const far[3] = { "Nudge", "Vary", "All new" };
            for (int i = 0; i < 4; ++i) m.addItem (10 + i, what[i], true, (host->rollWhat & (1 << i)) != 0);
            m.addSeparator(); for (int i = 0; i < 3; ++i) m.addItem (20 + i, far[i], true, host->rollStrength == i);
            m.setLookAndFeel (&strip->getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (strip).withTargetScreenArea (at), [safe = juce::Component::SafePointer<Door> (this)] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                if (r == 1) safe->rollNow(); else if (r == 2) safe->proc->rollUndo(); else if (r >= 20) safe->host->rollStrength = r - 20; else safe->host->rollWhat ^= 1 << (r - 10);
            });
        }
        void timerCallback() override { if (const int n = (int) host->members().size(); n != many) { many = n; repaint(); } }
        Host* host = nullptr; SkProcessorBase* proc = nullptr; steps::Pattern* pat = nullptr; steps::Strip* strip = nullptr; juce::Rectangle<int> area; std::unique_ptr<Panel> panel; int many = 1;
    };
}}
