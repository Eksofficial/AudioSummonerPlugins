static void cue (std::unique_ptr<juce::AudioProcessorEditor>& ed, CabalProcessor& p, std::function<void (int)> run, juce::File out, juce::String what)
{
    auto* e = dynamic_cast<Editor*> (ed.get()); auto win = [&] () -> Window& { return e->inner(); };
    e->addToDesktop (0); e->setVisible (true);
    Hand hand { *e }; hand.audio = [&] { run (3); };
    auto settle = [&] (int ms) { const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < end) { hand.pump (30); run (3); win().tick(); } };
    auto wait = [&] (const char* w, std::function<bool()> ok, int most) { const auto t0 = juce::Time::getMillisecondCounter(); while (! ok() && juce::Time::getMillisecondCounter() - t0 < (juce::uint32) most) settle (200); std::printf ("%s: %s after %.1f s\n", w, ok() ? "ready" : "NOT ready", (juce::Time::getMillisecondCounter() - t0) / 1000.0); };
    const bool lightMode = ! what.contains ("dark"); textCheck = check;
    auto shot = [&] (juce::String n, bool chk = true) { words.clear(); n = n.replaceCharacters (" /?", "___"); if (! lightMode) n << "-dark"; save (win(), out.getChildFile (n + ".png"), 1.5f); for (auto& s : words) std::printf ("  WORD %s: %s\n", n.toRawUTF8(), s.toRawUTF8()); if (chk) faults (win(), n); std::fflush (stdout); };
    int best = 0, bestN = -1;
    for (int i = 0; i < p.numPresets(); ++i) { p.applyPreset (i); int n = 0; for (int l = 0; l < 8; ++l) if (p.value (layerS (l, sEngine)) < kEngines) n += p.value (layerS (l, sDelay)) > 0.01f ? 3 : 1; if (n > bestN) { bestN = n; best = i; } }
    p.applyPreset (best); std::printf ("preset %d %s of %d\n", best, p.presetName (best).toRawUTF8(), p.numPresets());
    e->theme (lightMode); settle (500);
    auto H = [&] () -> Host& { return win().h; };
    auto tabs = [&] (int pg, juce::String pn, juce::String only = {}) { win().go (pg); settle (900); for (size_t k = 0; k < win().page[(size_t) pg]->parts.size(); ++k) { auto* q = dynamic_cast<Panel*> (win().page[(size_t) pg]->parts[k].get()); if (q == nullptr || q->tabs.size() < 2) continue; const int was = q->cur, n = (int) q->tabs.size(); for (int t = 0; t < n; ++t) { q = dynamic_cast<Panel*> (win().page[(size_t) pg]->parts[k].get()); q->open (t); settle (450); shot (pn + "-p" + juce::String ((int) k) + "-" + juce::String (t) + "-" + q->tabs[(size_t) t].name); } q = dynamic_cast<Panel*> (win().page[(size_t) pg]->parts[k].get()); q->open (was); settle (200); } };
    auto menu = [&] (const char* n, P2 at, int but) { hand.click (at, 0, but); settle (400); if (! Hand::menuUp()) std::printf ("NO MENU %s\n", n); shot (n); hand.shut(); settle (200); };
    auto drawer = [&] (int d) { p.desk.drawer = d; H().remake(); settle (400); };
    if (what.contains ("play")) { p.desk.loop = true; p.playGesture (true); settle (500); }
    const char* const pn[] = { "spirits", "ties", "crypt", "forces", "rites", "grimoire" };
    for (int i = 0; i < 6; ++i) if (what.contains (pn[i])) tabs (i, pn[i]);
    if (what.contains ("tied")) { int tb = 0, tn = -1; auto nTies = [&] { int n = 0; for (auto& t : H().st().tie) n += t.used(); return n; }; for (int i = 0; i < p.numPresets(); ++i) { p.applyPreset (i); if (nTies() > tn) { tn = nTies(); tb = i; } } p.applyPreset (tb); settle (400); for (int t = 0; t < kTies; ++t) if (H().st().tie[(size_t) t].used()) { H().look (0, t); break; } std::printf ("tied %s %d\n", p.presetName (tb).toRawUTF8(), tn); p.playGesture (true); settle (400); tabs (1, "tied"); win().go (0); settle (600); shot ("tied-spirits"); win().go (kMain); settle (600); shot ("tied-main"); win().go (5); H().edit ([] (State& s) { s.lockGroups = 5; }); auto* q = dynamic_cast<Panel*> (win().page[5]->parts[2].get()); q->open (4); settle (400); shot ("tied-locked"); win().go (kMain); }
    if (what.contains ("inside")) { p.desk.toy = 0; win().go (0); for (int en = 0; en < kEngines; ++en) { H().setEngine (0, en); H().look (0, 0); settle (700); if (p.gestureReady()) p.playGesture (true); settle (600); shot ("inside-" + juce::String (en)); } }
    if (what.contains ("graphs")) { p.desk.fxToy = 0; win().go (2); p.playGesture (true); tabs (2, "graph"); }
