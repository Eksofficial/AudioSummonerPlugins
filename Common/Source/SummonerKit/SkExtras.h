#pragma once

// Summoner Kit extras for plugins that don't use the full kit (Upmix71,
// Matterize, QuickSolo71): the scaled resizable window, Undo / Redo of what
// you do in the editor, user presets as files, and the store link.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>
#include "SkText.h"
#include "SkRenderer.h"

namespace sk::extra
{
    // Your Payhip store (empty: the "More from Audio Summoner" link is hidden).
    inline const char* storeUrl() { return ""; }

    //==========================================================================
    // What a processor keeps for its editor (saved with the project).
    struct EditorState
    {
        float uiScale = sk::kDefaultUiScale;
        std::vector<std::vector<float>> undoStack, redoStack;
        std::vector<float> undoSnap;
        juce::String userPreset;   // the user preset last loaded ("" = none)

        void save (juce::ValueTree& st) const
        {
            st.setProperty ("uiScale", uiScale, nullptr);
            st.setProperty ("userPresetName", userPreset, nullptr);
        }
        void load (juce::ValueTree& st)
        {
            uiScale = juce::jlimit (0.7f, 2.5f, (float) (double) st.getProperty ("uiScale", (double) sk::kDefaultUiScale));
            userPreset = st.getProperty ("userPresetName", "").toString();
            st.removeProperty ("uiScale", nullptr);
            st.removeProperty ("userPresetName", nullptr);
            undoStack.clear(); redoStack.clear(); undoSnap.clear();
        }
    };

    //==========================================================================
    // A set of parameters by id (what Undo and presets cover).
    struct ParamSet
    {
        juce::AudioProcessorValueTreeState& apvts;
        juce::StringArray ids;
        std::vector<std::pair<juce::String, float>> ifMissing {};   // opt-in: the value a control takes from a preset file saved before it was part of presets

        std::vector<float> values() const
        {
            std::vector<float> v;
            for (auto& id : ids)
                v.push_back (apvts.getRawParameterValue (id) != nullptr ? apvts.getRawParameterValue (id)->load() : 0.0f);
            return v;
        }

        void set (const std::vector<float>& v) const
        {
            for (int i = 0; i < ids.size() && i < (int) v.size(); ++i)
                if (auto* p = apvts.getParameter (ids[i]))
                    if (std::abs (apvts.getRawParameterValue (ids[i])->load() - v[(size_t) i]) > 1.0e-6f)
                    {
                        p->beginChangeGesture();
                        p->setValueNotifyingHost (p->convertTo0to1 (v[(size_t) i]));
                        p->endChangeGesture();
                    }
        }
    };

    //==========================================================================
    // User presets: XML files in Audio Summoner/Presets/<Plugin>.
    struct UserPresets
    {
        juce::String plugin;

        juce::File folder() const
        {
            auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
           #if JUCE_MAC
            dir = dir.getChildFile ("Application Support");
           #endif
            return dir.getChildFile ("Audio Summoner").getChildFile ("Presets").getChildFile (plugin);
        }

        juce::StringArray list() const
        {
            juce::StringArray names;
            for (auto& f : folder().findChildFiles (juce::File::findFiles, false, "*.aspreset"))
                names.add (f.getFileNameWithoutExtension());
            names.sortNatural();
            return names;
        }

        static juce::String safeName (const juce::String& n)
        {
            return juce::File::createLegalFileName (n.trim()).substring (0, 60);
        }

        bool save (const juce::String& name, const ParamSet& ps) const
        {
            const auto n = safeName (name);
            if (n.isEmpty()) return false;
            juce::XmlElement x ("AudioSummonerPreset");
            x.setAttribute ("plugin", plugin);
            x.setAttribute ("name", n);
            const auto v = ps.values();
            for (int i = 0; i < ps.ids.size(); ++i)
            {
                auto* e = x.createNewChildElement ("param");
                e->setAttribute ("id", ps.ids[i]);
                e->setAttribute ("value", (double) v[(size_t) i]);
            }
            folder().createDirectory();
            return x.writeTo (folder().getChildFile (n + ".aspreset"));
        }

        bool load (const juce::String& name, const ParamSet& ps) const
        {
            auto x = juce::XmlDocument::parse (folder().getChildFile (safeName (name) + ".aspreset"));
            if (x == nullptr) return false;
            auto v = ps.values();
            for (const auto& d : ps.ifMissing)
                if (const int i = ps.ids.indexOf (d.first); i >= 0) v[(size_t) i] = d.second;
            for (auto* e : x->getChildWithTagNameIterator ("param"))
            {
                const int i = ps.ids.indexOf (e->getStringAttribute ("id"));
                if (i >= 0) v[(size_t) i] = (float) e->getDoubleAttribute ("value");
            }
            ps.set (v);
            return true;
        }

