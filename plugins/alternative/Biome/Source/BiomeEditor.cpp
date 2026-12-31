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
    juce::Font titleFont() { return (grimoire::on() ? grimoire::display (24.0f) : skc::title (20.0f)).withExtraKerningFactor (0.12f); }

    juce::String soundName (const BiomeProcessor& p, int sound)
    {
        return juce::String (sound + 1) + " " + kCategoryNames[juce::jlimit (0, kCategories - 1, juce::roundToInt (p.getParam (pCat0 + sound)))];
    }
    Loops loopsOf (const BiomeProcessor& p)
    {
        Loops l {}; for (int i = 0; i < kSounds; ++i) l[(size_t) i] = p.getParam (pLoop0 + i) > 0.5f; return l;
    }
    std::vector<sk::ui::BankDef> bankDefs (const BiomeProcessor& p)
    {
        static std::vector<juce::String> names;
        names.clear(); names.reserve (kSounds);
        std::vector<sk::ui::BankDef> defs;
        for (int i = 0; i < kSounds; ++i)
        {
            if (p.getParam (pOn0 + i) < 0.5f) continue;
            const bool loop = p.getParam (pLoop0 + i) > 0.5f;
            names.push_back (soundName (p, i) + (loop ? " (loop)" : ""));
            defs.push_back ({ names.back().toRawUTF8(), spotFirst (i), loop ? 1 : kSpotSlots });
        }
        return defs;
    }

   #if JUCE_WEB_BROWSER
    std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& url)
    {
        const auto name = url == "/" ? juce::String ("index.html") : url.fromLastOccurrenceOf ("/", false, false);
        for (int i = 0; i < BiomeWeb::namedResourceListSize; ++i)
        {
            if (name != BiomeWeb::originalFilenames[i]) continue;
            int size = 0;
            const auto* data = BiomeWeb::getNamedResource (BiomeWeb::namedResourceList[i], size);
            std::vector<std::byte> bytes ((size_t) size);
            std::memcpy (bytes.data(), data, (size_t) size);
            const auto ext = name.fromLastOccurrenceOf (".", false, false);
            const char* type = ext == "html" ? "text/html" : ext == "css" ? "text/css" : ext == "js" ? "text/javascript" : ext == "ttf" ? "font/ttf" : "text/plain";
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
    return new BiomeEditor (static_cast<BiomeProcessor&> (p));
}

//==============================================================================
BiomeSounds::BiomeSounds (BiomeProcessor& p)
    : bank (p, bankDefs (p), kSlotSeconds), folder (p, {}, kTiles, kSlotSeconds)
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
    g.drawText ("A FOLDER, OR FILES ON A TILE (SHORT ONES SHARE A TILE)", 16, 12, getWidth() - 32, 20, juce::Justification::centredLeft, false);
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
    : Editor (p, [] { sk::ui::EditorSpec s { "Bio", "me", "an ambience made only of your own sounds",
                                            "BIOME", "3D AMBIENCE CREATOR", { "" }, sk::ui::Emblem::leaf, 3, "BOOK IV", 4, 6 };
                      s.stage = { kWide, kHigh }; return s; }()),
      typed (p),
      activity (p, pActivity, "Activity"), variation (p, pVariation, "Variation"), height (p, pHeight, "Height"),
      room (p, pRoom, "Room"), air (p, pAir, "Air"), level (p, pLevel, "Level"),
      env (p, pEnv, 7), ceiling (p, pCeiling, "Ceiling"),
      follow (p, pFollow, "Follow Timeline"), lock (p, p.lockParam(), "Lock Randomness"), phones (p, p.headphonesParam(), "Headphones")
{
    soundsButton.setTooltip ("Your sounds: choose a folder, or drop files on a tile. A place with no sound is silent.");
    soundsButton.onClick = [this] { if (onSounds) onSounds(); };
    rollButton.setTooltip ("Roll a new ambience from the same sounds: other times, cuts and places, from now on.");
    rollButton.onClick = [this] { proc.reroll(); };
    for (juce::Component* c : std::initializer_list<juce::Component*> { &activity, &variation, &height, &room, &air, &level, &env, &ceiling, &follow, &lock, &phones, &soundsButton, &rollButton })
        addAndMakeVisible (c);
    enableLightMode();
    finish();
}

void BiomeFrame::layoutStage()
{
    auto rail = [] (int x, std::initializer_list<juce::Component*> dials)
    {
        int y = hole.getY() + 6;
        for (auto* d : dials) { d->setBounds (x, y, 92, 112); y += 140; }
    };
    rail (22, { &activity, &variation, &height });
    rail (kWide - 22 - 92, { &room, &air, &level });
    soundsButton.setBounds (18, hole.getBottom() - 30, 100, 28);
    rollButton.setBounds (kWide - 118, hole.getBottom() - 30, 100, 28);
    env.setBounds (hole.getX() - 8, hole.getBottom() + 14, hole.getWidth() + 16, 24);
    const int y = hole.getBottom() + 46;
    follow.setBounds (hole.getX(), y, 170, 22);
    lock.setBounds (hole.getX() + 188, y, 170, 22);
    phones.setBounds (hole.getX() + 376, y, 140, 22);
    ceiling.setBounds (hole.getRight() - 230, y - 2, 230, 26);
}

void BiomeFrame::paintStage (juce::Graphics& g)
{
    // the two rails, and the frame round the middle
    skc::softPanel (g, { 14.0f, (float) hole.getY() - 4.0f, 108.0f, (float) hole.getHeight() + 8.0f }, 8.0f, false, false);
    skc::softPanel (g, { (float) kWide - 122.0f, (float) hole.getY() - 4.0f, 108.0f, (float) hole.getHeight() + 8.0f }, 8.0f, false, false);
    const auto r = hole.toFloat().expanded (5.0f);
    g.setColour (skc::brass.withAlpha (0.75f)); g.strokePath (sk::gm::cut (r, 12.0f), juce::PathStrokeType (1.6f));
    g.setColour (skc::brass.withAlpha (0.3f)); g.strokePath (sk::gm::cut (r.expanded (4.0f), 14.0f), juce::PathStrokeType (1.0f));
    for (float y : { r.getY() - 2.0f, r.getBottom() + 2.0f }) sk::gm::hollowDiamond (g, { r.getCentreX(), y }, 6.0f, skc::brass, skc::bg);
}

void BiomeFrame::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    int placed = 0; for (int i = 0; i < kSounds; ++i) placed += typed.getParam (pOn0 + i) > 0.5f;
    labels.add ("SOUNDS"); values.add (juce::String (placed) + " of " + juce::String (kSounds));
    labels.add ("FILES"); values.add (juce::String (view.files));
    rightLabel = "PLAYED"; rightValue = juce::String (view.fired);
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
    setResizeLimits ((int) (BiomeFrame::kWide * 0.75f), (int) (BiomeFrame::kHigh * 0.75f), (int) (BiomeFrame::kWide * 2.2f), (int) (BiomeFrame::kHigh * 2.2f));
    if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) BiomeFrame::kWide / (double) BiomeFrame::kHigh);
    setSize (juce::roundToInt (BiomeFrame::kWide * sc), juce::roundToInt (BiomeFrame::kHigh * sc));
    ready = true;
    if (web == nullptr) showSounds (true);
    startTimerHz (20);
}

