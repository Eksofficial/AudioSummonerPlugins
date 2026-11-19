#include "GoblinGateEditor.h"

using namespace ggt;
using sk::cantrip::rgb;

namespace
{
    void gatePalette()
    {
        auto& P = sk::cantrip::pal();
        P.panel = juce::Colour (0xff17140d); P.edge = juce::Colour (0xff4f4a2c); P.gold = juce::Colour (0xffd9a441);
        P.ink = juce::Colour (0xfff0ead2); P.dim = juce::Colour (0xffa39c7c); P.well = juce::Colour (0xff0d0b07);
        P.btn = juce::Colour (0xff4f7a2a); P.btnInk = juce::Colour (0xfff6ffe6);
    }

    std::map<char, uint32_t> goblinColours()
    {
        return { { 'g', rgb (0x6fb43a) }, { 'G', rgb (0x4a8226) }, { 'e', rgb (0xffe14a) }, { 'm', rgb (0x2a1208) },
                 { 'b', rgb (0x7a5230) }, { 'B', rgb (0x55381e) }, { 'k', rgb (0x2e2216) }, { 'r', rgb (0xd9a441) }, { 'R', rgb (0x8a6420) } };
    }

    constexpr uint32_t kStone = 0xff5b5650, kStoneHi = 0xff6f6a62, kStoneLo = 0xff403c37, kMortar = 0xff2e2b27;
}

// Both channels into memory in one go (left in slot 0, right in slot 1). One
// call, because a load only reaches the engine on its next audio block.
void ggt::setStereoSound (GoblinGateProcessor& proc, const std::vector<float>& L, const std::vector<float>& R, double rate, float peak)
{
    std::vector<float> audio, meta { (float) rate, 2.0f };
    const bool has = ! L.empty();
    for (const auto* ch : { &L, &R })
    {
        audio.insert (audio.end(), ch->begin(), ch->end());
        meta.insert (meta.end(), { (float) ch->size(), has ? peak : 0.0f, has ? 1.0f : 0.0f });
    }
    proc.loadMemory (std::move (audio), std::move (meta));
}

juce::AudioProcessorEditor* GoblinGateTraits::createEditor (sk::SkProcessorBase& p)
{
    gatePalette();
    return sk::cantrip::makeEditor<GoblinGateEditor> (static_cast<GoblinGateProcessor&> (p));
}

//==============================================================================
GateScene::GateScene (GoblinGateProcessor& p) : Scene (p), typed (p)
{
    const auto c = goblinColours();
    runA = sk::cantrip::makeSprite ({
        "g......g", "gg....gg", ".gggggg.", ".geggeg.", ".gggggg.", "..gmmg..", ".bbbbbb.", "gbbbbbbg", "..b..b..", ".k....k." }, c);
    runB = sk::cantrip::makeSprite ({
        "g......g", "gg....gg", ".gggggg.", ".geggeg.", ".gggggg.", "..gmmg..", ".bbbbbb.", "gbbbbbbg", "..bb.b..", "..kk.k.." }, c);
    fallen = sk::cantrip::makeSprite ({
        "..........", "..........", "..........", "kb.gg.....", "kbbgeg..gg", "kbbgggggg.", ".bbgmg..g.", "..........", }, c);
    crawlSpr = sk::cantrip::makeSprite ({
        "g......g.", ".gggggg..", ".geggegbb", "kbgggggbbk", }, c);
    setRepaintsOnMouseActivity (false);
}

float GateScene::openness() const { return juce::jlimit (0.0f, 1.0f, (param (pSpeed) + 36.0f) / 72.0f); }

void GateScene::setSpeed (float st) { typed.setParamFromUi (pSpeed, juce::jlimit (-36.0f, 36.0f, st)); }

int GateScene::goblinAt (juce::Point<float> p) const
{
    for (int i = (int) goblins.size() - 1; i >= 0; --i)
    {
        const auto& g = goblins[(size_t) i];
        if (p.x >= g.x - 2 && p.x <= g.x + 11 && p.y >= g.y - 12 && p.y <= g.y + 1) return i;
    }
    return -1;
}