        bool remove (const juce::String& name) const { return folder().getChildFile (safeName (name) + ".aspreset").deleteFile(); }
    };

    // The extra items for a preset menu: your presets, save, delete, open the folder.
    // Item ids from 'firstId' up; call handleMenu() with the result.
    inline void addUserPresetItems (juce::PopupMenu& m, const UserPresets& up, const juce::String& current, int firstId)
    {
        const auto names = up.list();
        m.addSeparator();
        if (names.isEmpty()) m.addItem (firstId + 999, "Your presets: none yet", false);
        else
        {
            m.addSectionHeader ("YOUR PRESETS");
            for (int i = 0; i < names.size(); ++i) m.addItem (firstId + 10 + i, names[i], true, names[i] == current);
        }
        m.addSeparator();
        m.addItem (firstId + 1, "Save as new preset...");
        m.addItem (firstId + 2, "Delete \"" + current + "\"", current.isNotEmpty());
        m.addItem (firstId + 3, "Show preset folder");
    }

    // Returns true if the result was one of ours.
    inline bool handleMenu (int result, int firstId, juce::Component& owner, const UserPresets& up, const ParamSet& ps,
                            juce::String& current, std::function<void()> changed)
    {
        if (result < firstId) return false;
        const auto names = up.list();
        if (result >= firstId + 10 && result < firstId + 10 + names.size())
        {
            const auto n = names[result - firstId - 10];
            if (up.load (n, ps)) { current = n; if (changed) changed(); }
            return true;
        }
        if (result == firstId + 1)
        {
            auto* w = new juce::AlertWindow ("Save preset", "Name your preset.", juce::MessageBoxIconType::NoIcon, &owner);
            w->setLookAndFeel (&owner.getLookAndFeel());
            w->addTextEditor ("name", current.isNotEmpty() ? current : juce::String ("My preset"));
            w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create (
                [w, up, ps, &current, changed, safe = juce::Component::SafePointer<juce::Component> (&owner)] (int r)
                {
                    if (safe == nullptr || r != 1) return;
                    const auto n = UserPresets::safeName (w->getTextEditorContents ("name"));
                    if (n.isEmpty()) return;
                    if (up.save (n, ps)) { current = n; if (changed) changed(); }
                    else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                                 "The preset couldn't be written to " + up.folder().getFullPathName());
                }), true);
            return true;
        }
        if (result == firstId + 2 && current.isNotEmpty())
        {
            up.remove (current);
            current.clear();
            if (changed) changed();
            return true;
        }
        if (result == firstId + 3) { up.folder().createDirectory(); up.folder().startAsProcess(); return true; }
        return true;
    }

    //==========================================================================
    // Undo / Redo of what you do in the editor (host automation folds in
    // silently and is never undone). Call tick() from the editor's timer.
    class UndoTracker : private juce::MouseListener
    {
    public:
        UndoTracker (juce::Component& root, EditorState& st, ParamSet ps) : rootComp (root), state (st), params (std::move (ps))
        {
            rootComp.addMouseListener (this, true);
        }
        ~UndoTracker() override { rootComp.removeMouseListener (this); }

        void ignore (juce::Component* c) { ignored.push_back (c); }

        void tick()
        {
            auto cur = params.values();
            auto& snap = state.undoSnap;
            if (snap.size() != cur.size()) snap = cur;
            if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
            if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touchTicks = 30; return; }
            if (cur != snap)
            {
                if (touchTicks > 0)
                {
                    state.undoStack.push_back (snap);
                    if (state.undoStack.size() > 100) state.undoStack.erase (state.undoStack.begin());
                    state.redoStack.clear();
                }
                snap = cur;
            }
            if (touchTicks > 0) --touchTicks;
        }

        void step (bool back)
        {
            auto& from = back ? state.undoStack : state.redoStack;
            auto& to = back ? state.redoStack : state.undoStack;
            if (from.empty()) return;
            const auto target = from.back();
            from.pop_back();
            to.push_back (params.values());
            params.set (target);
            state.undoSnap = params.values();
            touchTicks = 0;
        }

        bool canUndo() const { return ! state.undoStack.empty(); }
        bool canRedo() const { return ! state.redoStack.empty(); }

        // Ctrl/Cmd+Z, Ctrl/Cmd+Shift+Z, Ctrl+Y
        bool key (const juce::KeyPress& k)
        {
            const auto m = k.getModifiers();
            if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) { step (! m.isShiftDown()); return true; }
            if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { step (false); return true; }
            return false;
        }

    private:
        void mouseDown (const juce::MouseEvent& e) override
        {
            for (auto* c : ignored) if (e.eventComponent == c) return;
            touchTicks = 30;
        }

        juce::Component& rootComp;
        EditorState& state;
        ParamSet params;
        std::vector<juce::Component*> ignored;
        int touchTicks = 0;
    };

    //==========================================================================
    // Small curved-arrow button (Undo / Redo) in any colour.
    class ArrowButton : public juce::Button
    {
    public:
        ArrowButton (bool redoArrow, std::function<juce::Colour()> accentFn, std::function<juce::Colour()> fillFn)
            : juce::Button (redoArrow ? "Redo" : "Undo"), redo (redoArrow), accent (std::move (accentFn)), fill (std::move (fillFn)) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const auto acc = accent();
            g.setColour (down ? acc.withAlpha (0.3f) : (over ? fill().brighter (0.1f) : fill()));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (acc.withAlpha (over ? 1.0f : 0.6f));
            g.drawRoundedRectangle (b, 4.0f, 1.0f);
            const auto c = b.getCentre();
            const float d = redo ? -1.0f : 1.0f;
            auto P = [&] (float x, float y) { return juce::Point<float> (c.x + d * x, c.y + y); };
            juce::Path arc;
            arc.startNewSubPath (P (-4.0f, -3.5f));
            arc.lineTo (P (1.5f, -3.5f));
            arc.quadraticTo (P (7.0f, -3.5f), P (7.0f, 1.5f));
            arc.quadraticTo (P (7.0f, 6.5f), P (1.5f, 6.5f));
            arc.lineTo (P (-3.0f, 6.5f));
            juce::Path head;
            head.addTriangle (P (-8.5f, -3.5f), P (-3.5f, -8.0f), P (-3.5f, 1.0f));
            g.setColour (acc.withAlpha (isEnabled() ? 1.0f : 0.3f));
            g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.fillPath (head);
        }
    private:
        bool redo;
        std::function<juce::Colour()> accent, fill;
    };

    //==========================================================================
    // The plugin window: the editor at its design size, scaled to whatever
    // size you drag the window to (fixed shape, 70 % .. 250 %).
    class ScaledWindow : public juce::AudioProcessorEditor
    {
    public:
        ScaledWindow (juce::AudioProcessor& p, std::unique_ptr<juce::Component> c, int designW, int designH, float& scaleRef)
            : juce::AudioProcessorEditor (&p), content (std::move (c)), dw (designW), dh (designH), scale (scaleRef)
        {
            const float sc = juce::jlimit (0.7f, 2.5f, scale);
            content->setBounds (0, 0, dw, dh);
            addAndMakeVisible (*content);
            setResizable (true, true);
            setResizeLimits ((int) (dw * 0.7f), (int) (dh * 0.7f), (int) (dw * 2.5f), (int) (dh * 2.5f));
            if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) dw / (double) dh);
            setSize (juce::roundToInt (dw * sc), juce::roundToInt (dh * sc));
            ready = true;
        }

        // Default off (2026-11-21): the standalones' windows lagged the whole DAW on the software renderer (SkRenderer.h). Set true right after
        // creating the window to ask for it anyway.
        bool softwareRenderer = false;

        // The renderer is asked for once per native window, here and never from resized(): a resizable window is resized all the time, and a
        // renderer switch can itself resize the window (a loop that would starve the host's UI thread).
        void parentHierarchyChanged() override
        {
            if (softwareRenderer)
                if (auto* peer = getPeer())
                    if (peer != styledPeer) { styledPeer = peer; sk::useSoftwareRenderer (*this); }
        }

        // The transform is only set when the scale really changed (a resize that only repeats the same size costs nothing).
        void resized() override
        {
            const float sc = (float) getWidth() / (float) dw;
            if (std::abs (sc - appliedScale) > 1.0e-4f)
            {
                appliedScale = sc;
                content->setTransform (juce::AffineTransform::scale (sc));
            }
            if (ready) scale = sc;
        }

        juce::Component& inner() { return *content; }

    private:
        std::unique_ptr<juce::Component> content;
        int dw, dh;
        float& scale;
        float appliedScale = -1.0f;
        juce::ComponentPeer* styledPeer = nullptr;
        bool ready = false;
    };

    // "More from Audio Summoner" link (hidden while storeUrl() is empty).
    class StoreLink : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit StoreLink (std::function<juce::Colour()> colourFn) : colour (std::move (colourFn))
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Opens the Audio Summoner store in your browser.");
            setVisible (juce::String (storeUrl()).isNotEmpty());
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (colour().withAlpha (isMouseOver() ? 1.0f : 0.75f));
            g.setFont (juce::FontOptions (11.0f * sk::kTextScale).withStyle ("Bold"));
            g.drawText ("More from Audio Summoner  >", getLocalBounds(), juce::Justification::centredRight, false);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent&) override { juce::URL (storeUrl()).launchInDefaultBrowser(); }
    private:
        std::function<juce::Colour()> colour;
    };
}
