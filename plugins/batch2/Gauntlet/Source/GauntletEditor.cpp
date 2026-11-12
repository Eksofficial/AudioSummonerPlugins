#include "GauntletEditor.h"

using namespace gnt;

namespace
{
    // map geometry (the Codex map is 540 x 360)
    constexpr float kCx = 275.0f, kLineY = 284.0f, kTopY = 20.0f, kDepth = 1.6f;
    constexpr int kLaneKeys[kAllLanes] = { 'D', 'F', 'J', 'K', ' ' };
    const char* const kKeyNames[kAllLanes] = { "D", "F", "J", "K", "SPC" };
    const char* const kResultNames[4] = { "PERFECT", "GOOD", "LATE", "MISS" };
    const char* const kHeatTiers[4] = { "TUBE", "FUZZ", "FOLD", "CRUSH" };
    const char* const kRuneNames[5] = { "", "REVERSE", "RATCHET", "TAPE STOP", "PITCH DIVE" };
    const char* const kRoman[4] = { "I", "II", "III", "IV" };

    juce::String utf8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

    float approach (float x, float target, float rate, float dt) { return x + (target - x) * (1.0f - std::exp (-rate * dt)); }

    juce::String fmtNum (long long v)
    {
        juce::String s ((juce::int64) std::llabs (v)), out;
        for (int i = 0; i < s.length(); ++i)
        {
            if (i > 0 && (s.length() - i) % 3 == 0) out << " ";
            out << s.substring (i, i + 1);
        }
        return v < 0 ? "-" + out : out;
    }

    juce::String stars (int n)
    {
        juce::String s;
        for (int i = 0; i < 3; ++i) s << utf8 (i < n ? "\xe2\x98\x85" : "\xe2\x98\x86");
        return s;
    }

    bool keyDown (int code)
    {
        if (juce::KeyPress::isKeyCurrentlyDown (code)) return true;
        if (code >= 'A' && code <= 'Z') return juce::KeyPress::isKeyCurrentlyDown (code - 'A' + 'a');
        return false;
    }

    int laneForKey (int code)
    {
        if (code >= 'a' && code <= 'z') code = code - 'a' + 'A';
        for (int l = 0; l < kAllLanes; ++l) if (kLaneKeys[l] == code) return l;
        return -1;
    }

    juce::String trialText (int kind, int lane, int target, int total)
    {
        char b[96];
        const char* ln = kLaneNames[juce::jlimit (0, kAllLanes - 1, lane)];
        const char* f = kTrialText[juce::jlimit (0, kNumTrials - 1, kind)];
        switch (kind)
        {
            case trHitLane: std::snprintf (b, sizeof (b), f, target, total, ln); break;
            case trNoLate:  std::snprintf (b, sizeof (b), f, target, ln); break;
            default:        std::snprintf (b, sizeof (b), f, target); break;
        }
        return juce::String (b);
    }

    // "Wisp: a Perfect ..." -> lane part and the rest
    void perkParts (int perk, juce::String& lanePart, juce::String& text)
    {
        const juce::String t (kPerkText[juce::jlimit (0, kNumPerks - 1, perk)]);
        lanePart = t.upToFirstOccurrenceOf (":", false, false);
        text = t.fromFirstOccurrenceOf (":", false, false).trim();
    }

    int perkLane (int perk)
    {
        switch (perk)
        {
            case perkGhostEcho: case perkPitchTide: return laneWisp;
            case perkChoir: return laneWell;
            case perkKiln: case perkEmberRain: return laneBrazier;
            case perkDoubleCast: case perkBoneEcho: return laneBones;
            case perkRune: return laneRune;
            default: return -1;   // Fury
        }
    }

    void gauntletPalette()
    {
        // Classic: black and gold (the Lorenz look), ice for the Well, ember for alerts
        skc::classic() = { juce::Colour (0xff070605), juce::Colour (0xff0f0d0a), juce::Colour (0xff070506), juce::Colour (0xff2e2618),
                           juce::Colour (0xff4a3d26), juce::Colour (0xffe9dcc0), juce::Colour (0xff8a7a5c), juce::Colour (0xffd8b06a),
                           juce::Colour (0xff7fb8ff), juce::Colour (0xffd2641c), juce::Colour (0xff3a2a14), juce::Colour (0xfffff4dc),
                           juce::Colour (0xffff7a2a), juce::Colour (0xff0f0d0a), juce::Colour (0xff3a2c14) };
        // Grimoire: gold
        skc::grimoireAccent() = { juce::Colour (0xffd8a85a), juce::Colour (0xfff0c878), juce::Colour (0xff7fb8ff), juce::Colour (0xff22160a) };
    }

    ink::Palette lanePalette (const ink::Palette& base, int lane)
    {
        auto p = base;
        switch (lane)
        {
            case laneWisp:    p.deep = juce::Colour (0xff6a4a18); p.amber = juce::Colour (0xffd8a848); p.gold = juce::Colour (0xfff6dc9a); p.hot = juce::Colour (0xfffffbef); break;
            case laneWell:    p.deep = juce::Colour (0xff0e2a5a); p.amber = juce::Colour (0xff2f6fd0); p.gold = juce::Colour (0xff8cc4ff); p.hot = juce::Colour (0xffeaf6ff); break;
            case laneBrazier: break;   // ember
            case laneBones:   p.deep = juce::Colour (0xff3c3530); p.amber = juce::Colour (0xffa89c8c); p.gold = juce::Colour (0xffe8e0d0); p.hot = juce::Colours::white; break;
            default:          p.deep = juce::Colour (0xff3a0410); p.amber = juce::Colour (0xffb0102a); p.gold = juce::Colour (0xffff5a5a); p.hot = juce::Colour (0xffffe0e0); break;
        }
        return p;
    }
}

juce::AudioProcessorEditor* GauntletTraits::createEditor (sk::SkProcessorBase& p)
{
    gauntletPalette();
    return sk::ui::makeEditor<GauntletEditor> (static_cast<GauntletProcessor&> (p));
}

//==============================================================================
GauntletStage::GauntletStage (GauntletProcessor& p) : MapBase (p), typed (p)
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
    sprites.build (64, 192);
    palGrimoire = grimoire::on();
    pal = ink::Palette::forStyle();
    for (int l = 0; l < kAllLanes; ++l) lanePal[(size_t) l] = lanePalette (pal, l);
    laneCol = { juce::Colour (0xfff3e2b0), juce::Colour (0xff7fb8ff), juce::Colour (0xffff7a2a), juce::Colour (0xffe8e4dc), juce::Colour (0xffe0203a) };

    lzp.heads = 4; lzp.trail = 240; lzp.speed = 0.5f; lzp.chaos = 0.1f; lzp.camSpeed = 0.12f; lzp.camSway = 0.55f; lzp.tilt = 0.18f;
    lorenz.set (lzp);
    lorenz.reset (typed.currentSeed() | 1u);
    prevAge.fill (1.0e6f);
    prevResult.fill (-1);
    startTimerHz (fps);
}

GauntletStage::~GauntletStage()
{
    releaseAll();
}

//==============================================================================
// Geometry: the highway is a perspective plane; t = 0 at the strike line, 1 at the top.
float GauntletStage::depthScale (float t) const { return 1.0f / (1.0f + juce::jmax (-0.35f, t) * kDepth); }

float GauntletStage::yAt (float t) const
{
    const float s1 = depthScale (1.0f);
    return kLineY - (kLineY - kTopY) * (1.0f - depthScale (t)) / (1.0f - s1);
}

float GauntletStage::laneX (int lane, float s) const
{
    return kCx + ((float) lane + 0.5f - (float) lanesShown() * 0.5f) * laneWidth() * s;
}

float GauntletStage::laneEdge (int edge, float s) const
{
    return kCx + ((float) edge - (float) lanesShown() * 0.5f) * laneWidth() * s;
}

juce::Point<float> GauntletStage::notePos (int lane, float t) const
{
    return { laneX (lane, depthScale (t)), yAt (t) };
}

int GauntletStage::laneAt (juce::Point<float> p) const
{
    if (p.y < kTopY - 6.0f || p.y > kLineY + 72.0f) return -1;
    const float s1 = depthScale (1.0f);
    const float s = p.y >= kLineY ? 1.0f : 1.0f - (kLineY - p.y) * (1.0f - s1) / (kLineY - kTopY);
    const int n = lanesShown();
    const int l = (int) std::floor ((p.x - kCx) / (laneWidth() * juce::jmax (0.05f, s)) + (float) n * 0.5f);
    return l >= 0 && l < n ? l : -1;
}