void GateScene::update (float dt)
{
    typed.copyView (view);
    const float open = openness();
    gateNow += (open - gateNow) * juce::jmin (1.0f, dt * 6.0f);
    const float st = param (pSpeed);
    // the wheel shows the setting (a quarter turn per octave), and spins while the tape plays
    const float targetA = st / 12.0f * juce::MathConstants<float>::halfPi;
    wheelAngle += (targetA - wheelAngle) * juce::jmin (1.0f, dt * 10.0f);
    msgT -= dt;

    // goblins: more and faster the wider the gate (and while the tape plays)
    const float ratio = std::pow (2.0f, st / 12.0f);
    const bool playing = view.playing;
    spawnT -= dt;
    if (spawnT <= 0.0f && goblins.size() < 16 && view.hasSound)
    {
        Goblin g;
        g.crawl = open < 0.14f;
        g.y = 97.0f + (float) rnd.nextInt (4);
        g.speed = (g.crawl ? 5.0f : 10.0f) * std::sqrt (ratio) * (playing ? 1.8f : 1.0f) * (0.8f + 0.4f * rnd.nextFloat());
        g.phase = rnd.nextFloat();
        g.carry = rnd.nextFloat() < 0.7f;
        g.x = 86.0f + rnd.nextFloat() * 8.0f;
        goblins.push_back (g);
        spawnT = (playing ? 0.35f : 1.6f) / (0.12f + open) * (0.7f + 0.6f * rnd.nextFloat());
    }
    for (auto& g : goblins)
    {
        if (g.trip >= 0.0f) { g.trip += dt; if (g.trip > 1.3f) g.trip = -1.0f; continue; }
        if (g.salute >= 0.0f) { g.salute += dt; if (g.salute > 0.6f) g.salute = -1.0f; continue; }
        g.x += g.speed * dt;
        g.phase += dt * g.speed * 0.12f;
    }
    goblins.erase (std::remove_if (goblins.begin(), goblins.end(), [] (const Goblin& g) { return g.x > 230.0f; }), goblins.end());
    for (auto& p : puffs) { p.t += dt; p.y -= dt * 10.0f; }
    puffs.erase (std::remove_if (puffs.begin(), puffs.end(), [] (const Puff& p) { return p.t > 1.0f; }), puffs.end());
}

