#pragma once

// Hover help on demand, shared by every Audio Summoner plugin.
//
// Tooltips stay hidden until you click the little "?" next to the presets.
// The choice is remembered for all Audio Summoner plugins on this computer
// (%APPDATA%\Audio Summoner\Settings.xml, or Application Support on macOS).
//
//   sk::help::TooltipWindow tooltips { this, 650 };   // instead of juce::TooltipWindow
//   sk::help::Button helpButton;                      // put it next to the preset bar

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace sk::help
{
    inline juce::File settingsFile()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");
       #endif
        return dir.getChildFile ("Audio Summoner").getChildFile ("Settings.xml");
    }

    // The shared on/off state. Open windows of this plugin follow each other;
    // other plugins pick the choice up the next time their window opens.
    struct State : juce::ChangeBroadcaster
    {
        bool on = false;

        static State& get() { static State s; return s; }

        void reload()
        {
            bool v = false;
            if (auto xml = juce::XmlDocument::parse (settingsFile()))
                v = xml->getBoolAttribute ("hoverHelp", false);
            if (v != on) { on = v; sendChangeMessage(); }
        }

        void set (bool v)
        {
            if (v == on) return;
            on = v;
            auto f = settingsFile();
            std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (f));
            if (xml == nullptr) xml = std::make_unique<juce::XmlElement> ("AudioSummoner");
            xml->setAttribute ("hoverHelp", v);
            f.getParentDirectory().createDirectory();
            xml->writeTo (f);
            sendChangeMessage();
        }
    };

    inline bool enabled() { return State::get().on; }

    //==========================================================================
    // The "?" switch.
    class Button : public juce::Button, private juce::ChangeListener
    {
    public:
        // Colours come from the plugin's own palette (asked at paint time, so
        // they follow the style switch).
        std::function<juce::Colour()> accent = [] { return juce::Colour (0xffd9622e); };
        std::function<juce::Colour()> ink    = [] { return juce::Colour (0xffe8dfcd); };
        std::function<juce::Colour()> edge   = [] { return juce::Colour (0xff3a2a26); };
        std::function<juce::Colour()> fill   = [] { return juce::Colour (0xff120d0f); };

        Button() : juce::Button ("Help")
        {
            State::get().reload();
            State::get().addChangeListener (this);
            onClick = [] { State::get().set (! State::get().on); };
            refresh();
        }
        ~Button() override { State::get().removeChangeListener (this); }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const bool on = enabled();
            const float d = (float) juce::jmin (getWidth(), getHeight()) - 2.0f;
            const auto r = juce::Rectangle<float> (d, d).withCentre (getLocalBounds().toFloat().getCentre());
            g.setColour (on ? accent() : (down ? accent().withAlpha (0.3f) : fill()));
            g.fillEllipse (r);
            g.setColour (on ? accent() : (over ? accent() : edge()));
            g.drawEllipse (r, 1.2f);
            g.setColour (on ? fill() : (over ? ink() : ink().withAlpha (0.75f)));
            g.setFont (juce::Font (juce::FontOptions (d * 0.66f, juce::Font::bold)));
            g.drawText ("?", r.translated (0.0f, 0.5f), juce::Justification::centred, false);
        }

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

        void refresh()
        {
            setTooltip (enabled() ? "Help is on: hover over anything to see what it does. Click to hide the tips."
                                  : "Help: click, then hover over anything to see what it does.");
            repaint();
        }
    };

    //==========================================================================
    // A tooltip window that stays quiet while help is off (except for the "?"
    // itself, so you can find out what it does).
    class TooltipWindow : public juce::TooltipWindow
    {
    public:
        TooltipWindow (juce::Component* parent, int delayMs) : juce::TooltipWindow (parent, delayMs) { setOpaque (false); }   // see SoftTip

        juce::String getTipFor (juce::Component& c) override
        {
            if (! enabled() && dynamic_cast<Button*> (&c) == nullptr)
                return {};
            auto tip = juce::TooltipWindow::getTipFor (c);
            if (tip.isNotEmpty()) toFront (false);   // a dial or row painted after the tip must not draw over it (seen on Slumber)
            return tip;
        }
    };
}