juce::Rectangle<float> GauntletStage::offerCard (int slot) const
{
    const int n = juce::jlimit (1, 3, view.offerCount);
    const float w = 100.0f, gap = 6.0f, x0 = kCx - ((float) n * w + (float) (n - 1) * gap) * 0.5f;
    return { x0 + (float) slot * (w + gap), 42.0f, w, 116.0f };
}

juce::Rectangle<float> GauntletStage::offerLater() const { return { kCx - 46.0f, 164.0f, 92.0f, 17.0f }; }

//==============================================================================
// Input
void GauntletStage::strike (int lane, bool down)
{
    return;   // the Familiar plays; the player does not
    if (lane < 0 || lane >= kAllLanes) return;
    typed.postEvent (evStrike, (float) lane, down ? 1.0f : 0.0f);
}

void GauntletStage::releaseAll()
{
    for (int l = 0; l < kAllLanes; ++l)
        if (keyHeld[(size_t) l]) { keyHeld[(size_t) l] = false; strike (l, false); }
    if (steering) { typed.postEvent (evSteer, steerSent < 0.0f ? steerStart : steerSent, 0.0f); steering = false; }
    if (mouseLane >= 0) { strike (mouseLane, false); mouseLane = -1; }
    steerOnly = false;
}

void GauntletStage::pickOffer (int slot)
{
    if (! view.offerOpen || slot < 0 || slot >= view.offerCount) return;
    const int perk = view.offer[(size_t) slot];
    if (perk >= 0 && perk < kNumPerks) typed.setParamFromUi (pPerkGhost + perk, 1.0f);   // perks are parameters (renders hear them)
    typed.postEvent (evPickPerk, (float) slot);
    view.offerOpen = false;   // (until the next view says so)
    hoverCard = -1;
}

void GauntletStage::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    mouse = e.position;
    if (view.offerOpen)
    {
        for (int i = 0; i < view.offerCount; ++i)
            if (offerCard (i).contains (e.position)) { pickOffer (i); return; }
        if (offerLater().contains (e.position)) { typed.postEvent (evDismissOffer); view.offerOpen = false; return; }
    }
    const int lane = laneAt (e.position);
    if (lane < 0 || (lane == laneRune && ! view.boss)) return;
    steerStart = juce::jlimit (0.0f, 1.0f, view.wellPath);
    steerSent = -1.0f;
    steering = false;
    if (e.mods.isPopupMenu()) { steerOnly = true; return; }   // right-drag: steer the Well without striking
    mouseLane = lane;
    strike (lane, true);
}

void GauntletStage::mouseDrag (const juce::MouseEvent& e)
{
    mouse = e.position;
    if (mouseLane != laneWell && ! steerOnly) return;
    const auto d = e.position - e.mouseDownPosition;
    if (! steering && d.getDistanceFromOrigin() < 3.0f) return;
    const float v = juce::jlimit (0.0f, 1.0f, steerStart + (d.x - d.y) / 180.0f);   // right or up: brighter
    if (std::abs (v - steerSent) < 0.002f) return;
    steering = true;
    steerSent = v;
    typed.postEvent (evSteer, v, 1.0f);
}

void GauntletStage::mouseUp (const juce::MouseEvent&)
{
    if (steering) typed.postEvent (evSteer, steerSent, 0.0f);
    steering = false;
    steerOnly = false;
    if (mouseLane >= 0) strike (mouseLane, false);
    mouseLane = -1;
}

void GauntletStage::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    int h = -1;
    if (view.offerOpen)
        for (int i = 0; i < view.offerCount; ++i) if (offerCard (i).contains (e.position)) h = i;
    hoverCard = h;
    const int lane = laneAt (e.position);
    setMouseCursor (h >= 0 || lane >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void GauntletStage::mouseExit (const juce::MouseEvent&) { mouse = { -100.0f, -100.0f }; hoverCard = -1; }

bool GauntletStage::keyPressed (const juce::KeyPress& k)
{
    const int code = k.getKeyCode();
    if (k.getModifiers().isCommandDown() || k.getModifiers().isCtrlDown()) return false;   // Undo / Redo belong to the editor
    if (view.offerOpen)
    {
        if (code >= '1' && code <= '3') { pickOffer (code - '1'); return true; }
        if (code == juce::KeyPress::escapeKey) { typed.postEvent (evDismissOffer); view.offerOpen = false; return true; }
    }
    const int lane = laneForKey (code);
    if (lane == laneRune && ! view.boss) return false;   // Space stays the host's transport unless the Rune is awake
    if (lane >= 0)
    {
        // the strike itself goes out in keyStateChanged (down and up); this catches a missed one
        if (! keyHeld[(size_t) lane]) { keyHeld[(size_t) lane] = true; strike (lane, true); }
        return true;
    }
    return false;
}

bool GauntletStage::keyStateChanged (bool)
{
    bool ours = false;
    for (int l = 0; l < kAllLanes; ++l)
    {
        if (l == laneRune && ! view.boss && ! keyHeld[(size_t) l]) continue;
        const bool d = keyDown (kLaneKeys[l]);
        if (d != keyHeld[(size_t) l])
        {
            keyHeld[(size_t) l] = d;
            strike (l, d);
            ours = true;
        }
    }
    return ours;
}

void GauntletStage::focusLost (juce::Component::FocusChangeType)
{
    releaseAll();
}

juce::String GauntletStage::getTooltip()
{
    if (view.offerOpen)
        for (int i = 0; i < view.offerCount; ++i)
            if (offerCard (i).contains (mouse) && view.offer[(size_t) i] >= 0)
                return juce::String (kPerkNames[view.offer[(size_t) i]]) + ": " + kPerkText[view.offer[(size_t) i]] + " Click (or press " + juce::String (i + 1) + ") to take it.";
    if (mouse.x < 132.0f)
        return "The run: your streak, Fury tier and score. Below it, this round's trial (rounds are 8 bars): clear it and choose a perk. "
               "Three rounds at 90 % or more wake the Hungering Rune.";
    if (mouse.x > 424.0f)
        return "Fury layers: each fills toward the streak tier that switches it on (the FURY page turns them off). Then the lanes: "
               "Brazier heat, Bones runes (three strikes cast one), the Well's path, the Wisp echoes, the Tone. At the bottom, the take.";
    return "Strike the rings as they reach the gold line: keys D F J K (click the window first) or click a lane. Hold for held notes. "
           "Drag on the Well lane, or right-drag anywhere, to steer its path. In a boss round Space strikes the ??? lane. "
           "Lanes you leave alone are played by the take, or the Familiar.";
}

//==============================================================================
void GauntletStage::banner (const juce::String& text, juce::Colour c, float seconds)
{
    bannerText = text; bannerCol = c; bannerAge = 0.0f; bannerLife = seconds;
}

void GauntletStage::spawnBloom (int lane, float energy, float x, float y)
{
    int slot = 0;
    float oldest = -1.0f;
    for (int i = 0; i < kMaxBlooms; ++i)
    {
        if (! blooms[(size_t) i].b.alive()) { slot = i; break; }
        if (blooms[(size_t) i].b.age > oldest) { oldest = blooms[(size_t) i].b.age; slot = i; }
    }
    ink::Bloom::Params bp;
    bp.energy = juce::jlimit (0.1f, 1.5f, energy);
    bp.hue = lane == laneBrazier ? juce::jlimit (-1.0f, 1.0f, view.heat * 2.0f - 1.0f) : 0.0f;
    bp.life = 1.0f + 0.8f * juce::jmin (1.0f, energy);
    bp.curl = 1.0f;
    bp.tendrils = (int) (36.0f + 36.0f * juce::jmin (1.0f, energy));
    bloomSeed = bloomSeed * 1664525u + 1013904223u;
    auto& s = blooms[(size_t) slot];
    s.b.start (bp, bloomSeed);
    s.x = x; s.y = y; s.lane = juce::jlimit (0, kAllLanes - 1, lane);
    s.radius = 36.0f + 46.0f * juce::jmin (1.2f, energy);
}

void GauntletStage::tick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastMs > 0.0 ? (float) juce::jlimit (0.0, 0.1, (now - lastMs) * 0.001) : 1.0f / (float) fps;
    lastMs = now;

    haveView = typed.copyView (view) || haveView;
    // keep the engine's journal acknowledged (it stops recording after a second without);
    // only while the engine runs (its clock moves), so a stalled host does not fill the event queue
    if (haveView && view.beat != lastBeat)
    {
        typed.postEvent (evJournalAck, (float) (view.journalSeq & kSeqMask));
        lastBeat = view.beat;
    }

    // keys let go while the host kept the key-up from us
    for (int l = 0; l < kAllLanes; ++l)
        if (keyHeld[(size_t) l] && ! keyDown (kLaneKeys[l])) { keyHeld[(size_t) l] = false; strike (l, false); }
    if (! hasKeyboardFocus (false) && (keyHeld[0] || keyHeld[1] || keyHeld[2] || keyHeld[3] || keyHeld[4])) releaseAll();

    if (grimoire::on() != palGrimoire)
    {
        palGrimoire = grimoire::on();
        pal = ink::Palette::forStyle();
        for (int l = 0; l < kAllLanes; ++l) lanePal[(size_t) l] = lanePalette (pal, l);
    }

    if (! isShowing()) return;
    clock += dt;

    // strikes in the view: a bloom on every Perfect (yours full size, the Familiar's small and rationed)
    familiarBloomIn -= dt;
    for (int l = 0; l < lanesShown(); ++l)
    {
        const float age = view.resultAge[(size_t) l];
        const bool fresh = age < 0.25f && age + 0.02f < prevAge[(size_t) l];
        prevAge[(size_t) l] = age;
        if (! fresh || view.lastResult[(size_t) l] != qPerfect) continue;
        const int own = view.owner[(size_t) l];
        float energy = own == Conductor::ownPlayer ? 1.0f : (own == Conductor::ownTake ? 0.8f : 0.4f);
        if (own == Conductor::ownFamiliar || own == Conductor::ownNone)
        {
            if (familiarBloomIn > 0.0f) continue;
            familiarBloomIn = 0.35f;
        }
        energy *= 0.8f + 0.05f * (float) view.tier;
        spawnBloom (l, energy, laneX (l, 1.0f), kLineY);
    }

    // run events: banners, Ascension, the Fall, the boss
    if (view.ascension && ! prevAsc)
    {
        banner ("A S C E N S I O N", pal.hot, 3.0f);
        for (int l = 0; l < kLanes; ++l) spawnBloom (l, 1.2f, laneX (l, 1.0f), kLineY);
    }
    if (view.falling && ! prevFall) banner ("THE FALL", pal.hudDim, 1.6f);
    if (view.boss && ! prevBoss) banner ("THE HUNGERING RUNE WAKES", laneCol[laneRune], 3.0f);
    if (prevRoundsEnded >= 0 && view.roundsEnded != prevRoundsEnded)
        banner (view.lastCleared ? "ROUND CLEARED  " + stars (view.lastStars) : "ROUND OVER  " + stars (view.lastStars), pal.gold, 2.4f);
    if (view.bossResult != prevBossResult && view.bossResult != 0)
        banner (view.bossResult > 0 ? "THE RUNE IS BEATEN" : "DEVOURED", view.bossResult > 0 ? pal.hot : laneCol[laneRune], 3.0f);
    prevAsc = view.ascension; prevFall = view.falling; prevBoss = view.boss;
    prevRoundsEnded = view.roundsEnded; prevBossResult = view.bossResult;
    bannerAge += dt;

    updateInk (dt);

    // frame rate follows the paint cost (60 when cheap, else 30)
    if (++fpsCheck >= 60)
    {
        fpsCheck = 0;
        const int want = (avgMs < 3.5f && q.level == 0) ? 60 : 30;
        if (want != fps) { fps = want; startTimerHz (fps); }
    }
}

