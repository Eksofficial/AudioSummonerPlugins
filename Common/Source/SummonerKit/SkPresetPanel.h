#pragma once

// The preset list as one panel of a fixed size: 640 x 720, two columns, large names (Pillars keep their own grouped menu).
// A window builds its juce::PopupMenu as before and hands it to sk::presetPanel::show() instead of showMenuAsync(): section headers,
// ticks, sigils and the result numbers are the menu's own. What follows the last separator (Save, Delete, Show folder...) stands in a
// row along the bottom. Plain JUCE, so the plugins without the kit use it too.

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace sk::presetPanel
{
    constexpr int kW = 640, kH = 720, kHead = 48, kRow = 32, kPad = 6;
    constexpr float kText = 21.0f;

    class Panel : public juce::Component, private juce::ComponentListener, private juce::Timer
    {
    public:
        struct Entry
        {
            juce::String text;
            int id = 0;
            bool ticked = false, enabled = true;
            std::unique_ptr<juce::Drawable> image;
            std::shared_ptr<juce::PopupMenu> sub;   // a "Delete..." list in the footer opens as its own menu
        };
        struct Section { juce::String title; std::vector<Entry> entries; };

        Panel (const juce::PopupMenu& menu, juce::Component& t, std::function<void (int)> then, juce::LookAndFeel* look)
            : target (&t), done (std::move (then))
        {
            if (auto* ed = t.findParentComponentOfClass<juce::AudioProcessorEditor>()) title = ed->processor.getName() + " presets";
            else title = "Presets";
            // the look is copied now: the window's LookAndFeel may be gone before this panel is
            auto& lnf = look != nullptr ? *look : t.getLookAndFeel();
            back = juce::Image (juce::Image::ARGB, kW, kH, true);
            { juce::Graphics g (back); lnf.drawPopupMenuBackground (g, kW, kH); }
            ink = lnf.findColour (juce::PopupMenu::textColourId);
            headInk = lnf.findColour (juce::PopupMenu::headerTextColourId);
            hiBack = lnf.findColour (juce::PopupMenu::highlightedBackgroundColourId);
            hiInk = lnf.findColour (juce::PopupMenu::highlightedTextColourId);
            font = lnf.getPopupMenuFont().withHeight (kText);
            // a look that never set a heading colour would write it pale on a pale ground
            const auto ground = back.getPixelAt (kW / 2, kH / 2).getPerceivedBrightness();
            if (std::abs (headInk.getPerceivedBrightness() - ground) < 0.3f) headInk = ink;

            read (menu);
            build();
            setWantsKeyboardFocus (true);
            t.addComponentListener (this);
        }

        ~Panel() override
        {
            if (target != nullptr) target->removeComponentListener (this);
        }

        void open()
        {
            if (target == nullptr) return;
            // the host's and the screen's scaling, not the plugin window's own size: the panel is the same size everywhere
            float sc = 1.0f;
            if (auto* ed = target->findParentComponentOfClass<juce::AudioProcessorEditor>())
                sc = juce::Component::getApproximateScaleFactorForComponent (ed);
            const auto at = target->getScreenBounds();
            const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (at);
            const auto user = display != nullptr ? display->userArea : at.withSizeKeepingCentre (1600, 1000);
            sc = juce::jlimit (0.5f, 3.0f, juce::jmin (sc, (float) (user.getWidth() - 8) / (float) kW));
            const int h = juce::jmin (kH, juce::roundToInt ((float) (user.getHeight() - 8) / sc));   // a low screen: shorter, and the list scrolls
            const int sw = juce::roundToInt ((float) kW * sc), sh = juce::roundToInt ((float) h * sc);
            int x = at.getCentreX() - sw / 2, y = at.getBottom() + 2;
            if (y + sh > user.getBottom()) y = at.getY() - sh - 2 >= user.getY() ? at.getY() - sh - 2 : user.getBottom() - sh;
            x = juce::jlimit (user.getX(), juce::jmax (user.getX(), user.getRight() - sw), x);
            y = juce::jmax (user.getY(), y);

            setTransform (juce::AffineTransform::scale (sc));
            setSize (kW, h);
            setTopLeftPosition (juce::roundToInt ((float) x / sc), juce::roundToInt ((float) y / sc));
            setAlwaysOnTop (true);
            addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowHasDropShadow);
            setVisible (true);
            enterModalState (true);
            if (tickedY >= 0) view.setViewPosition (0, juce::jmax (0, tickedY - view.getHeight() / 2));
            startTimerHz (30);
        }

        void paint (juce::Graphics& g) override
        {
            g.drawImageAt (back, 0, 0);
            g.setColour (headInk);
            g.setFont (font.withHeight (kText + 3.0f));
            g.drawText (title, 20, 0, getWidth() - 40, kHead, juce::Justification::centredLeft, true);
            g.setColour (ink.withAlpha (0.18f));
            g.fillRect (1, kHead - 1, getWidth() - 2, 1);
            if (footH > 0) g.fillRect (1, getHeight() - footH, getWidth() - 2, 1);
            g.drawRect (getLocalBounds(), 1);
        }

        void resized() override
        {
            view.setBounds (0, kHead, getWidth(), getHeight() - kHead - footH);
            for (auto& f : feet) f->setBounds (f->place.translated (0, getHeight() - footH));
        }

        void inputAttemptWhenModal() override { close (0); }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (k == juce::KeyPress::escapeKey) { close (0); return true; }
            return false;
        }

    private:
        struct Item : public juce::Component
        {
            Item (Panel& p, Entry& en) : owner (p), e (en) { setRepaintsOnMouseActivity (true); }
            void paint (juce::Graphics& g) override
            {
                auto r = getLocalBounds().toFloat();
                const bool over = e.enabled && isMouseOver();
                if (over || e.ticked) { g.setColour (owner.hiBack.withMultipliedAlpha (over ? 1.0f : 0.6f)); g.fillRoundedRectangle (r.reduced (1.0f), 4.0f); }
                r.removeFromLeft (8.0f);
                const auto icon = r.removeFromLeft (24.0f).withSizeKeepingCentre (22.0f, 22.0f);
                if (e.image != nullptr) e.image->drawWithin (g, icon, juce::RectanglePlacement::centred, e.enabled ? 1.0f : 0.4f);
                else if (e.ticked) { g.setColour (owner.headInk); g.fillEllipse (icon.withSizeKeepingCentre (7.0f, 7.0f)); }
                r.removeFromLeft (7.0f);
                g.setColour ((over || e.ticked ? owner.hiInk : owner.ink).withMultipliedAlpha (e.enabled ? 1.0f : 0.5f));
                g.setFont (owner.font);
                g.drawFittedText (e.text, r.withTrimmedRight (4.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            }
            void mouseUp (const juce::MouseEvent& m) override
            {
                if (! e.enabled || ! getLocalBounds().contains (m.getPosition())) return;
                if (e.sub != nullptr)
                {
                    e.sub->showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (&owner),
                                          [safe = juce::Component::SafePointer<Panel> (&owner)] (int r) { if (safe != nullptr && r > 0) safe->close (r); });
                    return;
                }
                owner.close (e.id);
            }
            Panel& owner;
            Entry& e;
            juce::Rectangle<int> place;
        };

        struct Heading : public juce::Component
        {
            Heading (Panel& p, juce::String t) : owner (p), text (std::move (t)) { setInterceptsMouseClicks (false, false); }
            void paint (juce::Graphics& g) override
            {
                g.setColour (owner.headInk);
                g.setFont (owner.font.withHeight (kText - 1.0f).boldened());
                g.drawText (text, getLocalBounds().withTrimmedLeft (10), juce::Justification::centredLeft, true);
            }
            Panel& owner;
            juce::String text;
        };

        static bool isDelete (const juce::String& s) { return s.startsWithIgnoreCase ("Delete"); }

        void read (const juce::PopupMenu& menu)
        {
            // the actions: everything after the last separator that has something after it
            int last = -1, n = 0;
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next(); ++n)
                if (it.getItem().isSeparator) last = n;
            int i = 0;
            sections.push_back ({});
            for (juce::PopupMenu::MenuItemIterator it (menu); it.next(); ++i)
            {
                auto& item = it.getItem();
                if (item.isSeparator) continue;
                if (last >= 0 && i > last)
                {
                    if (item.subMenu != nullptr) { Entry e; e.text = item.text + "..."; e.enabled = item.isEnabled; e.sub = std::make_shared<juce::PopupMenu> (*item.subMenu); actions.push_back (std::move (e)); }
                    else if (item.isEnabled) actions.push_back (entry (item));   // (a greyed Delete "" says nothing)
                }
                else if (item.isSectionHeader) sections.push_back ({ item.text, {} });
                else if (item.subMenu != nullptr && isDelete (item.text))
                {
                    Entry e; e.text = item.text + "..."; e.enabled = item.isEnabled; e.sub = std::make_shared<juce::PopupMenu> (*item.subMenu);
                    actions.push_back (std::move (e));
                }
                else if (item.subMenu != nullptr)
                {
                    sections.push_back ({ item.text, {} });
                    readSub (*item.subMenu);
                    sections.push_back ({});
                }
                else sections.back().entries.push_back (entry (item));
            }
            sections.erase (std::remove_if (sections.begin(), sections.end(), [] (const Section& s) { return s.title.isEmpty() && s.entries.empty(); }), sections.end());
            // one list called "Presets" or "Factory" says nothing the panel's own heading does not
            if (sections.size() == 1 && ! sections[0].entries.empty()) sections[0].title.clear();
        }

        void readSub (const juce::PopupMenu& m)
        {
            for (juce::PopupMenu::MenuItemIterator it (m); it.next();)
            {
                auto& item = it.getItem();
                if (item.isSeparator) continue;
                if (item.isSectionHeader) { if (sections.back().entries.empty()) sections.back().title = item.text; else sections.push_back ({ item.text, {} }); }
                else if (item.subMenu != nullptr) { sections.push_back ({ item.text, {} }); readSub (*item.subMenu); sections.push_back ({}); }
                else sections.back().entries.push_back (entry (item));
            }
        }

        static Entry entry (const juce::PopupMenu::Item& item)
        {
            Entry e;
            e.text = item.text; e.id = item.itemID; e.ticked = item.isTicked; e.enabled = item.isEnabled;
            if (item.image != nullptr) e.image = item.image->createCopy();
            return e;
        }

        void build()
        {
            const int colW = (kW - kPad * 2) / 2;
            int y = kPad;
            for (auto& s : sections)
            {
                if (s.title.isNotEmpty())
                {
                    auto h = std::make_unique<Heading> (*this, s.title);
                    h->setBounds (kPad, y, kW - kPad * 2, kRow);
                    list.addAndMakeVisible (*h);
                    heads.push_back (std::move (h));
                    y += kRow;
                }
                // down the left column, then down the right
                const int n = (int) s.entries.size(), rows = (n + 1) / 2;
                for (int i = 0; i < n; ++i)
                {
                    auto c = std::make_unique<Item> (*this, s.entries[(size_t) i]);
                    c->setBounds (kPad + (i / juce::jmax (1, rows)) * colW, y + (i % juce::jmax (1, rows)) * kRow, colW, kRow);
                    if (s.entries[(size_t) i].ticked) tickedY = c->getY();
                    list.addAndMakeVisible (*c);
                    items.push_back (std::move (c));
                }
                y += rows * kRow;
            }
            list.setSize (kW - 12, y + kPad);
            view.setViewedComponent (&list, false);
            view.setScrollBarsShown (true, false);
            view.setScrollBarThickness (10);
            addAndMakeVisible (view);

            // the footer: the actions in a row, wrapping when they do not fit
            int x = kPad, row = 0;
            for (auto& a : actions)
            {
                auto c = std::make_unique<Item> (*this, a);
                const int w = juce::jlimit (120, kW - kPad * 2, juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, a.text)) + 52);
                if (x > kPad && x + w > kW - kPad) { x = kPad; ++row; }
                c->place = { x, 8 + row * (kRow + 2), w, kRow };
                x += w + 6;
                addAndMakeVisible (*c);
                feet.push_back (std::move (c));
            }
            footH = actions.empty() ? 0 : 16 + (row + 1) * (kRow + 2);
        }

        void close (int result)
        {
            if (closed) return;
            closed = true;
            stopTimer();
            exitModalState (0);
            setVisible (false);
            juce::Component::SafePointer<juce::Component> stillThere (target);
            juce::MessageManager::callAsync ([self = juce::Component::SafePointer<Panel> (this), stillThere, then = done, result]
            {
                delete self.getComponent();
                if (result > 0 && stillThere != nullptr && then) then (result);
            });
        }

        void componentBeingDeleted (juce::Component& c) override
        {
            c.removeComponentListener (this);
            target = nullptr;   // the plugin window is closing
            delete this;
        }

        void timerCallback() override
        {
            const bool front = juce::Process::isForegroundProcess();
            wasFront = wasFront || front;
            // a press outside the panel that never reaches us (on the host's own windows) closes it too; the press that opened it does not count
            const bool down = juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown();
            const bool outside = down && released && ! getScreenBounds().contains (juce::Desktop::getMousePosition());
            released = released || ! down;
            if (target == nullptr || ! target->isShowing() || (wasFront && ! front) || outside) close (0);
        }

        juce::Component* target = nullptr;
        juce::String title;
        std::function<void (int)> done;
        juce::Image back;
        juce::Colour ink, headInk, hiBack, hiInk;
        juce::Font font { juce::FontOptions {} };
        std::vector<Section> sections;
        std::vector<Entry> actions;
        juce::Viewport view;
        juce::Component list;
        std::vector<std::unique_ptr<Heading>> heads;
        std::vector<std::unique_ptr<Item>> items, feet;
        int footH = 0, tickedY = -1;
        bool closed = false, wasFront = false, released = false;

        JUCE_DECLARE_NON_COPYABLE (Panel)
    };

    // `then` gets the chosen item's number; nothing is called when the panel is dismissed or the window has gone
    // `look` is for a selector whose menu is drawn in another LookAndFeel than its own
    inline void show (const juce::PopupMenu& menu, juce::Component& target, std::function<void (int)> then, juce::LookAndFeel* look = nullptr)
    {
        (new Panel (menu, target, std::move (then), look))->open();
    }
}