void GateScene::render (sk::cantrip::Pix& px)
{
    const int W = px.width();
    const float open = gateNow;

    // night sky and far hills
    for (int y = 0; y < 96; ++y)
    {
        const float k = (float) y / 96.0f;
        const auto c = juce::Colour (0xff141b2e).interpolatedWith (juce::Colour (0xff2a2a3a), k);
        px.rect (0, y, W, 1, c.getARGB());
    }
    for (int i = 0; i < 18; ++i) px.set ((i * 53) % W, 4 + (i * 29) % 30, (i % 3 == 0) ? rgb (0xf0ead2) : rgb (0x8a90a8));
    for (int x = 0; x < W; ++x)
    {
        const int h = 74 + (int) (6.0 * std::sin (x * 0.045) + 3.0 * std::sin (x * 0.13 + 1.0));
        px.rect (x, h, 1, 96 - h, rgb (0x1c2120));
    }
    // ground
    px.rect (0, 96, W, 30, rgb (0x3b2f1f));
    for (int x = 0; x < W; x += 7) px.set (x + ((x / 7) % 3), 98 + (x % 5), rgb (0x4e3e28));

    // ---- the wall and the gate ----
    const int wx0 = 58, wx1 = 126, wy0 = 22, gx0 = 76, gx1 = 108, gy0 = 46;
    px.rect (wx0, wy0, wx1 - wx0, 96 - wy0, kStone);
    for (int y = wy0; y < 96; y += 6)
    {
        px.rect (wx0, y, wx1 - wx0, 1, kMortar);
        for (int x = wx0 + (((y - wy0) / 6) % 2 ? 0 : 6); x < wx1; x += 12) px.rect (x, y, 1, 6, kMortar);
        for (int x = wx0; x < wx1; x += 12) px.set (x + 3, y + 2, kStoneHi);
    }
    // battlements
    for (int x = wx0; x < wx1; x += 10) px.rect (x, wy0 - 6, 6, 6, kStone), px.rect (x, wy0 - 6, 6, 1, kStoneHi);
    // the dark opening, arched
    for (int y = gy0 - 8; y < 96; ++y)
        for (int x = gx0; x < gx1; ++x)
        {
            const float cx = (gx0 + gx1) * 0.5f, r = (gx1 - gx0) * 0.5f;
            if (y < gy0 && (x - cx) * (x - cx) + (y - gy0) * (y - gy0) * 2.2f > r * r) continue;
            px.set (x, y, rgb (0x0b0906));
        }
    // eyes in the dark behind the gate: more when it's open
    {
        juce::Random er (7);
        const int n = 2 + (int) (open * 7.0f);
        for (int i = 0; i < n; ++i)
        {
            const int ex = gx0 + 3 + er.nextInt (gx1 - gx0 - 8), ey = gy0 + 4 + er.nextInt (40);
            if (std::fmod ((float) time * 0.7f + (float) i * 0.37f, 3.0f) < 0.12f) continue;   // blink
            px.set (ex, ey, rgb (0xffe14a)); px.set (ex + 3, ey, rgb (0xffe14a));
        }
    }
    // the portcullis: its bottom edge rises with the speed
    {
        const int bottom = gy0 - 8 + (int) std::lround ((96 - (gy0 - 8)) * (1.0f - open));
        for (int x = gx0 + 2; x < gx1; x += 5)
        {
            px.rect (x, gy0 - 8, 1, bottom - (gy0 - 8), rgb (0x8a8478));
            px.set (x, bottom, rgb (0xc8c0b0)); px.set (x, bottom + 1, rgb (0x8a8478));
        }
        for (int y = gy0 - 6; y < bottom; y += 6) px.rect (gx0, y, gx1 - gx0, 1, rgb (0x6a655c));
    }
    // wall edges
    px.rect (wx0, wy0, 1, 96 - wy0, kStoneLo); px.rect (wx1 - 1, wy0, 1, 96 - wy0, kStoneLo);

    // ---- the wheel lever and its chain ----
    {
        const float a = wheelAngle + (view.playing ? (float) time * 2.0f * view.rate : 0.0f);
        // chain from the portcullis to the wheel
        const int chainY = gy0 - 6;
        for (int x = gx1; x < (int) wheelX; x += 2) px.set (x, chainY + ((x / 2) % 2), rgb (0xa8a090));
        // post
        px.rect ((int) wheelX - 2, (int) wheelY, 4, 96 - (int) wheelY, rgb (0x5a3c20));
        const uint32_t rim = hoverWheel || draggingWheel ? rgb (0xf0c060) : rgb (0xa07a3a);
        for (int i = 0; i < 90; ++i)
        {
            const float t = juce::MathConstants<float>::twoPi * (float) i / 90.0f;
            px.set ((int) std::lround (wheelX + std::cos (t) * wheelR), (int) std::lround (wheelY + std::sin (t) * wheelR), rim);
            px.set ((int) std::lround (wheelX + std::cos (t) * (wheelR - 1)), (int) std::lround (wheelY + std::sin (t) * (wheelR - 1)), rgb (0x6a4a22));
        }
        for (int s = 0; s < 6; ++s)
        {
            const float t = a + juce::MathConstants<float>::twoPi * (float) s / 6.0f;
            for (float r = 2.0f; r < wheelR - 1.0f; r += 0.7f)
                px.set ((int) std::lround (wheelX + std::cos (t) * r), (int) std::lround (wheelY + std::sin (t) * r), rgb (0x8a6430));
        }
        // handle knobs on the rim
        for (int s = 0; s < 6; ++s)
        {
            const float t = a + juce::MathConstants<float>::twoPi * (float) s / 6.0f;
            const int hx = (int) std::lround (wheelX + std::cos (t) * (wheelR + 2)), hy = (int) std::lround (wheelY + std::sin (t) * (wheelR + 2));
            px.rect (hx - 1, hy - 1, 2, 2, rim);
        }
        px.rect ((int) wheelX - 2, (int) wheelY - 2, 4, 4, rgb (0xd9a441));
    }

    // ---- goblins ----
    for (const auto& g : goblins)
    {
        const int x = (int) std::lround (g.x), y = (int) std::lround (g.y);
        if (g.trip >= 0.0f)
        {
            px.sprite (fallen, x - 1, y - fallen.h + 1);
            if (g.trip < 0.6f && std::fmod ((float) time * 10.0f, 2.0f) < 1.0f) px.text ("*", x + 2, y - 15, rgb (0xffe14a), 0);
            continue;
        }
        if (g.crawl) { px.sprite (crawlSpr, x, y - crawlSpr.h + 1); continue; }
        const int hop = g.salute >= 0.0f ? (int) (4.0f * std::sin (g.salute / 0.6f * juce::MathConstants<float>::pi)) : 0;
        const bool frameB = std::fmod (g.phase, 1.0f) > 0.5f;
        px.sprite (frameB ? runB : runA, x, y - runA.h + 1 - hop);
        if (g.carry)   // the reel it carries
        {
            const int rx = x + 9, ry = y - 9 - hop;
            px.rect (rx, ry, 4, 4, rgb (0xd9a441)); px.set (rx + 1, ry + 1, rgb (0x2a1208)); px.set (rx + 2, ry + 2, rgb (0x8a6420));
        }
    }
    for (const auto& p : puffs)
        px.text (p.text, (int) p.x, (int) p.y, rgb (0xf0ead2), rgb (0x000000));

    // ---- the tape: your sound along the bottom ----
    {
        const int ty = 106, th = 16, tx0 = 4, tw = W - 8;
        px.rect (tx0 - 1, ty - 1, tw + 2, th + 2, rgb (0x0d0b07));
        px.rect (tx0, ty, tw, th, rgb (0x2a1f14));
        if (view.recording)
        {
            const int w = (int) (tw * view.recProgress);
            px.rect (tx0, ty, w, th, rgb (0x6a2418));
            if (std::fmod ((float) time, 1.0f) < 0.5f) px.rect (tx0 + w, ty, 2, th, rgb (0xe04a2c));
        }
        else if (! peaks.empty())
        {
            const int mid = ty + th / 2;
            for (int i = 0; i < tw; ++i)
            {
                const float v = peaks[(size_t) juce::jmin ((int) peaks.size() - 1, i * (int) peaks.size() / tw)];
                const int h = juce::jmax (1, (int) std::lround (v * (th / 2 - 1)));
                const bool played = view.playing && (float) i / (float) tw < view.progress;
                px.rect (tx0 + i, mid - h, 1, 2 * h, played ? rgb (0xffe14a) : rgb (0x8fbf5a));
            }
            if (view.playing) px.rect (tx0 + (int) (tw * view.progress), ty, 1, th, rgb (0xf0ead2));
        }
        // sprocket holes
        for (int x = tx0 + 2; x < tx0 + tw; x += 8) { px.set (x, ty + 1, rgb (0x0d0b07)); px.set (x, ty + th - 2, rgb (0x0d0b07)); }
    }

    // ---- readouts ----
    {
        const float st = param (pSpeed);
        const float ratio = std::pow (2.0f, st / 12.0f);
        const juce::String sp = "X" + juce::String (ratio, ratio < 1.0f ? 3 : 2) + "  " + (st >= 0.0f ? "+" : "") + juce::String (st, 2) + " ST";
        px.text (sp, 4, 4, rgb (0xd9a441));
        if (param (pLoop) > 0.5f) px.text ("[LOOP]", W - 42, 4, rgb (0xd9a441));
        juce::String line;
        if (msgT > 0.0f) line = msg;
        else if (view.recording) line = "RECORDING " + juce::String (view.recProgress * Dsp::kMaxSeconds, 1) + " S";
        else if (view.armed) line = "ARMED: PLAY YOUR TRACK";
        else if (! view.hasSound) line = "ARM INPUT OR DROP A SOUND";
        else if (view.playing) line = (param (pLoop) > 0.5f ? "LOOPING... CLICK TO STOP" : "LISTENING... CLICK TO STOP");
        else line = "CLICK THE GATE TO LISTEN";
        px.text (line, 4, 13, rgb (0xf0ead2));
    }
}