void BiomeEditor::resized()
{
    const float sc = (float) getWidth() / (float) BiomeFrame::kWide;
    frame.setTransform (juce::AffineTransform::scale (sc));
    frame.setBounds (0, 0, BiomeFrame::kWide, BiomeFrame::kHigh);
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
    if (show) { sounds = std::make_unique<BiomeSounds> (proc); frame.addAndMakeVisible (*sounds); }
    else sounds.reset();
   #if JUCE_WEB_BROWSER
    if (web != nullptr) web->setVisible (! show);
   #endif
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
            auto& p = safe->proc;
            p.state->state.setProperty ("sampleFolder", files[0].getParentDirectory().getFullPathName(), nullptr);
            const bool loop = p.getParam (pLoop0 + sound) > 0.5f;
            const auto kit = tileKit (loopsOf (p));
            const int tiles = loop ? 1 : std::min (kSpotSlots, files.size());
            std::vector<juce::Array<juce::File>> part ((size_t) tiles);
            for (int i = 0; i < files.size(); ++i) part[(size_t) (i % tiles)].add (files[i]);
            safe->clearSound (sound);
            std::vector<sk::render::SlotLoad> loads; juce::String error;
            std::vector<std::pair<int, juce::StringArray>> named;
            for (int t = 0; t < tiles; ++t)
            {
                const int slot = spotFirst (sound) + t;
                std::vector<sk::render::SlotLoad> out; juce::StringArray names; juce::Array<juce::File> left; juce::String err;
                const bool ok = kit.load (part[(size_t) t], slot, nullptr, out, names, left, err);
                if (err.isNotEmpty() && error.isEmpty()) error = err;
                if (! ok || out.empty()) continue;
                for (auto& l : out) loads.push_back (std::move (l));
                named.push_back ({ slot, names });
            }
            if (! loads.empty()) sk::render::setMemorySlots (p, loads);
            for (auto& n : named) sk::ui::setTileNames (p, n.first, n.second);
            if (error.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Sounds", error);
        });
}

