// Conclave FX: the track's input on SPIRITS, in the panel where a layer would be. Input: how it is heard; Trigger: how it strikes notes; Record: how it becomes the sound of a layer.
#include "ConclaveLook.h"
#if CONCLAVE_FX

namespace cnc::ui
{
    std::vector<Panel::Tab> inputTabs (Host& h) { const Col k = slotPage (kInput); return { { "Input", k }, { "Trigger", k, 0, [&h] { return h.on (pInTrig); } }, { "Record", k, 0, [&h] { return h.p.takeSeconds() >= 0; } } }; }

    static void dials (Panel& p, std::vector<std::pair<int, Str>> d) { const float w = ((float) p.getWidth() - 24) / (float) d.size(); for (size_t i = 0; i < d.size(); ++i) p.dial (d[i].first, 12 + w * ((float) i + 0.5f), (float) p.getHeight() - 68, d.size() > 6 ? 19.0f : 21.0f, d[i].second, slotPage (kInput)); }
    void inputPanel (Panel& p, int tab)
    {
        Host& h = p.h; const Col k = slotPage (kInput), m = col (T().muted); const float H = (float) p.getHeight(), W = (float) p.getWidth(); const R big (12, 80, W - 24, H - 80 - (tab == 2 ? 88.0f : 106.0f));
        p.lamp (19, 59, [&h] { return ! h.on (pInMute); }, [&h] (bool o) { h.change (pInMute, o ? 0.0f : 1.0f); }, k).tip = "On: the track is heard. Off, it still drives its ties."; auto& nm = p.note (R (36, 47, 48, 24), "Input", col (T().text)); nm.f = plex (15, 2);
        if (tab == 0)
        {
            p.note (R (86, 47, 300, 24), "the track's own sound, a ninth layer", m, 11.5f);
            auto& d = lightBox (p.display (big, {}), {}, [] (G& g, R r) { g.setColour (col (kDark.line2)); g.fillRect (R (r.getX() + 10, r.getCentreY() + 9, r.getWidth() - 20, 0.8f)); }, [&h, t = Tint (slotCol (kInput))] (Light& L, R r)
            {
                if (! h.sounding) return; const auto b = r.withTrimmedTop (18).reduced (10, 16); float pk = 0.02f; for (float x : h.v.inputWave) pk = juce::jmax (pk, std::abs (x)); P2 c[96]; const int n = trace (c, h.v.inputWave.data(), 96, b, -pk, pk); glow (L, c, n, t, b.getCentreY(), 0.44f, 0.12f, 1.7f);
            });
            d.head = "What the track plays"; d.saysCol = slotCol (kInput); d.says = [&h] { const float db = h.sounding ? juce::Decibels::gainToDecibels (h.v.inputLevel, -80.0f) : -80.0f; return db <= -79 ? Str ("silent") : Str (juce::roundToInt (db)) + " dB"; };
            dials (p, { { pInLevel, "Level" }, { pInPan, "Pan" }, { pInFilter, "To filters" }, { inputS (iAzimuth), "Angle" }, { inputS (iDistance), "Distance" }, { inputS (iWidth), "Width" }, { pInMix, "Mix" } }); return;
        }
        if (tab == 1)
        {
            p.toggle (R (92, 47, 104, 24), "Strike notes", pInTrig).tip = "Each hit on the track plays a note on every layer that takes notes."; p.seg (R (204, 47, 190, 24), { "Set note", "Pitch heard" }, [&h] { return h.on (inputS (iPitch)) ? 1 : 0; }, [&h] (int v) { h.change (inputS (iPitch), (float) v); }).tip = "Pitch heard needs 16 to 45 ms to be sure of the note.";
            struct Past { std::array<float, 292> v {}; int at = 0; }; auto past = std::make_shared<Past>();
            static const auto inner = [] (R r) { return r.withTrimmedTop (22).reduced (8, 8); }; static const auto yOf = [] (R b, float db) { return b.getY() + b.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 60); };
            auto& d = lightBox (p.display (big, {}), {}, [] (G&, R) {}, [&h, past, t = Tint (slotCol (kInput)), line = Tint (col (kDark.trace))] (Light& L, R r)
            {
                past->v[(size_t) past->at] = h.sounding ? h.v.inputRaw : 0; past->at = (past->at + 1) % 292; const auto b = inner (r); const float hit = yOf (b, h.get (pInThresh)), dim = h.on (pInTrig) ? 1.0f : 0.45f, wide_ = b.getWidth() / 292;
                for (int i = 0; i < 292; ++i) { const float y = yOf (b, juce::Decibels::gainToDecibels (past->v[(size_t) ((past->at + i) % 292)], -60.0f)), x = b.getX() + wide_ * ((float) i + 0.5f); if (y > b.getBottom() - 0.5f) continue; const bool over = y < hit; L.streak (x, y, b.getBottom(), t.main, dim * (over ? 0.55f : 0.32f), dim * 0.06f, wide_ * 0.8f); if (over) L.streak (x, y, juce::jmin (hit, y + 3), t.hot, dim * 0.6f, dim * 0.2f, wide_ * 0.8f); }      // what strikes a note is brighter
                L.line ({ b.getX(), hit }, { b.getRight(), hit }, line.main, 0.5f, 0.5f, 1.3f);
            }, [&h] (G& g, R r) { const auto b = inner (r); const float t = yOf (b, h.get (pInThresh)); text (g, "Threshold", R (b.getX() + 2, t > b.getY() + 18 ? t - 16 : t + 2, 80, 14), plex (11), col (kDark.trace)); });
            d.head = "How hard the track hits"; d.saysCol = col (kDark.trace); d.says = [&h] { return show (h.get (pInThresh), "dB", 1, true); };
            d.mouse = [&h, tall = big.getHeight() - 38] (const juce::MouseEvent& e, int w) { if (w == 0) { if (e.mods.isPopupMenu()) return; h.p.begin (pInThresh); } if (w < 2) h.p.setValue (pInThresh, juce::jlimit (-60.0f, 0.0f, -60 * (e.position.y - 30) / tall)); else h.p.end (pInThresh); };
            dials (p, { { pInThresh, "Threshold" }, { pInHold, "Hold" }, { inputS (iVel), "Velocity" }, { inputS (iNote), "Note" } });
            if (auto* n = dynamic_cast<Knob*> (p.kids.back().get())) { n->fmt = [] (float v) { return noteName (juce::roundToInt (v)); }; n->tip = "The note a hit plays, and what is played when no clear pitch is heard."; } return;
        }
        static int into = 0, engine = eRelic; into = juce::jlimit (0, kLayers - 1, into); static const int takes[4] = { eRelic, eDust, eWitness, eCodex };
        p.note (R (86, 47, 420, 24), "the last half minute of the track is always kept", m, 11.5f);
        auto& d = lightBox (p.display (big, {}), {}, [] (G& g, R r) { text (g, "30 s ago", r.reduced (8, 3), plex (10.5f), col (kDark.muted), Just::bottomLeft); text (g, "now", r.reduced (8, 3), plex (10.5f), col (kDark.muted), Just::bottomRight); }, [&h, pk = std::make_shared<std::array<float, 292>>(), n = std::make_shared<int> (0), t = Tint (slotCol (kInput)), red = Tint (col (kDark.warn))] (Light& L, R r)
        {
            if ((*n)++ % 4 == 0) h.p.copyTape (pk->data(), 292, ConclaveProcessor::kTapeSeconds); const auto b = r.withTrimmedTop (22).reduced (8, 18); float top = 0.02f; for (float x : *pk) top = juce::jmax (top, x); const float wide_ = b.getWidth() / 292; const double took = h.p.takeSeconds(); const float from = took >= 0 ? b.getRight() - b.getWidth() * (float) juce::jmin (1.0, took / ConclaveProcessor::kTapeSeconds) : b.getRight() + 1;
            for (int i = 0; i < 292; ++i) { const float y = juce::jmax (0.6f, b.getHeight() * 0.5f * (*pk)[(size_t) i] / top), x = b.getX() + wide_ * ((float) i + 0.5f), e = y / b.getHeight(); const auto& c = x >= from ? red : t; L.streak (x, b.getCentreY() - y, b.getCentreY(), c.main, 0.22f, 0.3f + 0.3f * e, wide_ * 0.8f); L.streak (x, b.getCentreY(), b.getCentreY() + y, c.main, 0.3f + 0.3f * e, 0.22f, wide_ * 0.8f); }      // what is being recorded is red
            if (took >= 0) L.streak (from, b.getY(), b.getBottom(), red.main, 0.7f, 0.7f, 1.6f);
        });
        d.head = "The last half minute"; d.saysCol = col (kDark.warn); d.says = [&h] { const double t = h.p.takeSeconds(); return t >= 0 ? "recording, " + Str (t, 1) + " s" : Str(); };
        auto ready = [&h] { if (h.engineOf (into) != engine) h.setEngine (into, engine); };
        p.note (R (12, H - 76, 90, 24), "Becomes", col (T().text), 12.5f, Just::centredLeft, 1); p.seg (R (104, H - 76, 270, 24), { "Relic", "Dust", "Witness", "Codex" }, [] { for (int i = 0; i < 4; ++i) if (takes[i] == engine) return i; return 0; }, [] (int v) { engine = takes[v]; }).tip = "The engine that plays the recording.";
        juce::StringArray ls; for (int l = 0; l < kLayers; ++l) ls.add ("on " + h.nodeName (l)); p.menu (R (384, H - 76, W - 396, 24), ls, [] { return into; }, [] (int v) { into = v; }).tip = "The layer it goes to. Another engine there gives way.";
        p.note (R (12, H - 42, 90, 24), "Keep the last", col (T().text), 12.5f, Just::centredLeft, 1); const double s[4] = { 1, 2, 5, 10 }; for (int i = 0; i < 4; ++i) { auto& b = p.button (R (104 + 68.0f * (float) i, H - 42, 64, 24), Str ((int) s[i]) + " s", [&h, ready, t = s[i]] { ready(); h.p.keepLast (t, into); h.remake(); }); b.enabled = [&h, t = s[i]] { return h.p.tapeSeconds() >= juce::jmin (0.5, t); }; }
        auto& rec = p.button (R (384, H - 42, W - 396, 24), "", [&h, ready] { if (h.p.takeSeconds() < 0) { h.p.startTake(); h.status = "Recording the track. Click again to stop."; } else { ready(); h.p.endTake (into); } h.remake(); }); rec.setTitle ("Record a take"); rec.on = [&h] { return h.p.takeSeconds() >= 0; }; rec.fill = col (T().mute);
        rec.icon = [&h] (G& g, R r, Col c) { const bool on = h.p.takeSeconds() >= 0; if (! on) { g.setColour (col (T().mute)); g.fillEllipse (R (8, 8).withCentre ({ r.getCentreX() - 48, r.getCentreY() })); } text (g, on ? "Stop, and use it" : "Record a take", r.withTrimmedLeft (on ? 0.0f : 12.0f), plex (12.5f, 1), c, Just::centred); };
    }
}
#endif