void GateScene::sceneDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (overWheel (p))
    {
        draggingWheel = true;
        dragY0 = p.y;
        dragSt0 = param (pSpeed);
        return;
    }
    const int gi = goblinAt (p);
    if (gi >= 0)
    {
        auto& g = goblins[(size_t) gi];
        if (e.mods.isPopupMenu())
        {
            // steady it: fewer stumbles
            g.salute = 0.0f; g.trip = -1.0f;
            typed.setParamFromUi (pStumble, juce::jmax (0.0f, param (pStumble) - 8.0f));
            puffs.push_back ({ g.x, g.y - 18.0f, 0.0f, "OK!" });
        }
        else
        {
            g.trip = 0.0f;
            typed.setParamFromUi (pStumble, juce::jmin (100.0f, param (pStumble) + 8.0f));
            puffs.push_back ({ g.x - 2.0f, g.y - 18.0f, 0.0f, "OOF" });
        }
        return;
    }
    if (! e.mods.isPopupMenu() && p.y < 104.0f)
    {
        if (view.hasSound) typed.sendCommand (cmdPlay);
        else say ("NOTHING TO PLAY YET");
    }
}

void GateScene::sceneDrag (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (! draggingWheel) return;
    const bool fine = e.mods.isShiftDown();
    float st = dragSt0 + (dragY0 - p.y) * (fine ? 0.05f : 0.6f);
    if (! fine) st = std::round (st);
    setSpeed (st);
}

