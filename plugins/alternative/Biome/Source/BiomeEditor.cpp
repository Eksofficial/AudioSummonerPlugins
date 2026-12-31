#include "BiomeEditor.h"
#if JUCE_WEB_BROWSER
 #include "BiomeWeb.h"
#endif
#include <cstring>

using namespace bio;

namespace
{
    void biomePalette()
    {
        // moss and bark: a living green on a dark forest ground
        skc::grimoireAccent() = { juce::Colour (0xff8fc46a), juce::Colour (0xffe3f2cf), juce::Colour (0xffc7b27a), juce::Colour (0xff0d1710) };
    }
    void ritePalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;
        P.panel = juce::Colour (0xff121c14);
        P.line = juce::Colour (0xff2f4a33);
        P.ink = juce::Colour (0xffece6d8);
        P.dim = juce::Colour (0xff93a590);
        P.accent = juce::Colour (0xff8fc46a);
        P.accent2 = juce::Colour (0xffe3f2cf);
        P.glow = juce::Colour (0xffaef080);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)   // a leaf
    {
        juce::Path leaf;
        leaf.startNewSubPath (r.getX() + 2.0f, r.getBottom() - 2.0f);
        leaf.quadraticTo (r.getX(), r.getY(), r.getRight(), r.getY());
        leaf.quadraticTo (r.getRight(), r.getBottom(), r.getX() + 2.0f, r.getBottom() - 2.0f);
        g.setColour (c); g.strokePath (leaf, juce::PathStrokeType (1.4f));
        g.drawLine (r.getX() + 2.0f, r.getBottom() - 2.0f, r.getRight() - 4.0f, r.getY() + 4.0f, 1.2f);
    }

    const char* const kAbout =
        "Biome makes an ambience of your own sounds. Nothing is generated: a place with no sound is silent.\n\n"
        "Drag a sound from the list onto the island, then press Load files on its panel, or press Sounds to choose a folder and let every place take what fits it.\n\n"
        "Each sound is one-shots, fired at random, or a loop. You hear it inside its range, from where it stands, as you face: the camera is your head. Drag the Listener to walk the place by hand.\n\n"
        "The dials are the whole place: Activity, Variation and Height for how busy and how varied; Room, Air and Level for how it sounds. The gear holds the ceiling, headphones, Follow Timeline, Lock Randomness and Light mode.";

    juce::Font titleFont() { return (grimoire::on() ? grimoire::display (24.0f) : skc::title (20.0f)).withExtraKerningFactor (0.12f); }

    juce::String soundName (const BiomeProcessor& p, int sound)
    {
        return juce::String (sound + 1) + " " + kCategoryNames[juce::jlimit (0, kCategories - 1, juce::roundToInt (p.getParam (pCat0 + sound)))];
    }
    Loops loopsOf (const BiomeProcessor& p)
    {
        Loops l {}; for (int i = 0; i < kSounds; ++i) l[(size_t) i] = p.getParam (pLoop0 + i) > 0.5f; return l;
    }
    // names: storage of the caller's own, as long-lived as the bank (the defs point into it)
    std::vector<sk::ui::BankDef> bankDefs (const BiomeProcessor& p, std::vector<juce::String>& names)
    {
        names.clear(); names.reserve (kSounds);
        std::vector<sk::ui::BankDef> defs;
        for (int i = 0; i < kSounds; ++i)
        {
            if (p.getParam (pOn0 + i) < 0.5f) continue;
            const bool loop = p.getParam (pLoop0 + i) > 0.5f;
            names.push_back (soundName (p, i));   // (a loop shows as one tile)
            defs.push_back ({ names.back().toRawUTF8(), spotFirst (i), loop ? 1 : kSpotSlots });
        }
        return defs;
    }

   #if JUCE_WEB_BROWSER
    std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& url)
    {
        const auto name = url == "/" ? juce::String ("index.html") : url.fromLastOccurrenceOf ("/", false, false);
        for (auto& m : kModelFiles)                                        // picture import's downloaded files
            if (name == m.name)
            {
                juce::MemoryBlock data;
                if (! Models::present (m) || ! Models::folder().getChildFile (m.name).loadFileAsData (data)) return std::nullopt;
                std::vector<std::byte> bytes (data.getSize());
                std::memcpy (bytes.data(), data.getData(), data.getSize());
                return juce::WebBrowserComponent::Resource { std::move (bytes), name.endsWith (".wasm") ? "application/wasm" : "application/octet-stream" };
            }
        for (int i = 0; i < BiomeWeb::namedResourceListSize; ++i)
        {
            if (name != BiomeWeb::originalFilenames[i]) continue;
            int size = 0;
            const auto* data = BiomeWeb::getNamedResource (BiomeWeb::namedResourceList[i], size);
            std::vector<std::byte> bytes ((size_t) size);
            std::memcpy (bytes.data(), data, (size_t) size);
            const auto ext = name.fromLastOccurrenceOf (".", false, false);
            const char* type = ext == "html" ? "text/html" : ext == "css" ? "text/css" : ext == "js" || ext == "mjs" ? "text/javascript" : ext == "ttf" ? "font/ttf" : "text/plain";
            return juce::WebBrowserComponent::Resource { std::move (bytes), type };
        }
        return std::nullopt;
    }
   #endif
}