void GauntletStage::updateInk (float dt)
{
    const float tier = (float) view.tier;
    ascAmt = approach (ascAmt, view.ascension ? 1.0f : 0.0f, 3.0f, dt);
    fallAmt = approach (fallAmt, view.falling ? 1.0f : 0.0f, view.falling ? 7.0f : 1.2f, dt);
    const float ph = view.beat - std::floor (view.beat);
    beatPulse = std::exp (-ph * 6.0f);

    // the attractor: faster and fuller with the tier, spun up by Ascension;
    // the Fall drops rho below the chaos threshold so the wings spiral into two points
    const float rhoT = 28.0f + 4.0f * ascAmt - 15.0f * fallAmt;
    rhoNow = approach (rhoNow, rhoT, view.falling ? 5.0f : 0.9f, dt);
    const float speedT = (0.35f + 0.11f * (tier - 1.0f) + 1.4f * ascAmt) * (1.0f - 0.7f * fallAmt);
    speedNow = approach (speedNow, speedT, 2.0f, dt);
    const float levelT = juce::jlimit (0.25f, 1.0f, (0.5f + 0.04f * tier + 0.2f * view.tone) * (1.0f - ascAmt) + ascAmt) * (1.0f - 0.55f * fallAmt);
    levelNow = approach (levelNow, levelT, 3.0f, dt);
    swayNow = approach (swayNow, 0.55f + 0.9f * ascAmt, 1.5f, dt);

    lzp.rho = rhoNow;
    lzp.speed = speedNow;
    lzp.heads = ascAmt > 0.5f ? 8 : juce::jlimit (3, 7, 3 + view.tier / 2);
    lzp.trail = (int) (200.0f + 16.0f * tier + 120.0f * ascAmt);
    lzp.chaos = 0.1f + (view.overheat ? 0.35f : 0.0f) + 0.15f * fallAmt;
    lzp.camSpeed = 0.1f + 0.03f * tier + 0.4f * ascAmt;
    lzp.camSway = swayNow;
    lorenz.set (lzp);
    lorenz.step (dt);

    for (auto& s : blooms) s.b.step (dt);

    // Ascension keeps the line burning
    if (ascAmt > 0.5f)
    {
        ambientBloomIn -= dt;
        if (ambientBloomIn <= 0.0f)
        {
            ambientBloomIn = 0.45f;
            const int l = (int) (bloomSeed >> 7) % kLanes;
            spawnBloom (l, 0.7f, laneX (l, 1.0f), kLineY - 6.0f);
        }
    }
}

void GauntletStage::adapt (float ms)
{
    // as ink::Backdrop: smoothed paint time, quality down fast, up slowly
    const float budgetMs = 7.0f;
    avgMs = avgMs * 0.85f + ms * 0.15f;
    if (avgMs > budgetMs) { underCount = 0; if (++overCount >= 6 && q.level < 3) { ++q.level; overCount = 0; } }
    else if (avgMs < budgetMs * 0.45f) { overCount = 0; if (++underCount >= 90 && q.level > 0) { --q.level; underCount = 0; } }
    else { overCount = 0; underCount = 0; }
}

//==============================================================================
void GauntletStage::paint (juce::Graphics& g)
{
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    g.setColour (pal.bg);
    g.fillRect (b);

    // Ascension: the floor lights up from the line
    if (ascAmt > 0.01f)
    {
        g.setGradientFill (juce::ColourGradient (pal.gold.withAlpha (0.22f * ascAmt), kCx, kLineY, pal.gold.withAlpha (0.0f), kCx + 330.0f, kLineY, true));
        g.fillRect (b);
    }

    // the attractor behind the highway
    {
        ink::Palette lz = pal;
        lz.gold = pal.gold.interpolatedWith (pal.hot, 0.55f * ascAmt).interpolatedWith (pal.hudDim, 0.6f * fallAmt);
        lz.amber = pal.amber.interpolatedWith (pal.hudDim, 0.5f * fallAmt);
        const float shrink = 1.0f - 0.2f * fallAmt;
        const juce::Rectangle<float> area (kCx - 150.0f * shrink, 8.0f + 20.0f * fallAmt, 300.0f * shrink, 280.0f * shrink);
        ink::drawLorenz (g, lorenz, area, lz, sprites, q, levelNow, &scratch);
    }

    drawHighway (g);
    drawNotes (g);
    drawLine (g);

    for (auto& s : blooms)
        if (s.b.alive())
            ink::drawBloom (g, s.b, { s.x, s.y }, s.radius, lanePal[(size_t) s.lane], sprites, q, &scratch);

    if (haveView) drawResults (g);   // before the first view the zeroed results read as four PERFECTs
    drawLeftHud (g);
    drawRightHud (g);

    if (fallAmt > 0.01f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.32f * fallAmt));
        g.fillRect (b);
    }
    if (view.devouring || (view.boss && view.hunger > 0.6f))
    {
        const float a = (view.devouring ? 0.45f : 0.2f) * (0.6f + 0.4f * beatPulse);
        g.setGradientFill (juce::ColourGradient (laneCol[laneRune].withAlpha (0.0f), b.getCentreX(), b.getCentreY(),
                                                 laneCol[laneRune].withAlpha (a), b.getRight(), b.getBottom(), true));
        g.fillRect (b);
    }

    drawBanner (g);
    if (view.offerOpen) drawOffer (g);

    if (! haveView)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));   // backing: the Lorenz trail runs through here
        g.fillRoundedRectangle (juce::Rectangle<float> (kCx - 62.0f, 138.0f, 124.0f, 20.0f), 4.0f);
        g.setColour (pal.hudDim);
        g.setFont (ink::hudFont (10.0f));
        g.drawText ("waiting for audio", juce::Rectangle<float> (kCx - 100.0f, 140.0f, 200.0f, 16.0f), juce::Justification::centred, false);
    }

    endClip (g);
    adapt ((float) (juce::Time::getMillisecondCounterHiRes() - t0));
}