void GateScene::sceneUp (juce::Point<float>, const juce::MouseEvent&) { draggingWheel = false; }

void GateScene::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float step = e.mods.isShiftDown() ? 0.1f : 1.0f;
    const float dir = (w.deltaY != 0.0f ? w.deltaY : w.deltaX) > 0.0f ? 1.0f : -1.0f;
    float st = param (pSpeed) + dir * step;
    if (! e.mods.isShiftDown()) st = std::round (st);
    setSpeed (st);
}

bool GateScene::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void GateScene::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

//==============================================================================
void GateChip::paint (juce::Graphics& g)
{
    const auto& P = sk::cantrip::pal();
    const bool have = hasSound && hasSound();
    const bool isBusy = busy && busy();
    const bool ready = have && file && file().existsAsFile();
    g.fillAll (P.well);
    g.setColour (isMouseButtonDown() || (isMouseOver() && ready) ? P.ink : P.gold.withAlpha (ready ? 1.0f : 0.5f));
    g.drawRect (getLocalBounds(), 2);
    // a little scroll
    g.setColour (P.gold.withAlpha (ready ? 1.0f : 0.4f));
    g.fillRect (8, 5, 3, 12); g.fillRect (19, 5, 3, 12);
    g.setColour (P.ink.withAlpha (ready ? 0.9f : 0.35f));
    g.fillRect (11, 7, 8, 8);
    const juce::String t = ! have ? "NO SOUND" : (isBusy && ! ready ? "CRANKING..." : "DRAG TO DAW");
    sk::cantrip::drawText (g, t, 30, 4, 2, ready ? P.ink : P.dim);
    if (isBusy && ready)
    {
        const float a = (float) (juce::Time::getMillisecondCounter() % 1000) / 1000.0f;
        g.setColour (P.gold.withAlpha (0.4f + 0.4f * std::sin (a * juce::MathConstants<float>::twoPi)));
        g.fillRect (getWidth() - 9, getHeight() / 2 - 2, 4, 4);
    }
}

