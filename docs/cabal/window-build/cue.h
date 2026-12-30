#include <set>
static void cue (std::unique_ptr<juce::AudioProcessorEditor>& ed, CabalProcessor& p, std::function<void (int)> run, juce::File out, juce::String what)
{
    auto* e = dynamic_cast<Editor*> (ed.get()); auto win = [&] () -> Window& { return e->inner(); };
    e->addToDesktop (0); e->setVisible (true);
    if (! what.contains ("impact")) { p.impact().setOn (false); }      // the walk-through is the Workshop's
    Hand hand { *e }; hand.audio = [&] { run (3); };
    auto settle = [&] (int ms) { const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms; while (juce::Time::getMillisecondCounter() < end) { hand.pump (30); run (3); win().tick(); } };
    auto wait = [&] (const char* w, std::function<bool()> ok, int most) { const auto t0 = juce::Time::getMillisecondCounter(); while (! ok() && juce::Time::getMillisecondCounter() - t0 < (juce::uint32) most) settle (200); std::printf ("%s: %s after %.1f s\n", w, ok() ? "ready" : "NOT ready", (juce::Time::getMillisecondCounter() - t0) / 1000.0); };
    if (what.contains ("impact"))      // the front: every instrument's panel, its keys, loops, a file of one's own and the project's memory
    {
        namespace im = cnc::impact;
        e->setTopLeftPosition (0, 0); hand.pump (2500); run (50);
        auto snap = [&] (juce::String n) { save (*e, out.getChildFile (n + ".png"), 1.5f); std::cout << n << std::endl; };
        const float k = (float) e->getWidth() / 1280.0f; auto at = [k] (float x, float y) { return P2 (x * k, y * k); };
        auto made = [&] { const auto t0 = juce::Time::getMillisecondCounter(); hand.pump (200); while (! p.impact().ready() && juce::Time::getMillisecondCounter() - t0 < 120000) hand.pump (200); hand.pump (500); };
        auto play = [&] (int blocks) { float top = 0; juce::AudioBuffer<float> buf (2, 480); juce::MidiBuffer m; for (int i = 0; i < blocks; ++i) { p.processBlock (buf, m); top = juce::jmax (top, buf.getMagnitude (0, 480)); } return top; };
        auto ask = [&] (const char* what_, bool ok) { std::cout << (ok ? "ok    " : "FAIL  ") << what_ << std::endl; };
        for (int in = 0; in < im::kInstruments; ++in)
        {
            const juce::String n (im::kDef[in].name); hand.click (at (286.0f + 112.0f * (float) in, 36)); made();
            ask ((n + " tab").toRawUTF8(), p.impact().settings().instrument == in);
            e->theme (false); made(); snap (n.toLowerCase() + "-dark"); e->theme (true); hand.pump (1200); snap (n.toLowerCase() + "-light"); e->theme (false); hand.pump (800);
            hand.click (at (338, 87)); made(); ask ((n + " next preset").toRawUTF8(), p.impact().settings().preset == 1);
            const float big0 = p.impact().settings().big[0]; hand.drag (at (82, 680), at (82, big0 < 0.7f ? 640.0f : 720.0f)); made(); ask ((n + " big knob").toRawUTF8(), std::abs (p.impact().settings().big[0] - big0) > 0.1f);
            const int fx0 = p.impact().settings().part[1].fx; hand.click (at (610, 536)); made(); ask ((n + " effect key").toRawUTF8(), p.impact().settings().part[1].fx != fx0);
            hand.click (at (610, 511)); made();
            hand.click (at (95, 788)); const float top = play (60); ask ((n + " play").toRawUTF8(), top > 0.01f);
            const bool loops = in == im::iMachine || in == im::iWorld;
            if (loops) { const float later = play (1200); ask ((n + " loops on").toRawUTF8(), later > 0.005f && p.impact().looping()); hand.click (at (95, 788)); play (1200); ask ((n + " stops").toRawUTF8(), play (20) < 0.001f); }
            {   // a held note, then let go
                juce::AudioBuffer<float> buf (2, 480); juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0); p.processBlock (buf, m);
                const float held = play (100); juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 60), 0); p.processBlock (buf, off);
                play (1500); ask ((n + " note on and off").toRawUTF8(), held > 0.01f && play (20) < 0.001f);
            }
            snap (n.toLowerCase() + "-changed");
            {   // Surprise me turns every knob and leaves what is chosen by name
                const auto was = p.impact().settings(); const auto called = p.impact().name(); hand.click (at (503, 87)); made(); const auto got = p.impact().settings(); bool kept = got.preset == was.preset && p.impact().name() == called; int moved = 0;
                for (int q = 0; q < im::kParts; ++q) { const auto &a = got.part[(size_t) q], &b = was.part[(size_t) q]; kept = kept && a.source.group == b.source.group && a.source.item == b.source.item && a.fx == b.fx && a.fxPreset == b.fxPreset; moved += a.knob != b.knob && a.level != b.level; }
                for (int k = 0; k < im::kBig; ++k) moved += got.big[(size_t) k] != was.big[(size_t) k]; ask ((n + " Surprise me: knobs move, sources stay").toRawUTF8(), kept && moved == im::kParts + im::kBig); snap (n.toLowerCase() + "-surprise");
            }
        }
        {   // a file of one's own, the project's memory, a 1.14 project, a project from before
            const auto f = out.getChildFile ("own.wav"); ask ("wrote a file", im::writeWav (f, *p.impact().takeOf (0)));
            auto s = p.impact().settings(); ask ("file loads", im::loadFile (s.part[2], f)); p.impact().set (s); made(); snap ("own-file");
            juce::MemoryBlock kept; p.getStateInformation (kept); const auto want = p.impact().settings();
            p.impact().choose (im::iImpact); p.impact().set (im::Settings (im::iImpact));
            p.setStateInformation (kept.getData(), (int) kept.getSize()); made();
            ask ("reload", p.impact().on() && im::same (p.impact().settings(), want) && p.impact().settings().part[2].wave != nullptr);
            p.impact().choose (im::iWhoosh); ask ("the other instruments are kept too", p.impact().settings().preset == 1 && p.impact().settings().part[1].fx >= -1); made();
            auto xml = juce::AudioProcessor::getXmlFromBinary (kept.getData(), (int) kept.getSize());
            xml->deleteAllChildElementsWithTagName ("IMPACT"); juce::MemoryBlock none; juce::AudioProcessor::copyXmlToBinary (*xml, none); p.setStateInformation (none.getData(), (int) none.getSize()); ask ("a project from before the front opens in the Workshop", ! p.impact().on());
            auto* old = xml->createNewChildElement ("IMPACT"); old->setAttribute ("on", true); old->setAttribute ("preset", "Metal Crush"); old->setAttribute ("Size", 0.7);
            old->setAttribute ("CrackSource", juce::String::fromUTF8 ("Testudo \xc2\xb7 finger bones")); old->setAttribute ("DebrisSource", juce::String::fromUTF8 ("Palisade \xc2\xb7 forge stones"));
            juce::MemoryBlock v114; juce::AudioProcessor::copyXmlToBinary (*xml, v114); p.setStateInformation (v114.getData(), (int) v114.getSize()); const auto got = p.impact().settings();
            ask ("a 1.14 project", got.instrument == 0 && got.preset == 1 && got.big[0] > 0.69f && im::idOf (got.part[0].source) == "m:Testudo:Finger bones" && im::idOf (got.part[3].source) == "s:Palisade:Forge row");
            made();
        }
        hand.click (at (1111, 34)); hand.pump (800); ask ("Workshop opens", ! p.impact().on()); snap ("impact-workshop");
        return;
    }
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
    if (what.contains ("opened"))      // a layer opened: every engine's sound, at its fullest
    {
        win().go (kMain); settle (300);
        for (int en = 0; en < kEngines; ++en)
        {
            H().setEngine (0, en); H().look (0, 0); settle (300); if (en == eDust || en == eWitness || en == eRelic) p.importSounds ({ out.getChildFile ("own.wav").getFullPathName() }, 0);
            settle (900); p.playGesture (true); settle (500); drawer (9); settle (500); shot ("opened-" + juce::String (names::engine[en]).toLowerCase());
            if (what.contains ("every")) { drawer (10); settle (400); shot ("every-" + juce::String (names::engine[en]).toLowerCase()); }
            // every control of the two panels with tabs that SPIRITS had is on the page, whatever the engine
            std::set<int> here, tabbed; std::function<void (juce::Component&, std::set<int>&)> gather = [&] (juce::Component& c, std::set<int>& to) { for (auto* k : c.getChildren()) { if (auto* v = dynamic_cast<ValueCtl*> (k)) to.insert (v->c); else if (auto* q = dynamic_cast<Ctl*> (k); q != nullptr && q->ctl >= 0) to.insert (q->ctl); gather (*k, to); } };
            gather (*win().page[(size_t) kMain], here);
            for (int k = 0; k < 2; ++k) { auto q = k == 0 ? makeSynthPanel (H()) : makeFilterPanel (H()); q->setBounds (0, 0, 590, 562); for (int t = 0; t < (k == 0 ? 7 : 3); ++t) { q->open (t); gather (*q, tabbed); } }
            int missing = 0; for (int c : tabbed) if (here.count (c) == 0) { ++missing; std::printf ("  MISSING %s: %s\n", names::engine[en], H().destName (c).toRawUTF8()); }
            std::printf ("%s %s: %d controls behind tabs, %d of them not on the page\n", missing == 0 ? "ok  " : "FAIL", names::engine[en], (int) tabbed.size(), missing);
            drawer (0);
        }
        // Open is one page: its key, the timeline's menu and Ties lead to it, and nothing on it leads to another
        for (int en : { (int) eIron }) { H().setEngine (0, en); H().look (0, 0); settle (400); }
        hand.click ({ 842, 409 + (float) (win().getHeight() - 820) }); settle (500); std::printf ("%s Open opens the layer\n", p.desk.drawer == 9 ? "ok  " : "FAIL");
        std::printf ("%s no key to a second page\n", seek<Button> (win(), [] (Button& b) { return b.label.containsIgnoreCase ("every setting") || b.label == "< Layer"; }) == nullptr ? "ok  " : "FAIL");
        { const float was = H().get (layerP (0, lUniDetune)); auto* d = seek<ValueCtl> (win(), [] (ValueCtl& v) { return v.c == layerP (0, lUniDetune); }); if (d != nullptr) { const auto at = win().getLocalPoint (d, P2 ((float) d->getWidth() * 0.5f, 24)); hand.drag (at, at + P2 (0, -50)); settle (300); } std::printf ("%s a dial on it moves\n", d != nullptr && H().get (layerP (0, lUniDetune)) > was ? "ok  " : "FAIL"); }
        { const bool on = H().on (layerS (0, sToF2)); auto* b = seek<Button> (win(), [] (Button& q) { return q.label == "Filter 2"; }); if (b != nullptr) { hand.click (win().getLocalPoint (b, P2 (20, 10))); settle (400); } std::printf ("%s its Filter 2 key routes the layer\n", H().on (layerS (0, sToF2)) != on ? "ok  " : "FAIL"); }
        hand.click ({ 1245, 89 }); settle (400); std::printf ("%s the cross closes it\n", p.desk.drawer == 0 ? "ok  " : "FAIL");
        H().setEngine (0, eLegion); H().change (layerS (0, sOpt), (float) 20); drawer (9); shot ("opened-legion-2"); H().setEngine (0, eCodex); H().change (layerS (0, sOpt), (float) SpiritCodex::kDrawn); drawer (9); shot ("opened-codex-drawn");
        H().change (layerP (0, lUniVoices), 5); H().change (filterS (1, gOn), 1); drawer (9); shot ("opened-both"); drawer (0);
    }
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
        { H().p.desk.lane = 1; H().remake(); settle (600); shot ("main-lanes"); hand.click ({ 700, 600 }); for (int q = 0; q < 2; ++q) { hand.ev ({ 700, 600 }, Hand::L, 30); hand.ev ({ 700, 600 }, 0, 30); } settle (600); if (H().st().gesture.pitch.n == 0) std::printf ("FAULT the double click drew nothing\n"); shot ("main-lane-drawn"); H().p.desk.lane = 0; H().remake(); settle (300); win().step (true); settle (300); }
        shot ("main-cards"); hand.click ({ 996, 752 }); settle (900); if (H().page != 3) std::printf ("FAULT the Forces card did not open it (%d)\n", H().page); shot ("pop-forces"); win().go (kMain); settle (300); win().go (2); settle (900); shot ("pop-crypt"); win().go (1); settle (900); shot ("pop-ties"); win().go (4); settle (900); shot ("pop-rites"); win().go (kMain); settle (500);
        H().change (fxS (xComp, vB), 1); H().change (fxOn (xComp), 1); H().focusFx = xComp; H().p.desk.drawer = 1; H().remake(); settle (600); shot ("focus-3bands"); H().goTo (2); settle (300); { int k = 0; for (auto& c : win().page[2]->parts) if (auto* q = dynamic_cast<Panel*> (c.get())) { if (k == 1) q->open (xComp); ++k; } } settle (600); shot ("crypt-3bands"); H().goTo (kMain); H().change (fxS (xComp, vB), 0); H().p.desk.drawer = 0; H().remake(); settle (400);
        H().setEngine (1, eEmpty); settle (500); shot ("focus-empty"); win().step (true); settle (300);
        p.applyPreset (best); H().look (1, 0); H().remake(); settle (500); p.desk.toy = 0; H().remake(); p.playGesture (true); settle (600); shot ("focus-inside"); p.desk.toy = 1; H().remake(); settle (400);
        { int c = -1; for (int i = 0; i < kRows; ++i) if (const auto& r = H().st().row[(size_t) i]; r.used() && r.dest >= layerP (1, 0) && r.dest < layerP (1, 6)) c = r.dest - layerP (1, 0); if (c < 0) { H().connect (mLfo1, layerP (1, 0)); H().connect (mEnv1 + 1, layerP (1, 0)); c = 0; H().remake(); settle (400); } else { H().connect (mLfo1, layerP (1, c)); H().remake(); settle (400); }
          const P2 at_ (566.0f + 99.3f * (float) (c % 4), 578.0f + 93.0f * (float) (c / 4)); hand.move (at_); settle (700); shot ("focus-routes"); hand.move ({ 20, 20 }); settle (700); }
        hand.click ({ 329, 25 }); settle (500); { auto* q = dynamic_cast<Panel*> (win().picker.get()); if (! q) std::printf ("FAULT no browser\n"); else { const int was = p.getPresetIndex(); hand.click ({ 217 + 174 + 120, 58 + 78 + 40 }); bool heard = false; for (int t = 0; t < 20; ++t) { settle (60); heard |= p.gestureRunning(); } if (p.getPresetIndex() == was) std::printf ("FAULT a click loaded nothing\n"); if (! heard) std::printf ("FAULT the preset was not played (asked at %.0f)\n", H().auditionAt); hand.click ({ 217 + 174 + 12, 58 + 78 + 40 }); settle (400); hand.click ({ 217 + 89, 58 + 78 + 45 }); settle (500); shot ("browser-favourites"); hand.click ({ 217 + 174 + 12, 58 + 78 + 14 }); settle (400); hand.click ({ 217 + 89, 58 + 78 + 14 }); settle (400); } win().picker.reset(); }
    }
    if (what.contains ("main")) { win().go (kMain); wait ("everything", [&] { return ! p.shop().all.files.empty() && ! p.shop().all.working; }, 90000); settle (500); H().status = "Main: the whole sound on one screen."; settle (100); shot ("main"); }
    if (what.contains ("toys")) {
        win().go (kMain); wait ("everything", [&] { return ! p.shop().all.files.empty() && ! p.shop().all.working; }, 90000); settle (500); shot ("ws-main");
        auto pop = [&] (int d, const char* name) { p.desk.drawer = d; H().remake(); settle (900); shot (name); };
        pop (9, "ws-layer"); pop (10, "ws-settings"); pop (11, "ws-mods"); pop (6, "ws-weight"); pop (7, "ws-takes"); pop (8, "ws-export"); p.desk.drawer = 0; H().remake();
        win().go (0); settle (900); shot ("ws-modsties"); win().go (kMain); win().go (2); settle (900); shot ("ws-crypt"); win().go (kMain); win().go (4); settle (900); shot ("ws-rites"); win().go (kMain);
        e->theme (false); settle (900); shot ("ws-dark"); openEnginePicker (H(), win(), 0); settle (500); shot ("ws-dark-wheel"); win().picker.reset(); settle (200); win().go (kMain); e->theme (true); settle (700); openEnginePicker (H(), win(), 0); settle (500); shot ("ws-light-wheel"); win().picker.reset(); settle (200); e->theme (false); settle (500); openBrowser (H()); settle (600); shot ("ws-dark-book"); if (auto* b = win().picker.get()) { b->keyPressed (juce::KeyPress (juce::KeyPress::rightKey)); hand.pump (110); shot ("ws-dark-bookturn", false); settle (600); shot ("ws-dark-book2"); } win().picker.reset(); settle (200); e->theme (true); settle (700); openBrowser (H()); settle (600); shot ("ws-light-book"); win().picker.reset(); e->theme (false); settle (900); win().go (kMain); settle (500);
        { H().p.undo(); H().remake(); settle (1500); shot ("ws-dark-loss0", false); auto at_ = [&] (float x, float y) { return hand.top.getLocalPoint (&win(), P2 (x, y)); }; hand.drag (at_ (200, 187), at_ (200, 250)); settle (120); shot ("ws-dark-loss1", false); settle (300); shot ("ws-dark-loss2", false); H().p.undo(); H().remake(); settle (1500); H().p.redo(); H().remake(); for (int i = 3; i < 8; ++i) { settle (220); shot ("ws-dark-loss" + juce::String (i), false); } }
        pop (9, "ws-dark-layer"); pop (10, "ws-dark-settings"); p.desk.drawer = 0; H().remake(); win().go (0); settle (900); shot ("ws-dark-modsties"); win().go (kMain); e->theme (true); settle (300);
    }
    if (what.contains ("layout")) { win().go (kMain); wait ("everything", [&] { return ! p.shop().all.files.empty() && ! p.shop().all.working; }, 90000); settle (500); shot ("lay-main");
        hand.click ({ 873, 439 }); settle (600); std::printf ("fx %d\n", H().focusFx); shot ("lay-fx"); H().focusFx = -1; p.desk.view = 1; H().remake(); settle (500); shot ("lay-toy"); p.desk.view = 0; hand.click ({ 250, 347 }); settle (500); std::printf ("layer %d\n", H().layer); shot ("lay-tile2");
        p.desk.lane = 1; H().remake(); settle (500); shot ("lay-lanes"); p.desk.lane = 0; H().remake(); hand.click ({ 835, 85 }); settle (700); std::printf ("page %d\n", H().page); win().go (kMain); e->theme (true); settle (900); shot ("lay-light"); e->theme (false); settle (900); shot ("lay-dark"); H().focusFx = xDelay; H().remake(); settle (600); shot ("lay-dark-delay"); H().change (fxS (xComp, vB), 1); H().focusFx = xComp; H().remake(); settle (600); shot ("lay-dark-comp"); }
}
