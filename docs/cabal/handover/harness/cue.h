static void cue (std::unique_ptr<juce::AudioProcessorEditor>& ed, CabalProcessor& p, std::function<void (int)> run, juce::File out, juce::String what)
{
    auto* e = dynamic_cast<Editor*> (ed.get()); auto win = [&] () -> Window& { return e->inner(); };
    e->addToDesktop (0); e->setVisible (true);
    Hand hand { *e }; hand.audio = [&] { run (3); };
    auto settle = [&] (int ms) { const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < end) { hand.pump (30); run (3); win().tick(); } };
    int best = 0, bestN = -1;
    for (int i = 0; i < p.numPresets(); ++i) { p.applyPreset (i); int n = 0; for (int l = 0; l < 8; ++l) if (p.value (layerS (l, sEngine)) < kEngines) n += p.value (layerS (l, sDelay)) > 0.01f ? 3 : 1; if (n > bestN) { bestN = n; best = i; } }
    p.applyPreset (best); std::printf ("preset %d %s score %d\n", best, p.presetName (best).toRawUTF8(), bestN);
    e->theme (true); settle (2500);
    save (win(), out.getChildFile (what == "first" ? "main_first.png" : "main_light.png"), 1.5f); faults (win(), "main light");
    e->theme (false); settle (1500); save (win(), out.getChildFile ("main_dark.png"), 1.5f);
}
