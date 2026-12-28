#pragma once

// SkBank.h (opt-in): "bring your own sounds". A page component that shows an
// engine's memory slots grouped into banks (Footsteps, Clashes, Voices ...):
// click an empty tile to load sound files into the bank, click a full one to
// replace or clear it, or drop files on a row. The names are saved with the
// session (the audio is saved by the processor's memory). Plain slots, so the
// engine decides what each bank is for.
// Drop files on a tile to fill that slot, or on a row to fill its empty tiles.
// Opt-in: BankDef::uses (what plays the bank, a second line under its name, with setLabelWidth for room), and
// onAudition (a play mark on each full tile; a click on it hands the slot to the engine, e.g. proc.sendCommand (slot)).

#include "SkRender.h"

namespace sk::ui
{
    // true when no slot of the processor's memory holds a sound (e.g. to open the sounds tab)
    template <class Proc>
    bool memoryEmpty (Proc& proc)
    {
        std::vector<float> a, m;
        if (! proc.readMemory (a, m) || m.size() < 2) return true;
        const int slots = (int) m[1];
        for (int s = 0; s < slots && (size_t) (2 + s * 3) < m.size(); ++s)
            if (m[(size_t) (2 + s * 3)] > 64.0f) return false;
        return true;
    }

    // tileNames (opt-in): what each empty tile of the bank is for ("fire", "air"), drawn instead of "+"
    // uses (opt-in): what plays the bank ("Archers, Siege"), drawn small under its name
    struct BankDef { const char* name; int first; int count; const char* const* tileNames = nullptr; const char* uses = nullptr; };

    template <class Proc>
    class SoundBank : public juce::Component, public juce::FileDragAndDropTarget, public juce::TooltipClient
    {
    public:
        SoundBank (Proc& p, std::vector<BankDef> banks, double maxSoundSeconds)
            : proc (p), defs (std::move (banks)), maxSeconds (maxSoundSeconds)
        {
            for (auto& b : defs) widest = std::max (widest, b.count);
            lens.assign ((size_t) totalSlots(), 0.0f);
        }

        // seconds of sound in each slot (0 = empty), from the engine's view
        void setLengths (const std::vector<float>& seconds)
        {
            if (seconds.size() < lens.size()) return;
            bool changed = false;
            for (size_t i = 0; i < lens.size(); ++i)
                if (std::abs (lens[i] - seconds[i]) > 1.0e-4f) { lens[i] = seconds[i]; changed = true; }
            if (changed) repaint();
        }

        // opt-in: which slots were built from the input (SkForge.h). They show as "from input", and a
        // dropped or chosen file takes them like an empty tile.
        void setForged (const std::vector<bool>& f)
        {
            if (f.size() < lens.size()) return;
            if (forged != f) { forged = f; repaint(); }
        }

        int filled() const { int n = 0; for (auto f : lens) if (f > 0.0f) ++n; return n; }
        std::function<void()> onChanged;
        sk::render::TileLoader loadFn;                      // opt-in: how a file is read for a tile (SkRender.h)
        std::function<std::vector<int> (int slot)> partsFn;  // opt-in: the further slots a tile's sound takes (cleared with it)
        // opt-in: set it and each full tile shows a play mark at its left; a click there calls it with the slot
        std::function<void (int slot)> onAudition;
        // opt-in: room for the bank names (and their uses) left of the tiles (74 by default)
        void setLabelWidth (int w) { labelW = std::max (40, w); repaint(); }

        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative();
            const int r = rowAt (p);
            if (r < 0) return {};
            for (int k = 0; k < defs[(size_t) r].count; ++k)
                if (onPlayMark (r, k, p)) return "Play this sound (dry, without Haze, straight ahead)";
            return {};
        }