void BiomeEditor::clearSound (int sound)
{
    std::vector<sk::render::SlotLoad> none;
    for (int k = 0; k < kSpotSlots; ++k) none.push_back ({ spotFirst (sound) + k, {}, 48000.0, 0.0f });
    sk::render::setMemorySlots (proc, none);
    for (int k = 0; k < kSpotSlots; ++k)
    {
        sk::ui::setTileNames (proc, spotFirst (sound) + k, {});
        proc.state->state.setProperty ("bankFolder" + juce::String (spotFirst (sound) + k), "", nullptr);
    }
}

void BiomeEditor::command (const juce::var& m)
{
    const auto t = m.getProperty ("t", {}).toString();
    const int i = m.getProperty ("i", -1), s = m.getProperty ("s", -1);
    const bool sound = s >= 0 && s < kSounds;
    if (t == "ready")
    {
        auto* h = new juce::DynamicObject();
        static const char* const names[] = { "lvl", "den", "rng", "pit", "at", "when", "wid", "cat", "loop" };
        static const int bases[] = { pLvl0, pDen0, pRng0, pPit0, pSpread0, pWhen0, pWid0, pCat0, pLoop0 };
        for (int k = 0; k < 9; ++k) h->setProperty (names[k], help (bases[k]));
        static const char* const global[] = { "env", "room", "air", "variation", "activity", "height", "hour", "island", "level", "ceiling" };
        static const int at[] = { pEnv, pRoom, pAir, pVariation, pActivity, pHeight, pHour, pIsland, pLevel, pCeiling };
        for (int k = 0; k < 10; ++k) h->setProperty (global[k], help (at[k]));
   #if JUCE_WEB_BROWSER
        if (web != nullptr) web->emitEventIfBrowserIsVisible ("help", juce::var (h));
   #endif
        pageReady = true;
    }
    else if (t == "set" && i >= 0 && i < kNumParams)
    {
        if (i != pYaw) frame.touched();      // (turning the camera is not an edit to undo)
        proc.setParamFromUi (i, (float) (double) m.getProperty ("v", 0.0));
    }
    else if (t == "begin" || t == "end") frame.holdUndo (t == "begin");
    else if (t == "load" && sound) loadFiles (s);
    else if (t == "clear" && sound) clearSound (s);
    else if (t == "sounds") showSounds (true);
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
    return juce::var (o);
}

void BiomeEditor::timerCallback()
{
    proc.copyView (view);
    frame.setView (view);
    if (sounds != nullptr) sounds->setLengths (std::vector<float> (view.slotLen.begin(), view.slotLen.end()));
   #if JUCE_WEB_BROWSER
    else if (web != nullptr && pageReady) web->emitEventIfBrowserIsVisible ("state", state());
   #endif
}