juce::AudioProcessorEditor* BiomeTraits::createEditor (sk::SkProcessorBase& p)
{
    biomePalette();
    skc::useSoftSkin();
    skc::applyStyle();
    ritePalette();
    return new BiomeEditor (static_cast<BiomeProcessor&> (p));
}

//==============================================================================
//==============================================================================
BiomeSounds::BiomeSounds (BiomeProcessor& p)
    : bank (p, bankDefs (p, names), kSlotSeconds), folder (p, {}, kTiles, kSlotSeconds)
{
    const auto loops = loopsOf (p);
    folder.tiles = bank.tiles = tileKit (loops); folder.filesPerTile = kPickFiles;
    bank.showNamesOnHover();
    folder.targetsFn = [&p]
    {
        std::vector<sk::folder::Target> t;
        for (int i = 0; i < kSounds; ++i)
        {
            if (p.getParam (pOn0 + i) < 0.5f) continue;
            const bool loop = p.getParam (pLoop0 + i) > 0.5f;
            t.push_back (categoryTarget (juce::roundToInt (p.getParam (pCat0 + i)), spotFirst (i), loop ? 1 : kSpotSlots, loop));
        }
        return t;
    };
    folder.onChanged = [this] { bank.repaint(); };
    addAndMakeVisible (folder); addAndMakeVisible (bank);
}

void BiomeSounds::paint (juce::Graphics& g)
{
    g.fillAll (skc::bg); g.setColour (skc::brass); g.setFont (titleFont().withHeight (15.0f));
    g.drawText ("A FOLDER, OR FILES ON A TILE (A LOOP HAS ONE TILE)", 16, 12, getWidth() - 32, 20, juce::Justification::centredLeft, false);
}

void BiomeSounds::resized()
{
    auto r = getLocalBounds().reduced (16).withTrimmedTop (24);
    folder.setBounds (r.removeFromTop (30).removeFromLeft (520));   // (the middle of the frame is 776 x 516)
    r.removeFromTop (8);
    bank.setBounds (r.removeFromTop (std::min (r.getHeight(), kSounds * 27)));
}