//==============================================================================
GoblinGateEditor::GoblinGateEditor (GoblinGateProcessor& p)
    : Editor (p, { "Goblin Gate", sk::ui::Emblem::gate,
                   "Tape-pitch any sound. Press ARM INPUT and play your track: the next sound is recorded (stereo, up to 30 s; it stops after a "
                   "silence or when you press it again). Or drop a file on the gate. Crank the wheel to set the tape speed: pitch and time move "
                   "together, like a tape or record, up to three octaves either way (Shift: fine). Click the gate to listen, then drag the scroll "
                   "into your DAW. Click a goblin to trip it (the tape stumbles), right-click one to steady it.", true }),   // (ribbonUp: the long title would run the CANTRIP ribbon under the preset bar)
      typed (p), gate (p)
{
    setScene (gate);
    bar (pSpeed);
    bar (pWow, "Wow");
    bar (pRamp);
    bar (pLoop, "Loop");
    armButton = &button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    placeUnder (chip);
    setting (pRampTime);
    setting (pStumble);
    setting (pSilence, "Silence Stop");
    setting (pLevel);
    setting (pDry);
    setting (pCeiling);
    outputSettings();
    settingButton ("FORGET", [this] { forget(); });
    settingButton ("LOAD FILE", [this] { browse(); });

    gate.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (! loadFile (f, err)) gate.say (err.toUpperCase().substring (0, 36), 3.5f);
    };
    chip.hasSound = [this] { return gate.view.hasSound; };
    chip.file = [this] { return gate.view.hasSound && ! dirty && ! renderer.busy() ? renderer.latest() : juce::File(); };   // only the current version
    chip.busy = [this] { return renderer.busy() || dirty; };
    chip.onDragged = [this] (const juce::File& f) { const juce::ScopedLock sl (session->lock); session->kept.addIfNotAlreadyThere (f.getFullPathName()); };
    refreshPeaks();
}

GoblinGateEditor::~GoblinGateEditor()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

juce::String GoblinGateEditor::soundName() const
{
    const auto n = typed.state->state.getProperty ("soundName", "").toString();
    return n.isNotEmpty() ? n : juce::String ("Recorded");
}

// A stereo file into the two slots, kept exactly as it is (no trimming, so it lines up again in your DAW).
bool GoblinGateEditor::loadFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) { error = "Can't read that file"; return false; }
    if (reader->sampleRate < 1000.0 || reader->lengthInSamples < 16) { error = "That file is empty"; return false; }
    const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (Dsp::kMaxSeconds * reader->sampleRate));
    const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
    juce::AudioBuffer<float> buf (2, n);
    buf.clear();
    reader->read (&buf, 0, n, 0, true, chans > 1);
    if (chans == 1) buf.copyFrom (1, 0, buf, 0, 0, n);
    std::vector<float> L (buf.getReadPointer (0), buf.getReadPointer (0) + n), R (buf.getReadPointer (1), buf.getReadPointer (1) + n);
    const float peak = juce::jmax (buf.getMagnitude (0, 0, n), buf.getMagnitude (1, 0, n));
    if (peak < 1.0e-5f) { error = "That file is silent"; return false; }
    setStereoSound (typed, L, R, reader->sampleRate, peak);
    typed.state->state.setProperty ("soundName", file.getFileNameWithoutExtension(), nullptr);
    if (reader->lengthInSamples > n) gate.say ("CUT TO THE FIRST 30 S", 3.0f);
    dirty = true;
    return true;
}

void GoblinGateEditor::forget()
{
    setStereoSound (typed, {}, {}, typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0, 0.0f);
    typed.state->state.setProperty ("soundName", "", nullptr);
    dirty = true;
}

void GoblinGateEditor::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            if (! loadFile (f, err)) gate.say (err.toUpperCase().substring (0, 36), 3.5f);
        });
}

