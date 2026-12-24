// Conclave FX: the track's input on SPIRITS, in the panel where a layer would be. Input: how it is heard; Trigger: how it strikes notes; Record: how it becomes the sound of a layer.
#include "ConclaveLook.h"
#if CONCLAVE_FX

namespace cnc::ui
{
    std::vector<Panel::Tab> inputTabs (Host& h) { const Col k = slotPage (kInput); return { { "Input", k }, { "Trigger", k, 0, [&h] { return h.on (pInTrig); } }, { "Record", k, 0, [&h] { return h.p.takeSeconds() >= 0; } } }; }

    static void dials (Panel& p, std::vector<std::pair<int, Str>> d) { const float w = 600.0f / (float) d.size(); for (size_t i = 0; i < d.size(); ++i) p.dial (d[i].first, w * ((float) i + 0.5f), 257, 22, d[i].second, slotPage (kInput)); }
    void inputPanel (Panel& p, int tab)
    {
        Host& h = p.h; const Col k = slotPage (kInput), m = col (T().muted); const R big (8, 61, 584, 160);
        p.lamp (17, 45, [&h] { return ! h.on (pInMute); }, [&h] (bool o) { h.change (pInMute, o ? 0.0f : 1.0f); }, k).tip = "On: the track is heard. Off, it still drives its ties."; auto& nm = p.note (R (34, 35, 44, 21), "Input", col (T().text)); nm.f = fell (15);
        if (tab == 0)
        {
            p.note (R (82, 35, 300, 21), "the track's own sound, a ninth layer", m, 11.5f);
            p.display (big, [&h] (G& g, R r) { juce::Path w; const auto b = r.reduced (8, 16); if (h.sounding) { float pk = 0.02f; for (float x : h.v.inputWave) pk = juce::jmax (pk, std::abs (x)); curvePath (w, h.v.inputWave.data(), 96, b, -pk, pk); g.setColour (slotCol (kInput)); g.strokePath (w, juce::PathStrokeType (1.6f)); } else { g.setColour (slotCol (kInput, 0.4f)); g.fillRect (R (b.getX(), b.getCentreY(), b.getWidth(), 1)); }
                const float db = h.sounding ? juce::Decibels::gainToDecibels (h.v.inputLevel, -80.0f) : -80.0f; text (g, db <= -79 ? Str ("silent") : Str (juce::roundToInt (db)) + " dB", r.reduced (8, 5), plex (11), col (kDark.muted), Just::topRight); });
            dials (p, { { pInLevel, "Level" }, { pInPan, "Pan" }, { pInFilter, "To filters" }, { inputS (iAzimuth), "Angle" }, { inputS (iDistance), "Distance" }, { inputS (iWidth), "Width" }, { pInMix, "Mix" } }); return;
        }
        if (tab == 1)
        {
            p.toggle (R (86, 35, 104, 21), "Strike notes", pInTrig).tip = "Each hit on the track plays a note on every layer that takes notes."; p.seg (R (200, 35, 190, 21), { "Set note", "Pitch heard" }, [&h] { return h.on (inputS (iPitch)) ? 1 : 0; }, [&h] (int v) { h.change (inputS (iPitch), (float) v); }).tip = "Pitch heard needs 16 to 45 ms to be sure of the note.";
            struct Past { std::array<float, 292> v {}; int at = 0; }; auto past = std::make_shared<Past>();
            auto& d = p.display (big, [&h, past] (G& g, R r)
            {
                past->v[(size_t) past->at] = h.sounding ? h.v.inputRaw : 0; past->at = (past->at + 1) % 292; const auto b = r.reduced (6, 8); auto y = [b] (float db) { return b.getY() + b.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 60); }; g.setColour (slotCol (kInput, h.on (pInTrig) ? 0.9f : 0.45f));
                for (int i = 0; i < 292; ++i) { const float t = y (juce::Decibels::gainToDecibels (past->v[(size_t) ((past->at + i) % 292)], -60.0f)); g.fillRect (R (b.getX() + b.getWidth() * (float) i / 292, t, b.getWidth() / 292 * 0.8f, b.getBottom() - t)); }
                const float t = y (h.get (pInThresh)); g.setColour (col (kDark.accent)); g.fillRect (R (b.getX(), t - 0.7f, b.getWidth(), 1.4f)); text (g, "Threshold", R (b.getX() + 2, t > b.getY() + 18 ? t - 16 : t + 2, 80, 14), plex (11), col (kDark.accent));
            });
            d.mouse = [&h] (const juce::MouseEvent& e, int w) { if (w == 0) { if (e.mods.isPopupMenu()) return; h.p.begin (pInThresh); } if (w < 2) h.p.setValue (pInThresh, juce::jlimit (-60.0f, 0.0f, -60 * (e.position.y - 8) / 144)); else h.p.end (pInThresh); };
            dials (p, { { pInThresh, "Threshold" }, { pInHold, "Hold" }, { inputS (iVel), "Velocity" }, { inputS (iNote), "Note" } });
            if (auto* n = dynamic_cast<Knob*> (p.kids.back().get())) { n->fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; n->tip = "The note a hit plays, and what is played when no clear pitch is heard."; } return;
        }
        static int into = 0, engine = eRelic; into = juce::jlimit (0, kLayers - 1, into); static const int takes[4] = { eRelic, eDust, eWitness, eCodex };
        p.note (R (82, 35, 420, 21), "the last half minute of the track is always kept", m, 11.5f);
        p.display (big, [&h, pk = std::make_shared<std::array<float, 292>>(), n = 0] (G& g, R r) mutable
        {
            if (n++ % 4 == 0) h.p.copyTape (pk->data(), 292, ConclaveProcessor::kTapeSeconds); const auto b = r.reduced (6, 14); float top = 0.02f; for (float x : *pk) top = juce::jmax (top, x); g.setColour (slotCol (kInput, 0.85f));
            for (int i = 0; i < 292; ++i) { const float y = juce::jmax (0.6f, b.getHeight() * 0.5f * (*pk)[(size_t) i] / top); g.fillRect (R (b.getX() + b.getWidth() * (float) i / 292, b.getCentreY() - y, b.getWidth() / 292 * 0.8f, 2 * y)); }
            const double t = h.p.takeSeconds(); if (t >= 0) { const float x = b.getRight() - b.getWidth() * (float) juce::jmin (1.0, t / ConclaveProcessor::kTapeSeconds); g.setColour (col (kDark.mute, 0.18f)); g.fillRect (R (x, b.getY(), b.getRight() - x, b.getHeight())); g.setColour (col (kDark.mute)); g.fillRect (R (x, b.getY(), 1.4f, b.getHeight())); }
            text (g, "30 s ago", r.reduced (8, 3), plex (10.5f), col (kDark.muted), Just::bottomLeft); text (g, t >= 0 ? "recording, " + Str (t, 1) + " s" : Str ("now"), r.reduced (8, 3), plex (10.5f), col (t >= 0 ? kDark.mute : kDark.muted), Just::bottomRight);
        });
        auto ready = [&h] { if (h.engineOf (into) != engine) h.setEngine (into, engine); };
        p.note (R (12, 234, 90, 22), "Becomes", col (T().text), 12.5f, Just::centredLeft, 1); p.seg (R (104, 234, 290, 22), { "Relic", "Dust", "Witness", "Codex" }, [] { for (int i = 0; i < 4; ++i) if (takes[i] == engine) return i; return 0; }, [] (int v) { engine = takes[v]; }).tip = "The engine that plays the recording.";
        juce::StringArray ls; for (int l = 0; l < kLayers; ++l) ls.add ("on " + h.nodeName (l)); p.menu (R (402, 234, 190, 22), ls, [] { return into; }, [] (int v) { into = v; }).tip = "The layer it goes to. Another engine there gives way.";
        p.note (R (12, 266, 90, 24), "Keep the last", col (T().text), 12.5f, Just::centredLeft, 1); const double s[4] = { 1, 2, 5, 10 }; for (int i = 0; i < 4; ++i) { auto& b = p.button (R (104 + 73.0f * (float) i, 266, 70, 24), Str ((int) s[i]) + " s", [&h, ready, t = s[i]] { ready(); h.p.keepLast (t, into); h.remake(); }); b.enabled = [&h, t = s[i]] { return h.p.tapeSeconds() >= juce::jmin (0.5, t); }; }
        auto& rec = p.button (R (402, 266, 190, 24), "", [&h, ready] { if (h.p.takeSeconds() < 0) { h.p.startTake(); h.status = "Recording the track. Click again to stop."; } else { ready(); h.p.endTake (into); } h.remake(); }); rec.setTitle ("Record a take"); rec.on = [&h] { return h.p.takeSeconds() >= 0; }; rec.fill = col (T().mute);
        rec.icon = [&h] (G& g, R r, Col c) { const bool on = h.p.takeSeconds() >= 0; if (! on) { g.setColour (col (T().mute)); g.fillEllipse (R (8, 8).withCentre ({ r.getCentreX() - 48, r.getCentreY() })); } text (g, on ? "Stop, and use it" : "Record a take", r.withTrimmedLeft (on ? 0.0f : 12.0f), plex (12.5f, 1), c, Just::centred); };
    }
}
#endif