//==============================================================================
BiomeFrame::BiomeFrame (BiomeProcessor& p)
    : Window (p, sk::rite::wide::spec ("Biome", kAbout, drawMark)),
      env (p, pEnv, "Environment")
{
    enableLightMode (ritePalette);
    const int iw[4] = { 84, 76, 70, 76 };                                // (short names: four of them before Undo)
    static const char* const isleKeys[4] = { "City wall", "Forest", "Ruins", "Picture" };
    for (int i = 0, ix = 194; i < 4; ix += iw[i] + 4, ++i)
        isles[i] = key (isleKeys[i], { ix, 15, iw[i], 26 }, [this, i] { proc.setParamFromUi (pIsland, (float) i); tick(); }, "The scenery. Your sounds stay.");
    undoAlso ([this] { return History::of (proc).now (static_cast<BiomeProcessor&> (proc)); },
              [this] (int n) { auto& b = static_cast<BiomeProcessor&> (proc); History::of (proc).put (b, n); sounds = History::of (proc).now (b); });
    int x = 54;
    for (auto& d : { std::pair<int, const char*> { pActivity, "Activity" }, { pVariation, "Variation" }, { pHeight, "Height" },
                     { pRoom, "Room" }, { pAir, "Air" }, { pLevel, "Level" } }) { dial (d.first, d.second, x, 510); x += 82; }
    at (env, { 516, 514, 354, 34 });
    soundsKey = key ("SOUNDS", { 516, 556, 173, 34 }, [this] { if (onSounds) onSounds(); },
                     "Your sounds: choose a folder, or drop files on a tile.");
    key ("NEW ROLL", { 697, 556, 173, 34 }, [this] { proc.reroll(); }, "Roll a new ambience from the same sounds: other times, cuts and places, from now on.");
    setting (pCeiling, "Ceiling");
    setting (p.headphonesParam(), "Headphones");
    setting (pFollow, "Follow timeline");
    outputSettings();
    finish();
}

// a sound loaded, dropped or cleared by any of the window's ways is a step of Undo, also when it lands a while after the press
void BiomeFrame::tick()
{
    if (holding) return;
    const int now = History::of (proc).now (static_cast<BiomeProcessor&> (proc));
    if (now != sounds) { if (sounds != 0) touched(); sounds = now; }
    sk::rite::wide::Window::tick();
}

void BiomeFrame::follow()
{
    for (int i = 0; i < 4; ++i) isles[i]->setToggleState (pick (pIsland) == i, juce::dontSendNotification);
}

void BiomeFrame::paint (juce::Graphics& g)
{
    Window::paint (g);
    g.setColour (sk::rite::pal().accent.withAlpha (0.6f));
    g.drawRect (hole.expanded (2), 1);
}

//==============================================================================
BiomeEditor::BiomeEditor (BiomeProcessor& p) : juce::AudioProcessorEditor (p), proc (p), frame (p)
{
    addAndMakeVisible (frame);
    frame.onSounds = [this] { showSounds (sounds == nullptr); };
   #if JUCE_WEB_BROWSER
    auto options = juce::WebBrowserComponent::Options{}
       #if JUCE_WINDOWS
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
       #endif
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}
                                     .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AudioSummonerBiome"))
                                     .withBackgroundColour (juce::Colour (0xff101712)))
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withNativeIntegrationEnabled()
        .withEventListener ("cmd", [this] (juce::var m) { command (m); })
        .withResourceProvider ([] (const juce::String& url) { return resource (url); });
    if (juce::WebBrowserComponent::areOptionsSupported (options))
    {
        web = std::make_unique<juce::WebBrowserComponent> (options);
        addAndMakeVisible (*web);
        web->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
    }
   #endif

    const float sc = juce::jlimit (0.75f, 2.2f, proc.uiScale);   // (read before setSize overwrites it)
    setResizable (true, true);
    setResizeLimits ((int) (sk::rite::wide::kW * 0.75f), (int) (sk::rite::wide::kH * 0.75f), (int) (sk::rite::wide::kW * 2.2f), (int) (sk::rite::wide::kH * 2.2f));
    if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) sk::rite::wide::kW / (double) sk::rite::wide::kH);
    setSize (juce::roundToInt (sk::rite::wide::kW * sc), juce::roundToInt (sk::rite::wide::kH * sc));
    ready = true;
    if (web == nullptr) showSounds (true);
    startTimerHz (20);
}

void BiomeEditor::resized()
{
    const float sc = (float) getWidth() / (float) sk::rite::wide::kW;
    frame.setTransform (juce::AffineTransform::scale (sc));
    frame.setBounds (0, 0, sk::rite::wide::kW, sk::rite::wide::kH);
    sk::useSoftwareRenderer (*this);   // see SkRenderer.h
    if (sounds != nullptr) sounds->setBounds (BiomeFrame::hole);
   #if JUCE_WEB_BROWSER
    if (web != nullptr) web->setBounds ((BiomeFrame::hole.toFloat() * sc).toNearestInt());
   #endif
    if (ready) proc.uiScale = sc;
}

