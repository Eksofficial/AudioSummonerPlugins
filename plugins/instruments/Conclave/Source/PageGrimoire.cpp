// Conclave: GRIMOIRE, the presets. Only what the processor really holds: names, the user's own files, and what is loaded now.
#include "ConclaveLook.h"

namespace cnc::ui
{
    static const char* const kKind[] = { "Impacts", "Whooshes", "Creatures", "Machines", "Weapons", "Magic", "Ambiences", "Interface", "Risers and falls", "Textures", "Drones", "Pads", "Basses", "Keys and plucks" };
    struct Entry : Ctl                                                                       // a plain text field
    {
        Entry (Host& x, const Str& hint, float px) : Ctl (x) { addAndMakeVisible (e); e.setFont (plex (px)); e.setTextToShowWhenEmpty (hint, col (T().muted)); e.setColour (juce::TextEditor::backgroundColourId, col (&T() == &kLight ? T().tabClosed : T().inset)); e.setColour (juce::TextEditor::textColourId, col (T().text)); e.setColour (juce::TextEditor::outlineColourId, col (T().line2)); e.setColour (juce::TextEditor::focusedOutlineColourId, col (T().accent)); e.setColour (juce::CaretComponent::caretColourId, col (T().accent)); e.setIndents (8, 4); }
        juce::TextEditor e; void resized() override { e.setBounds (getLocalBounds()); }
    };
    static Str find; static int group = 0; static int kindShown = 0;                          // group: 0 all, 1 factory, 2 yours
    static std::vector<int> listed (Host& h) { std::vector<int> o; if (kindShown > 0) return o; for (int i = 0; i < h.p.numPresets(); ++i) { const bool mine = h.p.isUserPreset (i); if ((group == 1 && mine) || (group == 2 && ! mine)) continue; if (find.isEmpty() || h.p.presetName (i).containsIgnoreCase (find)) o.push_back (i); } return o; }
    struct Names : Ctl
    {
        explicit Names (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); tip = "Click a preset to load it."; } int top = 0; static constexpr float kH = 36; void tick() override { const int n = h.p.getPresetIndex() + 1000 * h.p.numPresets(); if (n != was) { was = n; repaint(); } } int was = -1;
        void paint (G& g) override
        {
            const auto l = listed (h); const float W = (float) getWidth(); if (l.empty()) { text (g, kindShown > 0 ? Str ("No presets here yet") : find.isNotEmpty() ? "Nothing is called \"" + find + "\"" : Str ("You have not saved a preset yet"), getLocalBounds().toFloat().withHeight (120), plex (12.5f), col (T().muted), Just::centred); return; }
            const int n = (int) ((float) getHeight() / kH); top = juce::jlimit (0, juce::jmax (0, (int) l.size() - n), top); for (int i = 0; i < n && top + i < (int) l.size(); ++i) { const int q = l[(size_t) (top + i)]; const R r (0, kH * (float) i, W, kH - 4); const bool on = q == h.p.getPresetIndex(); g.setColour (col (&T() == &kLight ? T().tabClosed : T().inset, on ? 1.0f : 0.75f)); g.fillRect (r); if (on) { g.setColour (col (T().accent, 0.16f)); g.fillRect (r); g.setColour (col (T().accent)); g.drawRect (r, 1.2f); } text (g, h.p.presetName (q), r.reduced (14, 0), plex (13.5f, 1), col (T().text)); text (g, h.p.isUserPreset (q) ? "yours" : "factory", r.reduced (14, 0), plex (11.5f), col (T().muted), Just::centredRight); }
        }
        void mouseUp (const juce::MouseEvent& e) override { const auto l = listed (h); const int i = top + (int) (e.position.y / kH); if (i >= 0 && i < (int) l.size()) { h.p.applyPreset (l[(size_t) i]); h.status = h.p.presetName (l[(size_t) i]) + " is loaded."; h.remake(); } } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { top = juce::jmax (0, top + (w.deltaY > 0 ? -1 : 1)); repaint(); }
    };
    std::unique_ptr<Page> makeGrimoire (Host& h)
    {
        auto u = std::make_unique<Page> (h); auto& p = *u; const Col a = col (T().accent);
        p.panel (R (8, 50, 304, 622), { { "Type", a } }, [] (Panel& q, int) { Host& H = q.h; q.note (R (12, 8, 200, 20), "Type", col (T().text), 13, Just::centredLeft, 1); auto item = [&] (int i, const Str& n, int count) { auto& b = q.button (R (8, 36 + 36.0f * (float) i, 288, 32), n, [&H, i] { kindShown = i; H.remake(); }); b.on = [i] { return kindShown == i; }; b.fill = col (T().accent, 0.2f); b.icon = [n, count, i] (G& g, R r, Col) { const bool on = kindShown == i; if (on) { g.setColour (col (T().accent)); g.fillRect (r.withWidth (2.4f)); } text (g, n, r.reduced (14, 0), plex (13, 1), col (T().text, count > 0 ? 1.0f : 0.6f)); text (g, Str (count), r.reduced (14, 0), plex (12.5f, 1), col (count > 0 ? T().value : T().muted), Just::centredRight); }; }; item (0, "All types", H.p.numPresets()); for (int i = 0; i < 14; ++i) item (i + 1, kKind[i], 0); q.note (R (12, 582, 280, 32), "The factory sounds are still being made.", col (T().muted), 11.5f); });
        p.panel (R (318, 50, 544, 622), { { "All presets", a }, { "Factory", a }, { "Yours", a } }, [] (Panel& q, int t) { Host& H = q.h; group = t; auto& e = q.add<Entry> (R (8, 36, 380, 26), Str ("Find by name"), 12.5f); e.e.setText (find, false); q.note (R (396, 36, 138, 26), "", col (T().muted), 11.5f, Just::centredRight).live = [&H] { const int n = (int) listed (H).size(); return Str (n) + (n == 1 ? " preset" : " presets"); }; auto& l = q.add<Names> (R (8, 72, 528, 540)); auto *ed = &e.e; auto* li = &l; e.e.onTextChange = [ed, li] { find = ed->getText().trim(); li->top = 0; li->repaint(); }; });
        p.panel (R (868, 50, 404, 622), { { "Preset", a }, { "Ties", a }, { "Save", a } }, [] (Panel& q, int t)
        {
            Host& H = q.h; const Col m = col (T().muted); const int now = H.p.getPresetIndex(); const Str name = now >= 0 && now < H.p.numPresets() ? H.p.presetName (now) : Str ("Unsaved");
            if (t == 0)
            {
                auto& n = q.note (R (10, 34, 280, 26), name, col (T().text)); n.f = fell (18); q.note (R (290, 34, 104, 26), "", m, 11.5f, Just::centredRight).live = [&H] { return H.p.presetIsEdited() ? Str ("changed") : Str(); };
                q.display (R (8, 66, 388, 230), [&H] (G& g, R r) { for (int l = 0; l < kLayers; ++l) { const int e = H.engineOf (l); const R b (r.getX() + 10, r.getY() + 8 + 27.0f * (float) l, r.getWidth() - 20, 24); const Col k = slotCol (l, e < kEngines ? 1.0f : 0.35f); text (g, Str (l + 1), b.withWidth (14), plex (12, 2), k); text (g, names::engine[e], R (b.getX() + 20, b.getY(), 90, 24), e < kEngines ? fell (14) : plex (11.5f), col (kDark.text, e < kEngines ? 1.0f : 0.45f)); if (e >= kEngines) continue; juce::Path w; const auto z = R (b.getX() + 112, b.getY() + 2, 150, 20); if (H.sounding) { const auto& y = H.v.layerWave[(size_t) l]; float pk = 0.02f; for (float x : y) pk = juce::jmax (pk, std::abs (x)); curvePath (w, y.data(), 96, z, -pk, pk); g.setColour (k); g.strokePath (w, juce::PathStrokeType (1.3f)); } else { g.setColour (k.withAlpha (0.4f)); g.fillRect (R (z.getX(), z.getCentreY(), z.getWidth(), 1)); } text (g, show (H.get (layerP (l, lLevel)), "dB", 1, false), b, plex (11.5f), col (kDark.text2), Just::centredRight); } }).grid = false;
                auto fact = [&] (float x, const Str& s, std::function<Str()> f) { q.note (R (x, 304, 97, 18), "", col (T().text), 13, Just::centred, 1).live = std::move (f); q.note (R (x, 322, 97, 15), s, m, 11.5f, Just::centred); }; fact (8, "Layers", [&H] { int n = 0; for (int l = 0; l < kLayers; ++l) n += H.engineOf (l) < kEngines; return Str (n); }); fact (105, "Ties", [&H] { return Str (tieCount (H)); }); fact (202, "Matrix rows", [&H] { int n = 0; for (auto& r : H.st().row) n += r.used(); return Str (n); }); fact (299, "CPU", [&H] { return Str (juce::roundToInt (H.v.cpu * 100)) + " %"; });
                q.note (R (12, 352, 200, 16), "Macros", col (T().text2), 12, Just::centredLeft, 1); for (int i = 0; i < 8; ++i) { const Str own (H.st().macroName[(size_t) i].data()); q.dial (pMacros + i, 56.5f + 97.0f * (float) (i % 4), 406 + 106.0f * (float) (i / 4), 24, own.isNotEmpty() ? own : Str (control (pMacros + i).name).fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false), col (T().value)); }
            }
            else if (t == 1) { tieList (q, 36, 34); }
            else
            {
                q.note (R (12, 40, 380, 18), "Name", m, 11.5f); auto& e = q.add<Entry> (R (8, 60, 388, 28), Str ("A name for this sound"), 13.0f); if (H.p.isUserPreset (now)) e.e.setText (name, false); auto* ed = &e.e; auto& s = q.button (R (216, 100, 180, 26), "Save", [&H, ed] { const Str n = ed->getText().trim(); if (n.isEmpty()) { H.status = "Give it a name first."; return; } H.status = H.p.saveUserPreset (n) ? n + " is saved." : "This could not be saved."; H.remake(); }); s.enabled = [] { return false; }; s.tip = "Saving comes with the state store: today it would keep the dials but not the ties.";
                q.note (R (12, 138, 380, 18), "Saving opens in the next build, when ties, curves and", m, 11.5f); q.note (R (12, 155, 380, 18), "sounds can be kept together with the dials.", m, 11.5f);
            }
        });
        footBar (p, R (8, 678, 1264, 120), 2, false); return u;
    }
}