#if CABAL_FX
    if (what.contains ("input")) { p.playGesture (true); win().go (0); H().lookInput(); settle (900); for (int t = 0; t < 3; ++t) { Panel* sp = nullptr; for (auto& c : win().page[0]->parts) if ((sp = dynamic_cast<Panel*> (c.get()))) break; sp->open (t); settle (500); shot ("input-" + juce::String (t)); } }
#endif
    if (what.contains ("engines")) { win().go (0); for (int en = 0; en <= kEngines; ++en) { H().setEngine (0, en); H().look (0, 0); settle (700); auto* q = dynamic_cast<Page*> (win().page[0].get()); Panel* sp = nullptr; for (auto& c : q->parts) if ((sp = dynamic_cast<Panel*> (c.get()))) break; for (int t = 0; t < (int) sp->tabs.size(); ++t) { sp->open (t); if (p.gestureReady()) p.playGesture (true); settle (500); shot ("engine-" + juce::String (en) + "-" + juce::String (t) + "-" + sp->tabs[(size_t) t].name); } sp->open (0); win().go (kMain); settle (400); shot ("main-engine-" + juce::String (en)); win().go (0); } p.applyPreset (best); settle (400); }
    if (what.contains ("sheets"))
    {
        win().go (kMain); settle (500);
        for (int d = 1; d <= 5; ++d) { drawer (d); shot ("pop-" + juce::String (d)); } drawer (0);
        for (int k = 0; k < 2; ++k) { const char* n = k == 0 ? "sheet-help" : "sheet-presets"; if (k == 0) { hand.click ({ 1140, 62 }); win().help(); } else hand.click ({ 329, 25 }); settle (500); if (! win().picker) std::printf ("FAULT no %s\n", n); shot (n); hand.key (juce::KeyPress::escapeKey); settle (300); if (win().picker) { std::printf ("FAULT %s: Escape did not close\n", n); win().picker.reset(); } }
        menu ("menu-gear", { 1249, 32 }, Hand::L); menu ("menu-knob", { 565, 520 }, Hand::Rt);
        hand.click ({ 852, 85 }); settle (500); shot ("sheet-keys"); hand.click ({ 852, 85 }); settle (300); if (win().picker) std::printf ("FAULT keys did not close\n");
        openRender (H()); settle (500); for (int t = 0; t < 6; ++t) { auto* q = dynamic_cast<Panel*> (win().picker.get()); if (! q) { std::printf ("FAULT no render sheet\n"); break; } q->open (t); settle (300); shot ("sheet-render-" + juce::String (t) + "-" + q->tabs[(size_t) t].name); }
        if (auto* q = dynamic_cast<Panel*> (win().picker.get())) { q->open (0); settle (200); hand.click ({ 324 + 98, 120 + 339 }); wait ("bounce", [&] { return ! p.shop().bounce.working && ! p.shop().bounce.files.empty(); }, 60000); settle (300); shot ("sheet-render-done"); hand.click ({ 324 + 540, 120 + 339 }); settle (1500); std::printf ("STATUS %s\n", H().status.toRawUTF8()); hand.click ({ 324 + 631 - 19, 120 + 46 }); settle (300); if (win().picker) std::printf ("FAULT render did not close\n"); }
        openCapture (H()); settle (500); for (int t = 0; t < 2; ++t) { dynamic_cast<Panel&> (*win().picker).open (t); settle (300); shot ("sheet-capture-" + juce::String (t)); } hand.key (juce::KeyPress::escapeKey); settle (300); if (win().picker) std::printf ("FAULT capture: Escape did not close\n");
        openSurround (H()); settle (500); if (auto* q = dynamic_cast<Panel*> (win().picker.get())) for (int t = 0; t < (int) q->tabs.size(); ++t) { q->open (t); settle (400); shot ("sheet-surround-" + juce::String (t)); } closeSheet (H()); settle (300);
        hand.click ({ 1112, 85 }); settle (500); shot ("sheet-compose"); closeSheet (H()); settle (300);
        hand.click ({ 560, 470 }); settle (500); shot ("sheet-engine-picker"); hand.key (juce::KeyPress::escapeKey); settle (300); if (win().picker) std::printf ("FAULT picker: Escape did not close\n");
        hand.click ({ 818, 470 }); settle (500); { auto* m = juce::Component::getCurrentlyModalComponent(); if (m) { const auto b = win().getLocalArea (m, m->getLocalBounds()); std::printf ("module menu %s\n", b.toString().toRawUTF8()); hand.click ({ (float) b.getCentreX(), (float) b.getBottom() - 12 }); settle (500); shot ("sheet-module-save"); if (! win().picker) std::printf ("FAULT no module save sheet\n"); hand.type ("My Source"); settle (500); shot ("sheet-module-saved"); closeSheet (H()); settle (300); } }
        hand.click ({ 54, 85 }); settle (700); shot ("sheet-preset-save"); win().go (kMain); settle (300);
        win().setTall (true); settle (700); shot ("main-tall"); openEnginePicker (H(), win(), 0); settle (300); shot ("tall-picker"); win().picker.reset(); openKeys (H()); settle (300); shot ("tall-keys"); win().picker.reset(); for (int i = 0; i < 6; ++i) { win().go (i); settle (500); shot (juce::String ("tall-") + pn[i]); } win().go (kMain); win().setTall (false); settle (500);
    }
    if (what.contains ("menus"))
    {
        win().go (kMain); settle (500); drawer (1); menu ("menu-fx", { 93, 465 }, Hand::Rt); drawer (0); menu ("menu-source", { 818, 470 }, Hand::L); menu ("menu-model", { 722, 470 }, Hand::L); drawer (3); menu ("menu-lock", { 994, 473 }, Hand::L); drawer (4); menu ("menu-format", { 866, 562 }, Hand::L); menu ("menu-folder", { 896, 618 }, Hand::L); drawer (0); menu ("menu-shape", { 260, 142 }, Hand::Rt); menu ("menu-fps", { 60, 110 }, Hand::L); drawer (2); menu ("menu-macro", { 395, 528 }, Hand::Rt); drawer (0); menu ("menu-epic", { 1006, 520 }, Hand::Rt);
    }
    if (what.contains ("export"))
    {
        win().go (kMain); drawer (3); hand.click ({ 520, 679 }); settle (300); wait ("takes", [&] { return p.shop().setCount > 0 && p.shop().setLeft == 0; }, 200000); settle (500); shot ("main"); menu ("menu-take", { 555, 537 }, Hand::Rt); drawer (4);
        auto& f = p.shop().format; std::printf ("wwise %d fmod %d hit %d\n", f.wwise, f.fmod, f.hitMark); if (! f.wwise) hand.click ({ 857, 590 }); if (! f.fmod) hand.click ({ 932, 590 }); if (! f.hitMark) hand.click ({ 1007, 590 }); settle (300); std::printf ("wwise %d fmod %d hit %d\n", f.wwise, f.fmod, f.hitMark);
        hand.click ({ 922, 670 }); settle (2500); std::printf ("STATUS %s\n", H().status.toRawUTF8()); shot ("main-exported"); drawer (0);
        win().go (5); if (auto* q = dynamic_cast<Panel*> (win().page[5]->parts[1].get())) q->open (3); settle (600); shot ("grimoire-variations"); win().go (kMain);
    }
    if (what.contains ("focus"))
    {
        win().go (kMain); drawer (1); static const int at[10] = { xDrive, xTransient, xComp, xDelay, xAfter, xChorus, xEq, xTape, xGrain, xReverb };
        for (int i = 0; i < 10; ++i) { const float x = 93.0f + 124.0f * (float) (i % 5), y = 465.0f + 33.0f * (float) (i / 5); const bool was = H().on (fxOn (at[i])); hand.click ({ x, y }); settle (500); if (H().focusFx != at[i]) std::printf ("FAULT effect %d did not open\n", i); if (H().on (fxOn (at[i])) != was) std::printf ("FAULT opening %d switched it\n", i); shot ("focus-fx-" + juce::String (i)); }
        { const bool was = H().on (fxOn (xDrive)); hand.click ({ 49, 465 }); settle (400); if (H().on (fxOn (xDrive)) == was) std::printf ("FAULT the picture did not switch it\n"); hand.click ({ 49, 465 }); settle (400); }
        drawer (0); hand.click ({ 110, 182 }); settle (500); if (H().focusFx >= 0 || H().layer != 1) std::printf ("FAULT tile 2: layer %d fx %d\n", H().layer, H().focusFx); shot ("focus-layer2");
        shot ("main-cards"); hand.click ({ 996, 752 }); settle (900); if (H().page != 3) std::printf ("FAULT the Forces card did not open it (%d)\n", H().page); shot ("pop-forces"); win().go (kMain); settle (300); win().go (2); settle (900); shot ("pop-crypt"); win().go (1); settle (900); shot ("pop-ties"); win().go (4); settle (900); shot ("pop-rites"); win().go (kMain); settle (500);
        H().change (fxS (xComp, vB), 1); H().change (fxOn (xComp), 1); H().focusFx = xComp; H().p.desk.drawer = 1; H().remake(); settle (600); shot ("focus-3bands"); H().goTo (2); settle (300); { int k = 0; for (auto& c : win().page[2]->parts) if (auto* q = dynamic_cast<Panel*> (c.get())) { if (k == 1) q->open (xComp); ++k; } } settle (600); shot ("crypt-3bands"); H().goTo (kMain); H().change (fxS (xComp, vB), 0); H().p.desk.drawer = 0; H().remake(); settle (400);
        H().setEngine (1, eEmpty); settle (500); shot ("focus-empty"); win().step (true); settle (300);
        p.applyPreset (best); H().look (1, 0); H().remake(); settle (500); p.desk.toy = 0; H().remake(); p.playGesture (true); settle (600); shot ("focus-inside"); p.desk.toy = 1; H().remake(); settle (400);
        { int c = -1; for (int i = 0; i < kRows; ++i) if (const auto& r = H().st().row[(size_t) i]; r.used() && r.dest >= layerP (1, 0) && r.dest < layerP (1, 6)) c = r.dest - layerP (1, 0); if (c < 0) { H().connect (mLfo1, layerP (1, 0)); H().connect (mEnv1 + 1, layerP (1, 0)); c = 0; H().remake(); settle (400); } else { H().connect (mLfo1, layerP (1, c)); H().remake(); settle (400); }
          const P2 at_ (566.0f + 99.3f * (float) (c % 4), 578.0f + 93.0f * (float) (c / 4)); hand.move (at_); settle (700); shot ("focus-routes"); hand.move ({ 20, 20 }); settle (700); }
        hand.click ({ 329, 25 }); settle (500); { auto* q = dynamic_cast<Panel*> (win().picker.get()); if (! q) std::printf ("FAULT no browser\n"); else { const int was = p.getPresetIndex(); hand.click ({ 217 + 174 + 120, 58 + 78 + 40 }); bool heard = false; for (int t = 0; t < 20; ++t) { settle (60); heard |= p.gestureRunning(); } if (p.getPresetIndex() == was) std::printf ("FAULT a click loaded nothing\n"); if (! heard) std::printf ("FAULT the preset was not played (asked at %.0f)\n", H().auditionAt); hand.click ({ 217 + 174 + 12, 58 + 78 + 40 }); settle (400); hand.click ({ 217 + 89, 58 + 78 + 45 }); settle (500); shot ("browser-favourites"); hand.click ({ 217 + 174 + 12, 58 + 78 + 14 }); settle (400); hand.click ({ 217 + 89, 58 + 78 + 14 }); settle (400); } win().picker.reset(); }
    }
    if (what.contains ("main")) { win().go (kMain); wait ("everything", [&] { return ! p.shop().all.files.empty() && ! p.shop().all.working; }, 90000); settle (500); H().status = "Main: the whole sound on one screen."; settle (100); shot ("main"); }
}