void GauntletStage::drawHighway (juce::Graphics& g)
{
    const int n = lanesShown();
    const float s1 = depthScale (1.0f), yTop = yAt (1.0f);
    const float lineAlpha = (0.16f + 0.35f * ascAmt) * (1.0f - 0.6f * fallAmt);

    // lit lanes: held keys, the ??? lane, an overheating Brazier
    for (int l = 0; l < n; ++l)
    {
        float a = 0.0f;
        juce::Colour c = laneCol[(size_t) l];
        if (view.down[(size_t) l] || keyHeld[(size_t) l]) a += 0.09f;
        a += 0.05f * view.meter[(size_t) l];
        if (l == laneRune) a += 0.05f + 0.08f * view.hunger;
        if (l == laneBrazier && view.overheat) { a += 0.06f + 0.06f * std::sin (clock * 40.0f); c = juce::Colour (0xffff3a1a); }
        if (l == laneWell && view.steering) a += 0.05f;
        if (a <= 0.004f) continue;
        juce::Path quad;
        quad.addQuadrilateral (laneEdge (l, 1.0f), kLineY, laneEdge (l + 1, 1.0f), kLineY, laneEdge (l + 1, s1), yTop, laneEdge (l, s1), yTop);
        g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jmin (0.4f, a)), 0.0f, kLineY, c.withAlpha (0.0f), 0.0f, yTop, false));
        g.fillPath (quad);
    }

    // beat rungs across the plane (bars brighter)
    const float ahead = juce::jmax (0.25f, view.aheadBeats);
    for (int k = (int) std::floor (view.beat) + 1; (float) k <= view.beat + ahead && k < (int) std::floor (view.beat) + 18; ++k)
    {
        const float t = ((float) k - view.beat) / ahead;
        const float s = depthScale (t), y = yAt (t);
        g.setColour (pal.gold.withAlpha ((k % 4 == 0 ? 0.14f : 0.06f) * (1.0f - 0.5f * t) * (1.0f - 0.6f * fallAmt)));
        g.drawLine (laneEdge (0, s), y, laneEdge (n, s), y, 1.0f);
    }

    // lane edges
    for (int e = 0; e <= n; ++e)
    {
        const bool outer = e == 0 || e == n;
        g.setColour (pal.gold.withAlpha (lineAlpha * (outer ? 1.4f : 0.8f)));
        g.drawLine (laneEdge (e, 1.0f), kLineY, laneEdge (e, s1), yTop, outer ? 1.1f : 0.8f);
    }
}

