// Renders a plugin's real editor to PNG via an offscreen component snapshot.
// usage: uishot_<Name> <out_dir> [preset_index ...]
#include UISHOT_PROC_H
#include <iostream>

// screenshots for the website show the licensed look: no 'UNLICENSED' button (only kit plugins have the flag)
template <class P> auto markLicensed (P& p, int) -> decltype (p.licensed.store (true), void()) { p.licensed.store (true); }
template <class P> void markLicensed (P&, long) {}

static void hideUnlicensed (juce::Component& c)   // website shots show the licensed look: hide the 'UNLICENSED' button
{
    for (auto* ch : c.getChildren())
    {
        if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (ch))   // the licence button is the one whose tooltip says the copy isn't activated
            if (t->getTooltip().startsWith ("This copy isn't activated")) ch->setVisible (false);
        hideUnlicensed (*ch);
    }
}

static void shot (juce::AudioProcessor& p, const juce::File& out, const juce::String& tag)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    if (ed == nullptr) { std::cerr << "no editor\n"; return; }
    ed->setVisible (true);
    // let timers / first paints run
    juce::MessageManager::getInstance()->runDispatchLoopUntil (250);
    hideUnlicensed (*ed);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    auto f = out.getChildFile (juce::String (UISHOT_NAME) + tag + ".png");
    juce::FileOutputStream os (f);
    os.setPosition (0); os.truncate();
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << f.getFullPathName() << "  " << ed->getWidth() << "x" << ed->getHeight() << "\n";
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File out = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    UISHOT_PROC proc;
    markLicensed (proc, 0);
    shot (proc, out, "");
    for (int i = 2; i < argc; ++i)
    {
        const int idx = juce::String (argv[i]).getIntValue();
        proc.setCurrentProgram (idx);
        shot (proc, out, "_preset" + juce::String (idx));
    }
    return 0;
}