        void paint (juce::Graphics& g) override
        {
            g.setFont (skc::sans (9.5f, true));
            for (size_t r = 0; r < defs.size(); ++r)
            {
                const auto row = rowArea ((int) r);
                g.setColour (hover == (int) r ? skc::text : skc::dim);
                if (defs[r].uses != nullptr)
                {
                    const auto lab = row.withWidth (labelW - 4);
                    g.drawText (juce::String (defs[r].name).toUpperCase(), lab.withTrimmedBottom (lab.getHeight() / 2 - 1).toFloat(), juce::Justification::bottomLeft, false);
                    g.setColour (skc::dim.withAlpha (0.85f));
                    g.setFont (skc::sans (8.5f));
                    g.drawFittedText (defs[r].uses, lab.withTrimmedTop (lab.getHeight() / 2 + 1), juce::Justification::topLeft, 1, 0.8f);
                    g.setFont (skc::sans (9.5f, true));
                }
                else
                    g.drawText (juce::String (defs[r].name).toUpperCase(), row.withWidth (labelW - 4).toFloat(), juce::Justification::centredLeft, false);
                for (int k = 0; k < defs[r].count; ++k)
                {
                    const auto t = tileArea ((int) r, k).toFloat();
                    const int slot = defs[r].first + k;
                    const float len = lens[(size_t) slot];
                    if (len > 0.0f && isForged (slot))
                    {
                        g.setColour (skc::steel.withAlpha (0.14f));
                        g.fillRoundedRectangle (t, 3.0f);
                        g.setColour (skc::steel.withAlpha (0.55f));
                        g.drawRoundedRectangle (t, 3.0f, 1.0f);
                        g.setColour (skc::dim);
                        g.setFont (skc::sans (8.5f));
                        g.drawFittedText ("from input", t.toNearestInt().reduced (3, 0).withTrimmedLeft (onAudition ? playW : 0), juce::Justification::centred, 1, 0.7f);
                        if (onAudition) drawPlayMark (g, t, skc::steel);
                    }
                    else if (len > 0.0f)
                    {
                        g.setColour (skc::brass.withAlpha (0.22f));
                        g.fillRoundedRectangle (t, 3.0f);
                        g.setColour (skc::brass.withAlpha (0.8f));
                        g.drawRoundedRectangle (t, 3.0f, 1.0f);
                        const juce::String nm = slotName (slot);
                        g.setColour (skc::text);
                        g.setFont (skc::sans (9.0f));
                        g.drawText (nm.isEmpty() ? "sound" : nm, t.reduced (4.0f, 0.0f).withTrimmedRight (26.0f).withTrimmedLeft (onAudition ? (float) playW : 0.0f), juce::Justification::centredLeft, true);
                        g.setColour (skc::dim);
                        g.drawText (juce::String (len, 1) + "s", t.reduced (4.0f, 0.0f), juce::Justification::centredRight, false);
                        if (onAudition) drawPlayMark (g, t, skc::brass);
                    }
                    else
                    {
                        g.setColour (skc::panel);
                        g.fillRoundedRectangle (t, 3.0f);
                        g.setColour (skc::border);
                        g.drawRoundedRectangle (t, 3.0f, 1.0f);
                        g.setColour (skc::dim);
                        if (defs[r].tileNames != nullptr)
                        {
                            g.setFont (skc::sans (8.5f));
                            g.drawFittedText (juce::String ("+ ") + defs[r].tileNames[k], t.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
                        }
                        else
                        {
                            g.setFont (skc::sans (11.0f));
                            g.drawText ("+", t, juce::Justification::centred, false);
                        }
                    }
                }
            }
        }

        void mouseMove (const juce::MouseEvent& e) override { setHover (rowAt (e.getPosition())); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int r = rowAt (e.getPosition());
            if (r < 0) return;
            for (int k = 0; k < defs[(size_t) r].count; ++k)
            {
                if (! tileArea (r, k).contains (e.getPosition())) continue;
                const int slot = defs[(size_t) r].first + k;
                if (onPlayMark (r, k, e.getPosition()) && ! e.mods.isPopupMenu()) { onAudition (slot); return; }
                if ((lens[(size_t) slot] <= 0.0f || isForged (slot)) && ! e.mods.isPopupMenu()) { browse (r, slot); return; }
                juce::PopupMenu m;
                m.addItem (1, "Replace with a sound file...");
                m.addItem (2, "Clear this sound", lens[(size_t) slot] > 0.0f);
                m.addItem (3, "Clear the whole row");
                m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (tileArea (r, k))),
                    [safe = juce::Component::SafePointer<SoundBank> (this), r, slot] (int id)
                    {
                        if (safe == nullptr) return;
                        if (id == 1) safe->browse (r, slot);
                        else if (id == 2) safe->clearSlot (slot);
                        else if (id == 3) for (int j = 0; j < safe->defs[(size_t) r].count; ++j) safe->clearSlot (safe->defs[(size_t) r].first + j);
                    });
                return;
            }
        }

        // ---- files dropped on a row fill its empty tiles
        bool isInterestedInFileDrag (const juce::StringArray& files) override
        {
            for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
            return false;
        }
        void fileDragEnter (const juce::StringArray&, int, int y) override { setHover (rowAt ({ 4, y })); }
        void fileDragMove (const juce::StringArray&, int, int y) override { setHover (rowAt ({ 4, y })); }
        void fileDragExit (const juce::StringArray&) override { setHover (-1); }
        void filesDropped (const juce::StringArray& files, int x, int y) override
        {
            const int r = rowAt ({ 4, y });
            setHover (-1);
            if (r < 0) return;
            juce::Array<juce::File> list;
            for (auto& f : files) if (sk::render::isAudioFile (f)) list.add (juce::File (f));
            int onTile = -1;   // dropped right on a tile: the first file goes in that slot
            for (int k = 0; k < defs[(size_t) r].count; ++k) if (tileArea (r, k).contains (x, y)) onTile = defs[(size_t) r].first + k;
            loadInto (r, onTile, list);
        }

    private:
        static constexpr int gap = 4, playW = 14;
        int labelW = 74;

        // a full tile's play mark (onAudition): the left playW pixels of the tile
        bool onPlayMark (int r, int k, juce::Point<int> p) const
        {
            if (! onAudition) return false;
            const int slot = defs[(size_t) r].first + k;
            return lens[(size_t) slot] > 0.0f && tileArea (r, k).withWidth (playW + 4).contains (p);
        }
        static void drawPlayMark (juce::Graphics& g, juce::Rectangle<float> t, juce::Colour c)
        {
            const float cx = t.getX() + 4.0f + playW * 0.5f, cy = t.getCentreY();
            juce::Path tri;
            tri.addTriangle (cx - 3.0f, cy - 4.0f, cx - 3.0f, cy + 4.0f, cx + 4.0f, cy);
            g.setColour (c.withAlpha (0.9f));
            g.fillPath (tri);
        }

        int totalSlots() const { int n = 0; for (auto& b : defs) n = std::max (n, b.first + b.count); return n; }
        juce::Rectangle<int> rowArea (int r) const
        {
            const int h = std::max (18, std::min (26, getHeight() / std::max (1, (int) defs.size())));
            return { 0, r * h, getWidth(), h - 2 };
        }
        juce::Rectangle<int> tileArea (int r, int k) const
        {
            const auto row = rowArea (r);
            const int w = (getWidth() - labelW - gap * widest) / std::max (1, widest);
            return { labelW + k * (w + gap), row.getY(), w, row.getHeight() };
        }
        int rowAt (juce::Point<int> p) const
        {
            for (int r = 0; r < (int) defs.size(); ++r) if (rowArea (r).withWidth (getWidth()).expanded (0, 1).contains (p)) return r;
            return -1;
        }
        void setHover (int r) { if (r != hover) { hover = r; repaint(); } }
        bool isForged (int slot) const { return (size_t) slot < forged.size() && forged[(size_t) slot]; }

        juce::String slotName (int slot) const { return proc.state->state.getProperty ("bankName" + juce::String (slot), "").toString(); }

        void clearSlot (int slot)
        {
            if (partsFn)
            {
                std::vector<sk::render::SlotLoad> none { { slot, {}, 48000.0, 0.0f } };
                for (int s : partsFn (slot)) none.push_back ({ s, {}, 48000.0, 0.0f });
                sk::render::setMemorySlots (proc, none);
            }
            else sk::render::setMemorySlot (proc, slot, {}, 48000.0, 0.0f);
            proc.state->state.setProperty ("bankName" + juce::String (slot), "", nullptr);
            proc.state->state.setProperty ("bankFolder" + juce::String (slot), "", nullptr);   // SkFolderUI.h
            lens[(size_t) slot] = 0.0f;
            repaint();
            if (onChanged) onChanged();
        }

        void browse (int r, int slot)
        {
            chooser = std::make_unique<juce::FileChooser> (juce::String ("Choose sounds for ") + defs[(size_t) r].name, juce::File(),
                                                           "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                [safe = juce::Component::SafePointer<SoundBank> (this), r, slot] (const juce::FileChooser& fc)
                {
                    if (safe == nullptr) return;
                    safe->loadInto (r, slot, fc.getResults());
                });
        }

        // first goes to `slot` (if >= 0), the rest to the row's empty tiles, then over the oldest.
        // Every file is read first and the memory is changed once (sk::render::setMemorySlots): one load per file read the
        // engine's memory before the audio thread had taken the previous load, so a drop of several files kept only the last.
        void loadInto (int r, int slot, const juce::Array<juce::File>& files)
        {
            const auto& d = defs[(size_t) r];
            std::vector<sk::render::SlotLoad> loads;
            std::vector<std::pair<int, juce::String>> names;   // tile, name
            std::vector<bool> taken ((size_t) d.count, false);
            juce::String firstError;
            for (auto& f : files)
            {
                std::vector<float> audio, meta;
                juce::String err;
                if (! loadFn && ! sk::render::loadPacked (f, maxSeconds, audio, meta, err))
                {
                    if (firstError.isEmpty()) firstError = f.getFileName() + ": " + err;
                    continue;
                }
                int target = names.empty() ? slot : -1;
                if (target < 0)
                {
                    for (int k = 0; k < d.count && target < 0; ++k)
                        if (! taken[(size_t) k] && (lens[(size_t) (d.first + k)] <= 0.0f || isForged (d.first + k))) target = d.first + k;
                    for (int n = 0; n < d.count && target < 0; ++n)
                    {
                        const int k = rolling++ % d.count;
                        if (! taken[(size_t) k]) target = d.first + k;
                    }
                    if (target < 0) break;   // more files than tiles: the rest are left out
                }
                if (loadFn && ! loadFn (f, target, loads, err))
                {
                    if (firstError.isEmpty()) firstError = f.getFileName() + ": " + err;
                    continue;
                }
                if (target >= d.first && target < d.first + d.count) taken[(size_t) (target - d.first)] = true;
                if (! loadFn) loads.push_back ({ target, std::move (audio), meta.size() >= 4 ? (double) meta[0] : 48000.0, meta.size() >= 4 ? meta[3] : 1.0f });
                names.push_back ({ target, f.getFileNameWithoutExtension() });
            }
            if (! loads.empty()) sk::render::setMemorySlots (proc, loads);
            for (auto& nm : names)
            {
                const int target = nm.first;
                proc.state->state.setProperty ("bankName" + juce::String (target), nm.second, nullptr);
                proc.state->state.setProperty ("bankFolder" + juce::String (target), "", nullptr);   // by hand now (SkFolderUI.h)
                lens[(size_t) target] = 0.01f;   // shown as full until the engine's view arrives
            }
            repaint();
            if (onChanged) onChanged();
            if (firstError.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Sounds", firstError);
        }

        Proc& proc;
        std::vector<BankDef> defs;
        double maxSeconds;
        int widest = 1, hover = -1, rolling = 0;
        std::vector<float> lens;
        std::vector<bool> forged;
        std::unique_ptr<juce::FileChooser> chooser;
    };
}