bool BiomeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void BiomeEditor::showSounds (bool show)
{
    frame.setSoundsOpen (show);
    if (show == (sounds != nullptr)) return;
    if (show) { shapeShown = soundsShape(); sounds = std::make_unique<BiomeSounds> (proc); frame.addAndMakeVisible (*sounds); }
    else sounds.reset();
    resized();
}

void BiomeEditor::loadFiles (int sound)
{
    chooser = std::make_unique<juce::FileChooser> ("Sounds for " + soundName (proc, sound), juce::File (proc.state->state.getProperty ("sampleFolder", "").toString()), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [safe = juce::Component::SafePointer<BiomeEditor> (this), sound] (const juce::FileChooser& c)
        {
            const auto files = c.getResults();
            if (safe == nullptr || files.isEmpty()) return;
            safe->proc.state->state.setProperty ("sampleFolder", files[0].getParentDirectory().getFullPathName(), nullptr);
            safe->startLoad (sound, files);
        });
}

// Reads the files on the loader's thread; the sound keeps what it holds until there is something to put in its place.
void BiomeEditor::startLoad (int sound, const juce::Array<juce::File>& files)
{
    const bool loop = proc.getParam (pLoop0 + sound) > 0.5f;
    const auto kit = tileKit (loopsOf (proc));
    ++loading; ++loadingSound[(size_t) sound];
    loader.addJob ([safe = juce::Component::SafePointer<BiomeEditor> (this), kit, files, sound, loop]
    {
        const int tiles = loop ? 1 : std::min (kSpotSlots, files.size());
        std::vector<juce::Array<juce::File>> part ((size_t) tiles);
        for (int i = 0; i < files.size(); ++i) part[(size_t) (i % tiles)].add (files[i]);
        std::vector<sk::render::SlotLoad> loads; juce::String error;
        std::array<juce::StringArray, kSpotSlots> named;
        int left = 0;
        for (int t = 0; t < tiles; ++t)
        {
            if (auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob(); job != nullptr && job->shouldExit()) return;
            std::vector<sk::render::SlotLoad> out; juce::StringArray names; juce::Array<juce::File> over; juce::String err;
            const bool ok = kit.load (part[(size_t) t], spotFirst (sound) + t, nullptr, out, names, over, err);
            if (err.isNotEmpty() && error.isEmpty()) error = err;
            left += over.size();
            if (! ok || out.empty()) continue;
            for (auto& l : out) loads.push_back (std::move (l));
            named[(size_t) t] = names;
        }
        juce::MessageManager::callAsync ([safe, loads = std::move (loads), named, error, left, sound, loop]() mutable
        {
            if (safe == nullptr) return;
            auto& me = *safe;
            --me.loading; --me.loadingSound[(size_t) sound];
            auto& p = me.proc;
            if ((p.getParam (pLoop0 + sound) > 0.5f) != loop) return;   // it plays another way now: these files were cut for the old one
            if (! loads.empty())
            {
                // the slots nothing went into are emptied in the same load
                for (int k = 0; k < kSpotSlots; ++k)
                {
                    const int slot = spotFirst (sound) + k;
                    if (std::none_of (loads.begin(), loads.end(), [slot] (const sk::render::SlotLoad& l) { return l.slot == slot; }))
                        loads.push_back ({ slot, {}, 48000.0, 0.0f });
                }
                sk::render::setMemorySlots (p, loads);
                for (int k = 0; k < kSpotSlots; ++k)
                {
                    sk::ui::setTileNames (p, spotFirst (sound) + k, named[(size_t) k]);
                    p.state->state.setProperty ("bankFolder" + juce::String (spotFirst (sound) + k), "", nullptr);
                }
                me.frame.webTouched();
            }
            juce::String say = error;
            if (left > 0) say << (say.isEmpty() ? "" : "\n\n") << left << (left == 1 ? " file did not fit and was left out." : " files did not fit and were left out.");
            if (say.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Sounds", say);
        });
    });
}

void BiomeEditor::clearSound (int sound)
{
    bool holds = false;
    for (int k = 0; k < kSpotSlots; ++k)
        holds = holds || proc.state->state.getProperty ("bankFiles" + juce::String (spotFirst (sound) + k), "").toString().isNotEmpty()
                      || view.slotLen[(size_t) (spotFirst (sound) + k)] > 0.0f;
    if (holds)   // (an empty one has nothing to load again: the output would dip for nothing)
    {
        std::vector<sk::render::SlotLoad> none;
        for (int k = 0; k < kSpotSlots; ++k) none.push_back ({ spotFirst (sound) + k, {}, 48000.0, 0.0f });
        sk::render::setMemorySlots (proc, none);
    }
    for (int k = 0; k < kSpotSlots; ++k)
    {
        sk::ui::setTileNames (proc, spotFirst (sound) + k, {});
        proc.state->state.setProperty ("bankFolder" + juce::String (spotFirst (sound) + k), "", nullptr);
    }
}

// what the Sounds page is built from: which sounds are placed, what they are and how they play
juce::String BiomeEditor::soundsShape() const
{
    juce::String s;
    for (int i = 0; i < kSounds; ++i)
        s << (proc.getParam (pOn0 + i) > 0.5f ? juce::roundToInt (proc.getParam (pCat0 + i)) * 2 + (proc.getParam (pLoop0 + i) > 0.5f ? 1 : 0) : -1) << ',';
    return s;
}

void BiomeEditor::command (const juce::var& m)
{
    const auto t = m.getProperty ("t", {}).toString();
    const int i = m.getProperty ("i", -1), s = m.getProperty ("s", -1);
    const bool sound = s >= 0 && s < kSounds;
    if (t == "ready")
    {
        auto* h = new juce::DynamicObject();
        static const char* const names[] = { "lvl", "den", "rng", "pit", "at", "when", "wid", "cat", "loop", "lift" };
        static const int bases[] = { pLvl0, pDen0, pRng0, pPit0, pSpread0, pWhen0, pWid0, pCat0, pLoop0, pLift0 };
        for (int k = 0; k < 10; ++k) h->setProperty (names[k], help (bases[k]));
        static const char* const global[] = { "env", "room", "air", "variation", "activity", "height", "hour", "island", "level", "ceiling" };
        static const int at[] = { pEnv, pRoom, pAir, pVariation, pActivity, pHeight, pHour, pIsland, pLevel, pCeiling };
        for (int k = 0; k < 10; ++k) h->setProperty (global[k], help (at[k]));
   #if JUCE_WEB_BROWSER
        if (web != nullptr) web->emitEventIfBrowserIsVisible ("help", juce::var (h));
   #endif
        pageReady = true;
        sceneSent = "?";                                                   // (so the timer sends it)
        sendModels();
    }
    else if (t == "scene")
    {
        const auto json = m.getProperty ("json", {}).toString();
        if (json.length() < 100000) { sceneSent = json; proc.state->state.setProperty ("scene", json, nullptr); }
    }
    else if (t == "models") sendModels();
    else if (t == "download") { models.start(); wasBusy = true; sendModels(); }
    else if (t == "stop") models.stop();
    else if (t == "set" && i >= 0 && i < kNumParams)
    {
        if (i != pYaw) frame.webTouched();      // (turning the camera is not an edit to undo)
        proc.setParamFromUi (i, (float) (double) m.getProperty ("v", 0.0));
    }
    else if (t == "begin" || t == "end") frame.webHold (t == "begin");
    else if (t == "load" && sound) loadFiles (s);
    else if (t == "clear" && sound) clearSound (s);
    else if (t == "sounds") showSounds (true);
}

void BiomeEditor::sendModels()
{
   #if JUCE_WEB_BROWSER
    auto* o = new juce::DynamicObject();
    o->setProperty ("have", Models::have()); o->setProperty ("busy", models.busy());
    o->setProperty ("done", (double) models.done()); o->setProperty ("total", (double) Models::total()); o->setProperty ("error", models.error());
    if (web != nullptr) web->emitEventIfBrowserIsVisible ("models", juce::var (o));
   #endif
}

juce::var BiomeEditor::state()
{
    auto* o = new juce::DynamicObject();
    juce::Array<juce::var> p, dots, log, flash, files;
    for (int i = 0; i < kNumParams; ++i) p.add (proc.getParam (i));
    for (int i = 0; i < view.n; ++i) { const auto& d = view.dots[(size_t) i]; dots.add (juce::Array<juce::var> { d.x, d.z, d.level, d.layer }); }
    std::array<juce::StringArray, kTiles> names;
    for (int k = 0; k < kTiles; ++k)
        names[(size_t) k] = juce::StringArray::fromLines (proc.state->state.getProperty ("bankFiles" + juce::String (k), "").toString());
    for (int i = 0; i < kSounds; ++i)
    {
        flash.add (view.flash[(size_t) i]);
        juce::Array<juce::var> f;
        for (int k = 0; k < kSpotSlots; ++k) for (auto& n : names[(size_t) (spotFirst (i) + k)]) if (n.isNotEmpty()) f.add (n);
        files.add (juce::var (f));
    }
    for (int back = 0; back < bio::Dsp::kLog; ++back)
    {
        const auto& e = view.log[(size_t) ((view.fired - back + bio::Dsp::kLog * 2) % bio::Dsp::kLog)];
        if (e.serial <= 0 || e.serial != view.fired - back) continue;
        auto* l = new juce::DynamicObject();
        l->setProperty ("serial", e.serial); l->setProperty ("sound", e.sound); l->setProperty ("semis", e.semis);
        l->setProperty ("db", e.db); l->setProperty ("az", e.az); l->setProperty ("dist", e.dist); l->setProperty ("up", e.up);
        l->setProperty ("name", names[(size_t) juce::jlimit (0, kTiles - 1, spotFirst (e.sound) + e.tile)][e.file]);
        log.add (juce::var (l));
    }
    o->setProperty ("p", p); o->setProperty ("dots", dots); o->setProperty ("flash", flash); o->setProperty ("files", files); o->setProperty ("log", log);
    o->setProperty ("mode", view.mode); o->setProperty ("halted", view.halted); o->setProperty ("fired", view.fired);
    o->setProperty ("light", sk::lightmode::on());
    juce::Array<juce::var> busy;
    for (int i = 0; i < kSounds; ++i) busy.add (loading > 0 && loadingSound[(size_t) i] > 0);
    o->setProperty ("loading", busy);
    return juce::var (o);
}

void BiomeEditor::timerCallback()
{
    proc.copyView (view);
   #if JUCE_WEB_BROWSER
    if (web != nullptr)   // the gear, "?" and any box of the frame's own open over the island: the web view steps aside
    {
        bool covered = sounds != nullptr;
        for (auto* c : frame.getChildren())
            covered = covered || (c->isVisible() && c->getBounds().intersects (BiomeFrame::hole.reduced (8)));
        if (web->isVisible() == covered) web->setVisible (! covered);
    }
   #endif
    if (sounds != nullptr && shapeShown != soundsShape()) { showSounds (false); showSounds (true); }   // (Undo, or a preset, changed the rows)
    if (sounds != nullptr) sounds->setLengths (std::vector<float> (view.slotLen.begin(), view.slotLen.end()));
   #if JUCE_WEB_BROWSER
    else if (web != nullptr && pageReady && web->isVisible())
    {
        const auto scene = proc.state->state.getProperty ("scene", "").toString();   // (a project or preset may bring another)
        if (scene != sceneSent)
        {
            sceneSent = scene;
            auto* o = new juce::DynamicObject(); o->setProperty ("json", scene);
            web->emitEventIfBrowserIsVisible ("scene", juce::var (o));
        }
        const bool busy = models.busy();
        if (busy || wasBusy) sendModels();
        wasBusy = busy;
        web->emitEventIfBrowserIsVisible ("state", state());
    }
   #endif
}