void GauntletStage::drawNotes (juce::Graphics& g)
{
    const int n = lanesShown();
    const float ahead = juce::jmax (0.25f, view.aheadBeats);
    juce::Path hp;
    for (int l = 0; l < n; ++l)
    {
        const auto c = laneCol[(size_t) l];
        const int cnt = juce::jlimit (0, Dsp::View::kNotes, view.noteCount[(size_t) l]);
        for (int i = 0; i < cnt; ++i)
        {
            const auto& nt = view.notes[(size_t) l][(size_t) i];
            const float t = nt.in / ahead;
            if (t > 1.1f || t < -0.32f) continue;
            const bool struck = nt.result >= qPerfect && nt.result <= qLate;
            const bool missed = nt.result == qMiss;
            const float baseA = (nt.predicted ? 0.5f : 1.0f) * (1.0f - 0.5f * fallAmt);

            // held notes: a curved path from the head to the tail
            if (nt.hold)
            {
                const float tEnd = nt.open ? 1.1f : (nt.in + nt.len) / ahead;
                const float tHead = struck ? juce::jmax (0.0f, t) : t;
                if (tEnd > tHead && tEnd > -0.3f)
                {
                    hp.clear();
                    const float tb = juce::jlimit (-0.3f, 1.1f, tEnd);
                    constexpr int kSeg = 12;
                    for (int k = 0; k <= kSeg; ++k)
                    {
                        const float tk = tHead + (tb - tHead) * (float) k / (float) kSeg;
                        const float s = depthScale (tk);
                        float dx = std::sin (tk * 4.0f + (float) (nt.id % 13) * 0.7f) * laneWidth() * 0.16f * s;
                        if (l == laneWell) dx += (view.wellPath - 0.5f) * laneWidth() * (view.steering ? 0.9f : 0.5f) * s * (1.0f - (float) k / (float) kSeg);
                        const juce::Point<float> p (laneX (l, s) + dx, yAt (tk));
                        if (k == 0) hp.startNewSubPath (p); else hp.lineTo (p);
                    }
                    const float a = baseA * (missed ? 0.25f : 1.0f);
                    g.setColour (c.withAlpha (0.16f * a));
                    g.strokePath (hp, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    g.setColour ((struck ? pal.hot.interpolatedWith (c, 0.4f) : c).withAlpha (0.85f * a));
                    g.strokePath (hp, juce::PathStrokeType (struck ? 2.2f : 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
            }

            const auto p = notePos (l, t);
            const float s = depthScale (t);
            const float r = (6.5f + 3.0f * nt.vel) * juce::jmin (1.3f, s);
            if (struck)
            {
                // a struck ring flares out past the line
                if (t < 0.0f)
                {
                    const float a = 1.0f - (-t) * 4.0f;
                    if (a > 0.0f)
                    {
                        const float rr = r * (1.0f + (-t) * 8.0f);
                        g.setColour (pal.hot.interpolatedWith (c, 0.3f).withAlpha (a * baseA));
                        g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, 1.2f);
                    }
                }
                continue;
            }
            if (missed)
            {
                g.setColour (pal.hudDim.withAlpha (0.35f * baseA));
                g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.0f);
                continue;
            }
            const float near = juce::jlimit (0.0f, 1.0f, 1.0f - t * 4.0f);   // brighter as it reaches the line
            ink::glow (g, sprites.glow, p.x, p.y, r * (2.6f + 0.8f * near), c.withAlpha ((0.28f + 0.3f * near) * baseA));
            g.setColour (c.withAlpha (0.95f * baseA));
            g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, nt.predicted ? 0.8f : 1.4f * juce::jmax (0.7f, s));
            const float cr = r * 0.42f;
            g.setColour (pal.hot.withAlpha (0.9f * baseA));
            g.fillEllipse (p.x - cr, p.y - cr, cr * 2.0f, cr * 2.0f);
        }
    }
}

void GauntletStage::drawLine (juce::Graphics& g)
{
    const int n = lanesShown();
    const float x0 = laneEdge (0, 1.0f) - 8.0f, x1 = juce::jmin (laneEdge (n, 1.0f) + 8.0f, 424.0f);   // stop short of the right HUD column (x 430)
    const float pulse = 0.75f + 0.25f * beatPulse;
    g.setColour (pal.gold.withAlpha (0.12f * pulse + 0.15f * ascAmt));
    g.fillRect (x0, kLineY - 2.5f, x1 - x0, 5.0f);
    g.setColour (pal.gold.interpolatedWith (pal.hot, 0.4f * ascAmt).withAlpha (0.9f * pulse * (1.0f - 0.4f * fallAmt)));
    g.fillRect (x0, kLineY - 0.75f, x1 - x0, 1.5f);

    // the key discs
    for (int l = 0; l < n; ++l)
    {
        const auto c = laneCol[(size_t) l];
        const juce::Point<float> d (laneX (l, 1.0f), kLineY + 31.0f);
        const float r = 12.5f;
        const bool down = view.down[(size_t) l] || keyHeld[(size_t) l];
        ink::glow (g, sprites.glow, d.x, d.y, 30.0f, c.withAlpha (0.45f * view.meter[(size_t) l] + (down ? 0.25f : 0.0f)));
        g.setColour (pal.bg.withAlpha (0.85f));
        g.fillEllipse (d.x - r, d.y - r, r * 2.0f, r * 2.0f);
        if (down) { g.setColour (c.withAlpha (0.35f)); g.fillEllipse (d.x - r, d.y - r, r * 2.0f, r * 2.0f); }
        g.setColour (c.withAlpha (0.9f));
        g.drawEllipse (d.x - r, d.y - r, r * 2.0f, r * 2.0f, 1.2f);
        g.setColour (pal.hot.withAlpha (0.9f));
        g.setFont (ink::hudFont (l == laneRune ? 8.0f : 11.0f));
        g.drawText (kKeyNames[l], juce::Rectangle<float> (d.x - r, d.y - r, r * 2.0f, r * 2.0f), juce::Justification::centred, false);

        g.setColour (pal.hudDim);
        g.setFont (ink::hudFont (8.0f).withExtraKerningFactor (0.3f));
        g.drawText (juce::String (kLaneNames[l]).toUpperCase(), juce::Rectangle<float> (d.x - 36.0f, d.y + 14.0f, 72.0f, 11.0f), juce::Justification::centred, false);
        const int own = view.owner[(size_t) l];
        const char* ownName = own == Conductor::ownPlayer ? "YOU" : own == Conductor::ownTake ? "TAKE" : own == Conductor::ownFamiliar ? "FAMILIAR" : "";
        g.setColour (own == Conductor::ownPlayer ? pal.hot : (own == Conductor::ownTake ? pal.gold : pal.hudDim.withAlpha (0.7f)));
        g.setFont (ink::hudFont (7.0f).withExtraKerningFactor (0.2f));
        g.drawText (ownName, juce::Rectangle<float> (d.x - 36.0f, d.y + 25.0f, 72.0f, 9.0f), juce::Justification::centred, false);
    }
}

void GauntletStage::drawResults (juce::Graphics& g)
{
    for (int l = 0; l < lanesShown(); ++l)
    {
        const float age = view.resultAge[(size_t) l];
        const int r = view.lastResult[(size_t) l];
        if (age >= 0.7f || age < 0.0f || r < qPerfect || r > qMiss) continue;
        const int own = view.owner[(size_t) l];
        if (r == qMiss && own != Conductor::ownPlayer) continue;
        float a = 1.0f - age / 0.7f;
        if (own == Conductor::ownFamiliar || own == Conductor::ownNone) a *= 0.35f;
        const juce::Colour c = r == qPerfect ? pal.hot : r == qGood ? pal.gold : r == qLate ? pal.amber : pal.hudDim;
        g.setColour (c.withAlpha (a));
        g.setFont (ink::hudFont (r == qPerfect ? 11.0f : 9.5f).withExtraKerningFactor (0.35f));
        g.drawText (kResultNames[r], juce::Rectangle<float> (laneX (l, 1.0f) - 50.0f, kLineY - 30.0f - age * 26.0f, 100.0f, 14.0f), juce::Justification::centred, false);
    }
}

void GauntletStage::drawLeftHud (juce::Graphics& g)
{
    const auto eq = ink::lorenzHud (lorenz);
    juce::StringArray lines;
    for (int i = 1; i <= 3 && i < eq.size(); ++i) lines.add (eq[i]);
    lines.add (utf8 ("\xcf\x81 ") + juce::String (rhoNow, 1) + "   v " + juce::String (speedNow, 2));
    lines.add ("STREAK|" + juce::String (view.streak));
    lines.add ("FURY|" + juce::String (view.tier) + " / 8");
    lines.add ("SCORE|" + fmtNum (view.score));
    lines.add ("ROUND|" + fmtNum (view.roundScore));
    lines.add ("BEST|" + fmtNum (view.bestSong));
    const int li = juce::jlimit (0, 3, (int) std::lround (param (pLookahead)));
    lines.add ("AHEAD|" + (view.predicting ? juce::String ("PREDICT") : juce::String (kLookahead[li]).toUpperCase()) + (view.lookaheadPending ? "*" : ""));
    lines.add ("FAMILIAR|" + (param (pFamiliar) > 0.5f ? juce::String (juce::roundToInt (param (pSkill))) + "%" : juce::String ("OFF")));
    ink::drawHudText (g, { 12.0f, 12.0f, 108.0f, 200.0f }, lines, pal, 8.5f, 0.9f);

    // the round and its trial
    float y = 222.0f;
    if (view.round < 0) return;
    g.setFont (ink::hudFont (7.5f).withExtraKerningFactor (0.25f));
    if (view.boss)
    {
        g.setColour (laneCol[laneRune]);
        g.drawText ("THE RUNE HUNGERS", juce::Rectangle<float> (12.0f, y, 108.0f, 10.0f), juce::Justification::centredLeft, false);
        g.setColour (laneCol[laneRune].withAlpha (0.25f));
        g.fillRect (12.0f, y + 12.0f, 108.0f, 2.0f);
        g.setColour (laneCol[laneRune]);
        g.fillRect (12.0f, y + 12.0f, 108.0f * juce::jlimit (0.0f, 1.0f, view.hunger), 2.0f);
        y += 18.0f;
    }
    g.setColour (pal.hudDim);
    g.drawText ("ROUND " + juce::String (view.round + 1) + "   BAR " + juce::String (juce::jlimit (1, 8, 1 + (int) (view.roundPos * 8.0f))) + "/8",
                juce::Rectangle<float> (12.0f, y, 108.0f, 10.0f), juce::Justification::centredLeft, false);
    g.setColour (view.trialFailed ? pal.hudDim : pal.hud);
    g.setFont (ink::hudFont (8.5f));
    g.drawFittedText ("TRIAL " + trialText (view.trialKind, view.trialLane, view.trialTarget, view.trialTotal),
                      juce::Rectangle<float> (12.0f, y + 12.0f, 108.0f, 24.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
    const float frac = view.trialTarget > 0 ? juce::jlimit (0.0f, 1.0f, (float) view.trialCount / (float) view.trialTarget) : 0.0f;
    g.setColour (pal.hudDim.withAlpha (0.3f));
    g.fillRect (12.0f, y + 40.0f, 108.0f, 2.0f);
    g.setColour (view.trialFailed ? juce::Colour (0xff8a3a2a) : (view.trialDone ? pal.hot : pal.amber));
    g.fillRect (12.0f, y + 40.0f, 108.0f * frac, 2.0f);
    g.setColour (pal.hudDim);
    g.setFont (ink::hudFont (7.5f));
    g.drawText (juce::String (view.trialCount) + " / " + juce::String (view.trialTarget) + (view.trialDone ? "   DONE" : view.trialFailed ? "   FAILED" : ""),
                juce::Rectangle<float> (12.0f, y + 45.0f, 108.0f, 10.0f), juce::Justification::centredLeft, false);
    if (view.roundsEnded > 0)
        g.drawText ("LAST " + stars (view.lastStars) + "  " + juce::String (juce::roundToInt (view.lastAcc * 100.0f)) + "%",
                    juce::Rectangle<float> (12.0f, y + 58.0f, 108.0f, 10.0f), juce::Justification::centredLeft, false);
}

void GauntletStage::drawRightHud (juce::Graphics& g)
{
    const float x = 430.0f, w = 98.0f;
    float y = 14.0f;
    auto label = [&] (const juce::String& t, const juce::String& v, juce::Colour vc)
    {
        g.setFont (ink::hudFont (7.0f).withExtraKerningFactor (0.25f));
        g.setColour (pal.hudDim);
        g.drawText (t, juce::Rectangle<float> (x, y, w, 9.0f), juce::Justification::centredLeft, false);
        g.setColour (vc);
        g.drawText (v, juce::Rectangle<float> (x, y, w, 9.0f), juce::Justification::centredRight, false);
    };
    auto bar = [&] (float frac, juce::Colour c, float yy)
    {
        g.setColour (pal.hudDim.withAlpha (0.25f));
        g.fillRect (x, yy, w, 2.0f);
        g.setColour (c);
        g.fillRect (x, yy, w * juce::jlimit (0.0f, 1.0f, frac), 2.0f);
    };

    g.setFont (ink::hudFont (8.0f).withExtraKerningFactor (0.4f));
    g.setColour (pal.hud.withAlpha (0.85f));
    g.drawText ("FURY LAYERS", juce::Rectangle<float> (x, y, w, 11.0f), juce::Justification::centredLeft, false);
    y += 16.0f;
    struct Layer { const char* name; int tier, param; };
    static const Layer layers[] = { { "WIDTH", 2, pFuryWidth }, { "BLOOM", 3, pFuryBloom }, { "DRIVE", 4, pFuryDrive },
                                    { "HALO", 6, pFuryHalo }, { "ASCEND", 8, pAscension } };
    const float prog = (float) view.streak / (float) Timing::hitsPerTier;   // tiers climbed
    for (const auto& L : layers)
    {
        const bool on = param (L.param) > 0.5f;
        const bool live = on && view.tier >= L.tier;
        label (L.name, on ? (live ? "ON" : "x" + juce::String (L.tier)) : "OFF", live ? pal.hot : pal.hudDim);
        bar (on ? prog / (float) (L.tier - 1) : 0.0f, live ? pal.gold : pal.amber.withAlpha (0.6f), y + 10.0f);
        y += 16.0f;
    }

    y += 8.0f;
    // Brazier
    {
        const bool choke = view.overheat && std::fmod (clock, 0.3f) < 0.15f;
        label ("HEAT", view.overheat ? "CHOKE" : kHeatTiers[juce::jlimit (0, 3, view.heatTier)], choke ? juce::Colour (0xffff3a1a) : pal.hud);
        bar (view.heat, view.overheat ? juce::Colour (0xffff3a1a) : laneCol[laneBrazier], y + 10.0f);
        y += 17.0f;
    }
    // Bones
    {
        const juce::String rn = view.runePlaying > 0 ? kRuneNames[juce::jlimit (0, 4, view.runePlaying)] : (view.freezing ? "FREEZE" : "");
        label ("BONES", rn, pal.hot);
        for (int i = 0; i < 3; ++i)
        {
            const float px = x + 4.0f + (float) i * 10.0f, py = y + 13.0f;
            g.setColour (laneCol[laneBones].withAlpha (i < view.bonesCount ? 0.95f : 0.25f));
            if (i < view.bonesCount) g.fillEllipse (px - 2.5f, py - 2.5f, 5.0f, 5.0f);
            else g.drawEllipse (px - 2.5f, py - 2.5f, 5.0f, 5.0f, 0.8f);
        }
        y += 19.0f;
    }
    // Well
    {
        const float hz = view.wellCutoff;
        label ("WELL", hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (hz)), view.steering ? pal.hot : pal.hud);
        bar (view.wellPath, laneCol[laneWell], y + 10.0f);
        y += 17.0f;
    }
    // Wisp
    label ("WISP", juce::String (view.echoes) + " ECHO" + (view.echoes == 1 ? "" : "ES"), pal.hud);
    y += 13.0f;
    // Tone (centre = neutral)
    {
        label ("TONE", view.tone > 0.05f ? "OPEN" : (view.tone < -0.05f ? "DARK" : ""), pal.hud);
        g.setColour (pal.hudDim.withAlpha (0.25f));
        g.fillRect (x, y + 10.0f, w, 2.0f);
        const float c = x + w * 0.5f, e = c + w * 0.5f * juce::jlimit (-1.0f, 1.0f, view.tone);
        g.setColour (pal.gold);
        g.fillRect (juce::jmin (c, e), y + 10.0f, std::abs (e - c), 2.0f);
        y += 17.0f;
    }

    // the take, at the bottom
    y = juce::jmax (y + 6.0f, 270.0f);
    const int t = juce::jlimit (0, 3, view.take);
    juce::String st = view.recording ? utf8 ("\xe2\x97\x8f REC") : view.recArmed ? "ARMED" : (view.takeSize[(size_t) t] > 0 ? "PLAY" : "EMPTY");
    const bool blinkOn = ! view.recording || std::fmod (clock, 0.8f) < 0.5f;
    label ("TAKE " + juce::String (kRoman[t]), blinkOn ? st : juce::String(), view.recording ? juce::Colour (0xffff4a3a) : pal.hud);
    y += 12.0f;
    const double sr = juce::jmax (1.0, typed.engineSampleRate());
    label ("LATENCY", juce::String (juce::roundToInt (view.latency * 1000.0 / sr)) + " ms", pal.hud);
    y += 12.0f;
    int owned = 0;
    for (int p = 0; p < kNumPerks; ++p) if (view.perks & (1u << p)) ++owned;
    label ("PERKS", juce::String (owned), pal.hud);
}

void GauntletStage::drawBanner (juce::Graphics& g)
{
    if (bannerAge >= bannerLife || bannerText.isEmpty()) return;
    const float a = juce::jmin (1.0f, bannerAge / 0.12f) * juce::jmin (1.0f, (bannerLife - bannerAge) / 0.6f);
    const bool asc = bannerText.startsWith ("A S C");
    const float size = asc ? 17.0f + 2.0f * beatPulse : 14.0f;
    const auto f = ink::hudFont (size).withExtraKerningFactor (asc ? 0.25f : 0.45f);
    const juce::Rectangle<float> r (kCx - 200.0f, 112.0f - (asc ? 0.0f : bannerAge * 6.0f), 400.0f, 26.0f);
    ink::glow (g, sprites.glow, kCx, r.getCentreY(), 120.0f, bannerCol.withAlpha (0.12f * a));
    g.setColour (bannerCol.withAlpha (a));
    g.setFont (f);
    g.drawText (bannerText, r, juce::Justification::centred, false);
}

void GauntletStage::drawOffer (juce::Graphics& g)
{
    const juce::Rectangle<float> box (kCx - 168.0f, 18.0f, 336.0f, 170.0f);
    g.setColour (pal.bg.withAlpha (0.78f));
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (pal.gold.withAlpha (0.5f));
    g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (pal.hud);
    g.setFont (ink::hudFont (8.5f).withExtraKerningFactor (0.35f));
    g.drawText ((view.bossResult > 0 ? "THE RUNE IS BEATEN" : "ROUND CLEARED") + juce::String ("  ") + stars (view.lastStars) + "   CHOOSE A PERK",
                juce::Rectangle<float> (box.getX(), box.getY() + 6.0f, box.getWidth(), 14.0f), juce::Justification::centred, false);

    for (int i = 0; i < view.offerCount && i < 3; ++i)
    {
        const int perk = view.offer[(size_t) i];
        if (perk < 0 || perk >= kNumPerks) continue;
        const auto r = offerCard (i);
        const int pl = perkLane (perk);
        const juce::Colour c = pl >= 0 ? laneCol[(size_t) pl] : pal.gold;
        const bool hot = i == hoverCard;
        g.setColour ((hot ? c.withAlpha (0.12f) : pal.bg.withAlpha (0.9f)));
        g.fillRect (r);
        g.setColour (c.withAlpha (hot ? 1.0f : 0.6f));
        g.drawRect (r, hot ? 1.4f : 1.0f);
        juce::String lanePart, text;
        perkParts (perk, lanePart, text);
        g.setColour (pal.hudDim);
        g.setFont (ink::hudFont (7.5f));
        g.drawText (juce::String (i + 1), r.reduced (5.0f, 4.0f).withHeight (10.0f), juce::Justification::centredLeft, false);
        g.drawText (lanePart.toUpperCase(), r.reduced (5.0f, 4.0f).withHeight (10.0f), juce::Justification::centredRight, false);
        g.setColour (c.interpolatedWith (pal.hot, 0.3f));
        g.setFont (ink::hudFont (9.5f).withExtraKerningFactor (0.15f));
        g.drawFittedText (juce::String (kPerkNames[perk]).toUpperCase(), r.reduced (5.0f, 0.0f).withTrimmedTop (18.0f).withHeight (24.0f).toNearestInt(),
                          juce::Justification::centredLeft, 2, 0.8f);
        g.setColour (pal.hud.withAlpha (0.85f));
        g.setFont (ink::hudFont (7.5f));
        g.drawFittedText (text, r.reduced (5.0f, 0.0f).withTrimmedTop (46.0f).withTrimmedBottom (4.0f).toNearestInt(), juce::Justification::topLeft, 7, 0.85f);
    }

    const auto lr = offerLater();
    const bool over = lr.contains (mouse);
    g.setColour (over ? pal.hud : pal.hudDim);
    g.drawRect (lr, 1.0f);
    g.setFont (ink::hudFont (7.5f).withExtraKerningFactor (0.3f));
    g.drawText ("NOT NOW (ESC)", lr, juce::Justification::centred, false);
}

//==============================================================================
GauntletTakes::GauntletTakes (GauntletProcessor& p) : proc (p)
{
    setTooltip ("The four takes. Click one to choose it (it plays back when you are not playing, and renders hear it). "
                "REC arms recording into it: press play in the host and strike along. Clear a lane or the whole take (click twice). "
                "NEW RUN starts the score, streak and rounds again (takes and bests stay).");
    startTimerHz (15);
}

void GauntletTakes::timerCallback()
{
    have = proc.copyView (v) || have;
    blink += 1.0f / 15.0f;
    if (confirming.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() > confirmUntil) confirming.clear();
    if (isShowing()) repaint();
}

juce::Rectangle<float> GauntletTakes::slot (int t) const
{
    const float w = ((float) getWidth() - 18.0f) / 4.0f;
    return { (float) t * (w + 6.0f), 0.0f, w, 44.0f };
}

juce::Rectangle<float> GauntletTakes::laneChip (int l) const
{
    const float x0 = 74.0f, w = ((float) getWidth() - x0) / (float) kAllLanes;
    return { x0 + (float) l * w, 84.0f, w - 4.0f, 22.0f };
}

void GauntletTakes::confirmOr (const juce::String& what, std::function<void()> act)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (confirming == what && now < confirmUntil) { act(); confirming.clear(); }
    else { confirming = what; confirmUntil = now + 2500.0; }
    repaint();
}

void GauntletTakes::paint (juce::Graphics& g)
{
    const int sel = juce::jlimit (0, 3, (int) std::lround (proc.getParam (pTake)));
    auto box = [&] (juce::Rectangle<float> r, bool on, bool over, juce::Colour edge)
    {
        g.setColour (on ? edge.withAlpha (0.16f) : skc::panel);
        g.fillRect (r);
        g.setColour (on ? edge : (over ? skc::dim : skc::border));
        g.drawRect (r, on ? 1.4f : 1.0f);
    };

    for (int t = 0; t < 4; ++t)
    {
        const auto r = slot (t);
        const bool on = t == sel;
        int notes = 0;
        for (int l = 0; l < kAllLanes; ++l) notes += v.takeNotes[(size_t) t][(size_t) l];
        const bool rec = on && v.recording;
        box (r, on, r.contains (hover), rec ? skc::alert : skc::brass);
        if (rec && std::fmod (blink, 0.8f) < 0.5f) { g.setColour (skc::alert.withAlpha (0.2f)); g.fillRect (r.reduced (1.0f)); }
        g.setColour (on ? skc::text : skc::dim);
        g.setFont (skc::sans (11.0f, true));
        g.drawText ("TAKE " + juce::String (kRoman[t]), r.reduced (6.0f, 4.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
        juce::String st = notes > 0 ? juce::String (notes) + " hits" : juce::String ("empty");
        if (on) st = rec ? "REC" : (v.recArmed ? "ARMED" : (v.takeSize[(size_t) t] > 0 ? (v.playing ? "PLAYING" : "PLAY") : "EMPTY"));
        g.setColour (rec ? skc::alert : (on ? skc::brass : skc::dim));
        g.setFont (skc::sans (10.0f));
        g.drawText (st, r.reduced (6.0f, 4.0f).withTrimmedTop (18.0f), juce::Justification::centredLeft, false);
    }

    auto button = [&] (juce::Rectangle<float> r, const juce::String& text, bool lit)
    {
        box (r, lit, r.contains (hover), lit ? skc::alert : skc::brass);
        g.setColour (lit ? skc::alert : skc::brass);
        g.setFont (skc::sans (10.5f, true));
        g.drawText (text, r, juce::Justification::centred, false);
    };
    button (recBox(), v.recArmed ? utf8 ("\xe2\x96\xa0 STOP REC") : utf8 ("\xe2\x97\x8f REC"), v.recArmed);
    button (clearBox(), confirming == "take" ? "SURE? CLICK" : "CLEAR TAKE", confirming == "take");
    button (newRunBox(), confirming == "run" ? "SURE? CLICK" : "NEW RUN", confirming == "run");

    g.setColour (skc::dim);
    g.setFont (skc::sans (10.0f));
    g.drawText ("CLEAR LANE", juce::Rectangle<float> (0.0f, 84.0f, 72.0f, 22.0f), juce::Justification::centredLeft, false);
    static const char* const shortNames[kAllLanes] = { "Wisp", "Well", "Fire", "Bone", "???" };
    for (int l = 0; l < kAllLanes; ++l)
    {
        const auto r = laneChip (l);
        const int n = v.takeNotes[(size_t) sel][(size_t) l];
        const bool conf = confirming == "lane" + juce::String (l);
        box (r, conf, n > 0 && r.contains (hover), skc::alert);
        g.setColour (conf ? skc::alert : (n > 0 ? skc::text : skc::dim.withAlpha (0.5f)));
        g.setFont (skc::sans (9.5f, n > 0));
        g.drawFittedText (conf ? juce::String ("SURE?") : juce::String (shortNames[l]) + " " + juce::String (n), r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    juce::String msg;
    const juce::String tn = "Take " + juce::String (kRoman[sel]);
    if (! have) msg = "No audio yet: the takes wake when the host plays the plugin.";
    else if (v.recording) msg = "Recording into " + tn + ". The lanes you strike are written over from here on; the others keep what they had.";
    else if (v.recArmed) msg = "Armed: press play in the host to record into " + tn + ".";
    else msg = "When you stop playing, " + tn + " plays back (and renders hear it). Where it is empty the Familiar fills in.";
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.0f));
    g.drawFittedText (msg, juce::Rectangle<float> (0.0f, 114.0f, (float) getWidth(), 34.0f).toNearestInt(), juce::Justification::topLeft, 3, 0.9f);
}

void GauntletTakes::mouseMove (const juce::MouseEvent& e) { hover = e.position; repaint(); }

void GauntletTakes::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    const int sel = juce::jlimit (0, 3, (int) std::lround (proc.getParam (pTake)));
    for (int t = 0; t < 4; ++t)
        if (slot (t).contains (p)) { proc.setParamFromUi (pTake, (float) t); repaint(); return; }
    if (recBox().contains (p)) { proc.postEvent (evTakeRecord, v.recArmed ? 0.0f : 1.0f); return; }
    if (clearBox().contains (p)) { confirmOr ("take", [this, sel] { proc.postEvent (evTakeClear, (float) sel, -1.0f); }); return; }
    if (newRunBox().contains (p)) { confirmOr ("run", [this] { proc.postEvent (evNewRun); }); return; }
    for (int l = 0; l < kAllLanes; ++l)
        if (laneChip (l).contains (p) && v.takeNotes[(size_t) sel][(size_t) l] > 0)
        {
            confirmOr ("lane" + juce::String (l), [this, sel, l] { proc.postEvent (evTakeClear, (float) sel, (float) l); });
            return;
        }
}

//==============================================================================
GauntletRunPanel::GauntletRunPanel (GauntletProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (5);
}

void GauntletRunPanel::timerCallback()
{
    have = proc.copyView (v) || have;
    if (isShowing()) repaint();
}

void GauntletRunPanel::paint (juce::Graphics& g)
{
    const float w = (float) getWidth();
    float y = 0.0f;
    auto row = [&] (const juce::String& l, const juce::String& val)
    {
        g.setFont (skc::sans (11.0f));
        g.setColour (skc::dim);
        g.drawText (l, juce::Rectangle<float> (0.0f, y, w, 18.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.0f, true));
        g.drawText (val, juce::Rectangle<float> (0.0f, y, w, 18.0f), juce::Justification::centredRight, false);
        y += 18.0f;
    };
    row ("Best song", fmtNum (v.bestSong));
    row ("Best round", fmtNum (v.bestRound));
    row ("Best stars", stars (v.bestStars));
    row ("Best streak", juce::String (v.bestStreak));
    row ("Last round", v.roundsEnded > 0 ? stars (v.lastStars) + "  " + juce::String (juce::roundToInt (v.lastAcc * 100.0f)) + " %  " + fmtNum (v.lastRoundScore)
                                         : juce::String ("-"));
    y += 6.0f;
    g.setColour (skc::brass);
    g.setFont (skc::sans (10.0f, true));
    g.drawText ("PERKS HELD", juce::Rectangle<float> (0.0f, y, w, 16.0f), juce::Justification::centredLeft, false);
    y += 18.0f;
    int k = 0;
    for (int p = 0; p < kNumPerks; ++p)
    {
        if (! (v.perks & (1u << p))) continue;
        const float x = (k % 2) * w * 0.5f, yy = y + (float) (k / 2) * 15.0f;
        g.setColour (skc::text);
        g.setFont (skc::sans (10.5f));
        g.drawText (kPerkNames[p], juce::Rectangle<float> (x, yy, w * 0.5f - 4.0f, 15.0f), juce::Justification::centredLeft, true);
        ++k;
    }
    if (k == 0)
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (10.0f));
        g.drawFittedText ("None yet. Clear a round's trial and choose one; they are parameters (PERKS page), so renders hear them.",
                          juce::Rectangle<float> (0.0f, y, w, 32.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
    }
}

//==============================================================================
GauntletEditor::GauntletEditor (GauntletProcessor& p)
    : Editor (p, { "Gaunt", "let", "a rhythm run on your own track",
                   "GAUNTLET", "A RHYTHM RUN ON YOUR OWN TRACK",
                   { "CHART", "WISP", "FIRE", "OUT" }, sk::ui::Emblem::rune, 3, "THE RACK" }),   // frame 3: the rack
      typed (p), stage (p)
{
    setMap (stage);

    // the rack: one module per lane (what it hears, where, its own character, how much), and the master knobs under the highway
    {
        const auto wisp = addModule ("WISP", "echo throws, from the highs", juce::Colour (0xffe8dfcd));
        moduleKnob (wisp, pSensWisp, "Sensitivity");  moduleKnob (wisp, pEdgeWisp, "Above");  moduleKnob (wisp, pRcFeedback, "Feedback");  moduleKnob (wisp, pRcMix, "Mix");
        const auto well = addModule ("WELL", "a sweep on what is held", juce::Colour (0xffc9a46a));
        moduleKnob (well, pSensWell, "Sensitivity");  moduleKnob (well, pEdgeWell, "Above");  moduleKnob (well, pFsDepth, "Depth");  moduleKnob (well, pFsMix, "Mix");
        const auto brazier = addModule ("BRAZIER", "heat from the lows", juce::Colour (0xffd9622e));
        moduleKnob (brazier, pSensBrazier, "Sensitivity");  moduleKnob (brazier, pEdgeBrazier, "Below");  moduleKnob (brazier, pCdHeat, "Heat");  moduleKnob (brazier, pCdMix, "Mix");
        const auto bones = addModule ("BONES", "stutter from the mids", juce::Colour (0xffc0503f));
        moduleKnob (bones, pSensBones, "Sensitivity");  moduleKnob (bones, pEdgeBones, "Around");  moduleKnob (bones, pDcSmooth, "Smooth");  moduleKnob (bones, pDcMix, "Mix");
    }
    knob (pSkill, "Familiar");
    knob (pWidth, "Width");
    knob (pMix, "Dry/Wet");
    knob (pOutput, "Output");

    // CHART
    heading (0, "LOOKAHEAD");
    choices (0, pLookahead, 4);
    toggle (0, pPredict, "Prediction (zero latency)");
    heading (0, "SENSITIVITY");
    row (0, pSensWisp, "Wisp");
    row (0, pSensWell, "Well");
    row (0, pSensBrazier, "Brazier");
    row (0, pSensBones, "Bones");
    heading (0, "BANDS");
    row (0, pEdgeWisp, "Wisp above");
    row (0, pEdgeWell, "Well above");
    row (0, pEdgeBrazier, "Brazier below");
    row (0, pEdgeBones, "Bones around");
    note (0, "The Familiar plays the run for you, perfectly: it finds the hits in your track and strikes them on the four lanes. "
             "Sensitivity and the bands decide which hits go to which lane.", 3);

    // WISP (Wisp and Well)
    heading (1, "WISP (ECHO)");
    toggle (1, pRcSync, "Sync to Tempo");
    choices (1, pRcDiv, 4);
    row (1, pRcEcho, "Echo (free)");
    row (1, pRcGrain);
    row (1, pRcFeedback, "Feedback");
    row (1, pRcTone, "Tone");
    row (1, pRcMix, "Mix");
    heading (1, "WELL (FILTER)");
    choices (1, pFsType, 3);
    row (1, pFsDepth);
    row (1, pFsRes);
    row (1, pFsMix, "Mix");

    // FIRE (Brazier and Bones)
    heading (2, "BRAZIER (HEAT)");
    row (2, pCdHeat);
    row (2, pCdBoil);
    row (2, pCdCool);
    row (2, pCdTone, "Tone");
    row (2, pCdMix, "Mix");
    heading (2, "BONES (STUTTER)");
    row (2, pDcSmooth);
    row (2, pDcMix, "Mix");
    note (2, "Heat picks the Brazier's tier: tube, fuzz, wavefold, bitcrush; too much and it chokes.", 2);

    // OUT
    heading (3, "OUTPUT");
    row (3, pWidth);
    row (3, pMix);
    row (3, pOutput);
    row (3, pCeiling);
    outputSection (3);

    finish();
}

void GauntletEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    Dsp::View v;
    const bool have = typed.copyView (v);
    labels.add ("TEMPO"); values.add (have ? juce::String (juce::roundToInt (v.bpm)) + " BPM" : "-");
    const double sr = juce::jmax (1.0, typed.engineSampleRate());
    labels.add ("LATENCY"); values.add (have ? juce::String (juce::roundToInt (v.latency * 1000.0 / sr)) + " ms" : "-");
    rightLabel = "LANES";
    rightValue = "4";
}

// The small glass of each lane module: a picture of what the lane does (drawn from its own knobs).
void GauntletEditor::paintModuleGlass (juce::Graphics& g, juce::Rectangle<float> r, int mod)
{
    const auto in = r.reduced (8.0f, 8.0f);
    const auto amount = [this] (int pi) { const auto& i = typed.info (pi); return juce::jlimit (0.0f, 1.0f, (typed.getParam (pi) - i.lo) / juce::jmax (1.0e-6f, i.hi - i.lo)); };
    static const juce::uint32 cols[4] = { 0xffe8dfcd, 0xffc9a46a, 0xffd9622e, 0xffc0503f };
    const juce::Colour c (cols[juce::jlimit (0, 3, mod)]);
    juce::Path p;
    switch (mod)
    {
        case 0:   // echoes: each throw is quieter than the last (feedback)
        {
            const float fb = amount (pRcFeedback) * 0.85f + 0.1f;
            float a = 1.0f;
            for (int k = 0; k < 6; ++k)
            {
                const float x = in.getX() + in.getWidth() * (0.06f + 0.16f * (float) k);
                g.setColour (c.withAlpha (0.35f + 0.6f * a));
                g.fillRoundedRectangle (x, in.getBottom() - in.getHeight() * a, 5.0f, in.getHeight() * a, 2.0f);
                a *= fb;
            }
            break;
        }
        case 1:   // a sweep (depth)
        {
            const float d = amount (pFsDepth);
            p.startNewSubPath (in.getX(), in.getBottom());
            for (int k = 0; k <= 24; ++k)
            {
                const float t = (float) k / 24.0f;
                p.lineTo (in.getX() + t * in.getWidth(), in.getBottom() - in.getHeight() * (0.2f + 0.7f * d * std::sin (t * juce::MathConstants<float>::pi * 1.4f + 0.4f) * 0.5f + 0.35f * t));
            }
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (2.0f));
            break;
        }
        case 2:   // heat: a bump that grows with the heat tier
        {
            const float h = 0.25f + 0.7f * amount (pCdHeat);
            p.startNewSubPath (in.getX(), in.getBottom());
            p.cubicTo (in.getX() + in.getWidth() * 0.3f, in.getBottom(), in.getX() + in.getWidth() * 0.3f, in.getBottom() - in.getHeight() * h,
                       in.getCentreX(), in.getBottom() - in.getHeight() * h);
            p.cubicTo (in.getX() + in.getWidth() * 0.7f, in.getBottom() - in.getHeight() * h, in.getX() + in.getWidth() * 0.7f, in.getBottom(), in.getRight(), in.getBottom());
            g.setColour (c.withAlpha (0.18f));
            g.fillPath (p);
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (2.0f));
            break;
        }
        default:  // stutter: a gate
        {
            p.startNewSubPath (in.getX(), in.getBottom());
            const float hs[6] = { 0.9f, 0.0f, 0.6f, 0.0f, 0.8f, 0.3f };
            for (int k = 0; k < 6; ++k)
            {
                const float x0 = in.getX() + in.getWidth() * (float) k / 6.0f, x1 = in.getX() + in.getWidth() * (float) (k + 1) / 6.0f;
                const float y = in.getBottom() - in.getHeight() * (hs[k] > 0.0f ? hs[k] : 0.0f);
                p.lineTo (x0, y);
                p.lineTo (x1, y);
            }
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (2.0f));
            break;
        }
    }
}
