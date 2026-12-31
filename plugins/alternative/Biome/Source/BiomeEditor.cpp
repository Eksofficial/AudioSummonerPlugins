#include "BiomeEditor.h"
#if JUCE_WEB_BROWSER
 #include "BiomeWeb.h"
#endif
#include <cstring>

using namespace bio;

namespace
{
    constexpr int kBar = 44, kWide = 1180, kHigh = 760;

    void biomePalette()
    {
        // moss and bark: a living green on a dark forest ground
        skc::grimoireAccent() = { juce::Colour (0xff8fc46a), juce::Colour (0xffe3f2cf), juce::Colour (0xffc7b27a), juce::Colour (0xff0d1710) };
    }
    juce::Colour barFill()   { return sk::lightmode::on() ? juce::Colour (0xffece4d2) : juce::Colour (0xff101712); }
    juce::Colour barInk()    { return sk::lightmode::on() ? juce::Colour (0xff2a2416) : juce::Colour (0xffece6d8); }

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
    folder.setBounds (r.removeFromTop (30).removeFromLeft (520));
    r.removeFromTop (8);
    bank.setBounds (r.removeFromTop (std::min (r.getHeight(), kSounds * 30)).removeFromLeft (760));
}

//==============================================================================
BiomeEditor::BiomeEditor (BiomeProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
{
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

    presetBox.setTextWhenNothingSelected ("Your presets");
    presetBox.onChange = [this] { if (const int id = presetBox.getSelectedId(); id > 0) proc.applyPreset (id - 1); };
    saveButton.onClick = [this] { savePreset(); };
    deleteButton.onClick = [this]
    {
        const int i = presetBox.getSelectedId() - 1;
        if (i >= 0 && proc.isUserPreset (i)) { proc.deleteUserPreset (i); refreshPresets(); }
    };
    rollButton.onClick = [this] { proc.reroll(); };
    rollButton.setTooltip ("Roll a new ambience from the same sounds: other times, cuts and places, from now on.");
    soundsButton.setClickingTogglesState (true);
    soundsButton.onClick = [this] { showSounds (soundsButton.getToggleState()); };
    soundsButton.setTooltip ("Your sounds: choose a folder, or drop files on a tile. A place with no sound is silent.");
    lightButton.onClick = [this] { sk::lightmode::set (! sk::lightmode::on()); resized(); sendLookAndFeelChange(); repaint(); };
    lockButton.setTooltip ("The same ambience every time you play from the same place.");
    followButton.setTooltip (help (pFollow));
    phonesButton.setTooltip ("Binaural, on a stereo track. On a 5.1 or 7.1 track the sound follows the speakers.");
    for (juce::Component* c : std::initializer_list<juce::Component*> { &presetBox, &saveButton, &deleteButton, &rollButton, &soundsButton, &lightButton, &lockButton, &followButton, &phonesButton })
        addAndMakeVisible (c);
    auto link = [this] (const char* id, juce::ToggleButton& b)
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (id));
        return param != nullptr ? std::make_unique<juce::ButtonParameterAttachment> (*param, b) : nullptr;
    };
    lockLink = link ("lock", lockButton); followLink = link ("followTransport", followButton); phonesLink = link ("headphones", phonesButton);
    refreshPresets();

    setResizable (true, true);
    setResizeLimits (900, 600, 2400, 1500);
    setSize (kWide, kHigh);
    if (web == nullptr) showSounds (true);
    startTimerHz (20);
}

void BiomeEditor::paint (juce::Graphics& g)
{
    g.fillAll (barFill());
    g.setColour (barInk()); g.setFont (titleFont());
    g.drawText ("BIOME", 14, 0, 110, kBar, juce::Justification::centredLeft, false);
    if (web == nullptr)
    {
        g.setFont (titleFont().withHeight (13.0f));
        g.drawText ("The island needs Microsoft's WebView2 runtime. Your sounds still play.", getLocalBounds().removeFromBottom (24), juce::Justification::centred, false);
    }
    for (auto* b : { &lockButton, &followButton, &phonesButton }) b->setColour (juce::ToggleButton::textColourId, barInk()), b->setColour (juce::ToggleButton::tickColourId, barInk()), b->setColour (juce::ToggleButton::tickDisabledColourId, barInk().withAlpha (0.5f));
}

void BiomeEditor::resized()
{
    auto bar = getLocalBounds().removeFromTop (kBar).reduced (6, 8);
    bar.removeFromLeft (112);
    auto put = [&bar] (juce::Component& c, int w) { c.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (6); };
    put (presetBox, 180); put (saveButton, 52); put (deleteButton, 60); bar.removeFromLeft (8);
    put (rollButton, 80); put (soundsButton, 80);
    lightButton.setBounds (bar.removeFromRight (56)); bar.removeFromRight (6);
    phonesButton.setBounds (bar.removeFromRight (112)); followButton.setBounds (bar.removeFromRight (130)); lockButton.setBounds (bar.removeFromRight (140));
    const auto body = getLocalBounds().withTrimmedTop (kBar);
   #if JUCE_WEB_BROWSER
    if (web != nullptr) web->setBounds (body);
   #endif
    if (sounds != nullptr) sounds->setBounds (body);
}

bool BiomeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void BiomeEditor::showSounds (bool show)
{
    if (show == (sounds != nullptr)) { soundsButton.setToggleState (show, juce::dontSendNotification); return; }
    if (show) { sounds = std::make_unique<BiomeSounds> (proc); addAndMakeVisible (*sounds); }
    else sounds.reset();
    soundsButton.setToggleState (show, juce::dontSendNotification);
   #if JUCE_WEB_BROWSER
    if (web != nullptr) web->setVisible (! show);
   #endif
    resized();
}

void BiomeEditor::refreshPresets()
{
    proc.refreshUserPresets();
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.numPresets(); ++i)
        if (proc.isUserPreset (i)) presetBox.addItem (proc.presetName (i), i + 1);
}

void BiomeEditor::savePreset()
{
    auto box = std::make_shared<juce::AlertWindow> ("Save preset", "The places and settings (your sounds are kept with the project).", juce::MessageBoxIconType::NoIcon, this);
    box->addTextEditor ("name", presetBox.getText(), "Name");
    box->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    box->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
   #if JUCE_WEB_BROWSER
    if (web != nullptr) web->setVisible (false);
   #endif
    box->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<BiomeEditor> (this), box] (int result)
    {
        if (safe == nullptr) return;
   #if JUCE_WEB_BROWSER
        if (safe->web != nullptr) safe->web->setVisible (safe->sounds == nullptr);
   #endif
        const auto name = box->getTextEditorContents ("name").trim();
        if (result != 1 || name.isEmpty()) return;
        safe->proc.saveUserPreset (name);
        safe->refreshPresets();
    }), false);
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
    else if (t == "set" && i >= 0 && i < kNumParams) proc.setParamFromUi (i, (float) (double) m.getProperty ("v", 0.0));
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
    if (sounds != nullptr) sounds->setLengths (std::vector<float> (view.slotLen.begin(), view.slotLen.end()));
   #if JUCE_WEB_BROWSER
    else if (web != nullptr && pageReady) web->emitEventIfBrowserIsVisible ("state", state());
   #endif
}