void GoblinGateEditor::refreshPeaks()
{
    std::vector<float> a, m;
    typed.readMemory (a, m);
    gate.peaks.clear();
    if (m.size() < 5 || m[2] < 1.0f) return;
    const int len = juce::jmin ((int) m[2], (int) a.size());
    const int lenR = m.size() >= 8 ? juce::jmin ((int) m[5], (int) a.size() - len) : 0;
    const int bins = 216;
    gate.peaks.assign ((size_t) bins, 0.0f);
    float pk = 1.0e-6f;
    for (int b = 0; b < bins; ++b)
    {
        const int s0 = (int) ((juce::int64) b * len / bins), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * len / bins));
        float v = 0.0f;
        for (int i = s0; i < s1 && i < len; ++i)
        {
            v = juce::jmax (v, std::abs (a[(size_t) i]));
            if (i < lenR) v = juce::jmax (v, std::abs (a[(size_t) (len + i)]));
        }
        gate.peaks[(size_t) b] = v;
        pk = juce::jmax (pk, v);
    }
    for (auto& v : gate.peaks) v = std::sqrt (v / pk);
}

void GoblinGateEditor::tick()
{
    const auto& v = gate.view;
    if (armButton != nullptr)
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));

    if (lastCaptures >= 0 && v.captures != lastCaptures) typed.state->state.setProperty ("soundName", "Recorded", nullptr);
    lastCaptures = v.captures;
    if (v.memVersion != lastMem) { lastMem = v.memVersion; refreshPeaks(); dirty = true; }

    // re-render a moment after the last change
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n) { auto* b = static_cast<const unsigned char*> (data); for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; } };
    for (int i = 0; i < kNumParams; ++i) { const float p = typed.getParam (i); mixIn (&p, sizeof p); }
    const unsigned int sd = typed.currentSeed();
    mixIn (&sd, sizeof sd);
    mixIn (&lastMem, sizeof lastMem);
    if (h != lastHash) { lastHash = h; dirty = true; quietTicks = 0; }
    else ++quietTicks;
    if (dirty && quietTicks >= 3 && ! v.recording)
    {
        dirty = false;
        if (v.hasSound) requestRender();
    }
    chip.repaint();
}

void GoblinGateEditor::requestRender()
{
    std::vector<float> params ((size_t) kNumParams);
    for (int i = 0; i < kNumParams; ++i) params[(size_t) i] = typed.getParam (i);
    std::vector<float> a, m;
    typed.readMemory (a, m);
    const unsigned int sd = typed.currentSeed();
    const double rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
    const float st = params[(size_t) pSpeed];
    const juce::String speed = (st >= 0.0f ? "+" : "") + (std::abs (st - std::round (st)) < 0.005f ? juce::String (juce::roundToInt (st)) : juce::String (st, 2)) + " st";
    const auto folder = sk::render::renderFolder ("Goblin Gate");
    const auto name = juce::File::createLegalFileName ("Goblin Gate - " + soundName() + " - " + speed + " - "
                                                       + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    renderer.request ([params, a, m, sd, rate, folder, name, sess] (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<float> L, R;
        if (! renderTape (a, m, params, sd, rate, cancel, L, R)) return false;
        out = folder.getChildFile (name + ".wav");
        if (! sk::render::writeWav (out, L, R, m.size() >= 1 && m[0] > 1000.0f ? (double) m[0] : rate)) return false;
        const juce::ScopedLock sl (sess->lock);
        sess->written.add (out.getFullPathName());
        while (sess->written.size() > 4)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

void GoblinGateEditor::footer (juce::String& left, juce::String& right)
{
    const auto& v = gate.view;
    const float st = typed.getParam (pSpeed);
    const float ratio = std::pow (2.0f, st / 12.0f);
    if (v.hasSound)
        left = soundName() + "  " + juce::String (v.seconds, 1) + " s > " + juce::String (v.seconds / ratio, 1) + " s";
    else
        left = "No sound yet";
    right = "x" + juce::String (ratio, 2) + "  " + (st >= 0.0f ? "+" : "") + juce::String (st, 1) + " st";
}
