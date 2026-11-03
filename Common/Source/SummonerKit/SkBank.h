#pragma once

// SkBank.h (opt-in): "bring your own sounds". A page component that shows an
// engine's memory slots grouped into banks (Footsteps, Clashes, Voices ...):
// click an empty tile to load sound files into the bank, click a full one to
// replace or clear it, or drop files on a row. The names are saved with the
// session (the audio is saved by the processor's memory). Plain slots, so the
// engine decides what each bank is for.
// Click a bank's NAME to make it listen to the input: the engine fills its empty
// slots with the sounds you play (onArm (bank) / onArm (-1) to stop); the owner
// feeds back which bank is listening with setArmed().

#include "SkRender.h"

namespace sk::ui
{
    struct BankDef { const char* name; int first; int count; };

    template <class Proc>
    class SoundBank : public juce::Component, public juce::FileDragAndDropTarget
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

        int filled() const { int n = 0; for (auto f : lens) if (f > 0.0f) ++n; return n; }
        std::function<void()> onChanged;
        std::function<void (int)> onArm;   // a bank's name was clicked: that bank (or -1 to stop listening)

        // which bank the engine is listening for (-1 none), and whether it is recording a sound now
        void setArmed (int bank, bool recording)
        {
            const bool changed = bank != armedBank || recording != recordingNow;
            armedBank = bank; recordingNow = recording;
            if (changed || bank >= 0) repaint();   // (it blinks while listening)
        }

        void paint (juce::Graphics& g) override
        {
            g.setFont (skc::sans (9.5f, true));
            for (size_t r = 0; r < defs.size(); ++r)
            {
                const auto row = rowArea ((int) r);
                const bool listening = armedBank == (int) r;
                g.setColour (listening ? skc::alert.withAlpha (recordingNow ? 1.0f : 0.6f + 0.4f * std::abs (std::sin ((float) juce::Time::getMillisecondCounter() * 0.004f)))
                                       : (hover == (int) r ? skc::text : skc::dim));
                g.drawText ((listening ? juce::String (juce::CharPointer_UTF8 ("\xe2\x97\x8f ")) : juce::String()) + juce::String (defs[r].name).toUpperCase(),
                            row.withWidth (labelW - 4).toFloat(), juce::Justification::centredLeft, false);
                for (int k = 0; k < defs[r].count; ++k)
                {
                    const auto t = tileArea ((int) r, k).toFloat();
                    const int slot = defs[r].first + k;
                    const float len = lens[(size_t) slot];
                    if (len > 0.0f)
                    {
                        g.setColour (skc::brass.withAlpha (0.22f));
                        g.fillRoundedRectangle (t, 3.0f);
                        g.setColour (skc::brass.withAlpha (0.8f));
                        g.drawRoundedRectangle (t, 3.0f, 1.0f);
                        const juce::String nm = slotName (slot);
                        g.setColour (skc::text);
                        g.setFont (skc::sans (9.0f));
                        g.drawText (nm.isEmpty() ? "sound" : nm, t.reduced (4.0f, 0.0f).withTrimmedRight (26.0f), juce::Justification::centredLeft, true);
                        g.setColour (skc::dim);
                        g.drawText (juce::String (len, 1) + "s", t.reduced (4.0f, 0.0f), juce::Justification::centredRight, false);
                    }
                    else
                    {
                        g.setColour (skc::panel);
                        g.fillRoundedRectangle (t, 3.0f);
                        g.setColour (skc::border);
                        g.drawRoundedRectangle (t, 3.0f, 1.0f);
                        g.setColour (skc::dim);
                        g.setFont (skc::sans (11.0f));
                        g.drawText ("+", t, juce::Justification::centred, false);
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
            if (e.x < labelW)
            {
                if (onArm) onArm (armedBank == r ? -1 : r);
                return;
            }
            for (int k = 0; k < defs[(size_t) r].count; ++k)
            {
                if (! tileArea (r, k).contains (e.getPosition())) continue;
                const int slot = defs[(size_t) r].first + k;
                if (lens[(size_t) slot] <= 0.0f && ! e.mods.isPopupMenu()) { browse (r, slot); return; }
                juce::PopupMenu m;
                m.addItem (1, "Replace with a sound file...");
                m.addItem (2, "Clear this sound", lens[(size_t) slot] > 0.0f);
                m.addItem (3, "Clear the whole row");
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
        void filesDropped (const juce::StringArray& files, int, int y) override
        {
            const int r = rowAt ({ 4, y });
            setHover (-1);
            if (r < 0) return;
            juce::Array<juce::File> list;
            for (auto& f : files) if (sk::render::isAudioFile (f)) list.add (juce::File (f));
            loadInto (r, -1, list);
        }

    private:
        static constexpr int labelW = 74, gap = 4;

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

        juce::String slotName (int slot) const { return proc.state->state.getProperty ("bankName" + juce::String (slot), "").toString(); }

        void clearSlot (int slot)
        {
            sk::render::setMemorySlot (proc, slot, {}, 48000.0, 0.0f);
            proc.state->state.setProperty ("bankName" + juce::String (slot), "", nullptr);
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

        // first goes to `slot` (if >= 0), the rest to the row's empty tiles, then over the oldest
        void loadInto (int r, int slot, const juce::Array<juce::File>& files)
        {
            const auto& d = defs[(size_t) r];
            int next = 0;
            juce::String firstError;
            for (auto& f : files)
            {
                int target = slot;
                if (target < 0 || next > 0)
                {
                    target = -1;
                    for (int k = 0; k < d.count && target < 0; ++k) if (lens[(size_t) (d.first + k)] <= 0.0f) target = d.first + k;
                    if (target < 0) target = d.first + (rolling++ % d.count);
                }
                juce::String err;
                if (sk::render::loadFileToSlot (proc, f, target, maxSeconds, err))
                {
                    proc.state->state.setProperty ("bankName" + juce::String (target), f.getFileNameWithoutExtension(), nullptr);
                    lens[(size_t) target] = 0.01f;   // shown as full until the engine's view arrives
                    ++next;
                }
                else if (firstError.isEmpty()) firstError = f.getFileName() + ": " + err;
            }
            repaint();
            if (onChanged) onChanged();
            if (firstError.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Sounds", firstError);
        }

        Proc& proc;
        std::vector<BankDef> defs;
        double maxSeconds;
        int widest = 1, hover = -1, rolling = 0, armedBank = -1;
        bool recordingNow = false;
        std::vector<float> lens;
        std::unique_ptr<juce::FileChooser> chooser;
    };
}
