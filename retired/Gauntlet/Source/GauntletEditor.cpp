#include "GauntletEditor.h"

using namespace gnt;

namespace
{
    // map geometry (the wide Hand's plate is 860 x 212; the highway stands in the middle, the HUD in the four side columns)
    constexpr float kLineY = 146.0f, kTopY = 12.0f, kDepth = 1.6f;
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
    skc::useSoftSkin();   // the soft skin (SkUI.h)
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
    return cx() + ((float) lane + 0.5f - (float) lanesShown() * 0.5f) * laneWidth() * s;
}

float GauntletStage::laneEdge (int edge, float s) const
{
    return cx() + ((float) edge - (float) lanesShown() * 0.5f) * laneWidth() * s;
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
    const int l = (int) std::floor ((p.x - cx()) / (laneWidth() * juce::jmax (0.05f, s)) + (float) n * 0.5f);
    return l >= 0 && l < n ? l : -1;
}

juce::Rectangle<float> GauntletStage::offerCard (int slot) const
{
    const int n = juce::jlimit (1, 3, view.offerCount);
    const float w = 100.0f, gap = 6.0f, x0 = cx() - ((float) n * w + (float) (n - 1) * gap) * 0.5f;
    return { x0 + (float) slot * (w + gap), 42.0f, w, 116.0f };
}

juce::Rectangle<float> GauntletStage::offerLater() const { return { cx() - 46.0f, 164.0f, 92.0f, 17.0f }; }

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
    if (mouse.x < 230.0f)
        return "The run: your streak, Fury tier and score. Below it, this round's trial (rounds are 8 bars): clear it and choose a perk. "
               "Three rounds at 90 % or more wake the Hungering Rune.";
    if (mouse.x > (float) getWidth() - 230.0f)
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
        g.setGradientFill (juce::ColourGradient (pal.gold.withAlpha (0.22f * ascAmt), cx(), kLineY, pal.gold.withAlpha (0.0f), cx() + 330.0f, kLineY, true));
        g.fillRect (b);
    }

    // the attractor behind the highway
    {
        ink::Palette lz = pal;
        lz.gold = pal.gold.interpolatedWith (pal.hot, 0.55f * ascAmt).interpolatedWith (pal.hudDim, 0.6f * fallAmt);
        lz.amber = pal.amber.interpolatedWith (pal.hudDim, 0.5f * fallAmt);
        const float shrink = 1.0f - 0.2f * fallAmt;
        const juce::Rectangle<float> area (cx() - 150.0f * shrink, 6.0f + 14.0f * fallAmt, 300.0f * shrink, 190.0f * shrink);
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
        g.fillRoundedRectangle (juce::Rectangle<float> (cx() - 62.0f, 80.0f, 124.0f, 20.0f), 4.0f);
        g.setColour (pal.hudDim);
        g.setFont (ink::hudFont (10.0f));
        g.drawText ("waiting for audio", juce::Rectangle<float> (cx() - 100.0f, 82.0f, 200.0f, 16.0f), juce::Justification::centred, false);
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
    const float x0 = laneEdge (0, 1.0f) - 8.0f, x1 = laneEdge (n, 1.0f) + 8.0f;
    const float pulse = 0.75f + 0.25f * beatPulse;
    g.setColour (pal.gold.withAlpha (0.12f * pulse + 0.15f * ascAmt));
    g.fillRect (x0, kLineY - 2.5f, x1 - x0, 5.0f);
    g.setColour (pal.gold.interpolatedWith (pal.hot, 0.4f * ascAmt).withAlpha (0.9f * pulse * (1.0f - 0.4f * fallAmt)));
    g.fillRect (x0, kLineY - 0.75f, x1 - x0, 1.5f);

    // the key discs
    for (int l = 0; l < n; ++l)
    {
        const auto c = laneCol[(size_t) l];
        const juce::Point<float> d (laneX (l, 1.0f), kLineY + 22.0f);
        const float r = 11.0f;
        const bool down = view.down[(size_t) l] || keyHeld[(size_t) l];
        ink::glow (g, sprites.glow, d.x, d.y, 26.0f, c.withAlpha (0.45f * view.meter[(size_t) l] + (down ? 0.25f : 0.0f)));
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
        g.drawText (juce::String (kLaneNames[l]).toUpperCase(), juce::Rectangle<float> (d.x - 36.0f, d.y + 12.0f, 72.0f, 11.0f), juce::Justification::centred, false);
        const int own = view.owner[(size_t) l];
        const char* ownName = own == Conductor::ownPlayer ? "YOU" : own == Conductor::ownTake ? "TAKE" : own == Conductor::ownFamiliar ? "FAMILIAR" : "";
        g.setColour (own == Conductor::ownPlayer ? pal.hot : (own == Conductor::ownTake ? pal.gold : pal.hudDim.withAlpha (0.7f)));
        g.setFont (ink::hudFont (7.0f).withExtraKerningFactor (0.2f));
        g.drawText (ownName, juce::Rectangle<float> (d.x - 36.0f, d.y + 22.0f, 72.0f, 9.0f), juce::Justification::centred, false);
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
    // two columns left of the highway: the run (x 12) and the equations; the round and its trial (x 122)
    const auto eq = ink::lorenzHud (lorenz);
    juce::StringArray lines;
    lines.add ("STREAK|" + juce::String (view.streak));
    lines.add ("FURY|" + juce::String (view.tier) + " / 8");
    lines.add ("SCORE|" + fmtNum (view.score));
    lines.add ("ROUND|" + fmtNum (view.roundScore));
    lines.add ("BEST|" + fmtNum (view.bestSong));
    const int li = juce::jlimit (0, 3, (int) std::lround (param (pLookahead)));
    lines.add ("AHEAD|" + (view.predicting ? juce::String ("PREDICT") : juce::String (kLookahead[li]).toUpperCase()) + (view.lookaheadPending ? "*" : ""));
    lines.add ("FAMILIAR|" + (param (pFamiliar) > 0.5f ? juce::String (juce::roundToInt (param (pSkill))) + "%" : juce::String ("OFF")));
    ink::drawHudText (g, { 12.0f, 12.0f, 104.0f, 100.0f }, lines, pal, 8.5f, 0.9f);

    juce::StringArray eqLines;
    for (int i = 1; i <= 3 && i < eq.size(); ++i) eqLines.add (eq[i]);
    eqLines.add (utf8 ("\xcf\x81 ") + juce::String (rhoNow, 1) + "   v " + juce::String (speedNow, 2));
    ink::drawHudText (g, { 12.0f, 124.0f, 104.0f, 70.0f }, eqLines, pal, 7.5f, 0.7f);

    // the round and its trial
    const float x = 124.0f, w = 100.0f;
    float y = 12.0f;
    if (view.round < 0) return;
    g.setFont (ink::hudFont (7.5f).withExtraKerningFactor (0.25f));
    if (view.boss)
    {
        g.setColour (laneCol[laneRune]);
        g.drawText ("THE RUNE HUNGERS", juce::Rectangle<float> (x, y, w, 10.0f), juce::Justification::centredLeft, false);
        g.setColour (laneCol[laneRune].withAlpha (0.25f));
        g.fillRect (x, y + 12.0f, w, 2.0f);
        g.setColour (laneCol[laneRune]);
        g.fillRect (x, y + 12.0f, w * juce::jlimit (0.0f, 1.0f, view.hunger), 2.0f);
        y += 18.0f;
    }
    g.setColour (pal.hudDim);
    g.drawText ("ROUND " + juce::String (view.round + 1) + "  BAR " + juce::String (juce::jlimit (1, 8, 1 + (int) (view.roundPos * 8.0f))) + "/8",
                juce::Rectangle<float> (x, y, w, 10.0f), juce::Justification::centredLeft, false);
    g.setColour (view.trialFailed ? pal.hudDim : pal.hud);
    g.setFont (ink::hudFont (8.0f));
    g.drawFittedText ("TRIAL " + trialText (view.trialKind, view.trialLane, view.trialTarget, view.trialTotal),
                      juce::Rectangle<float> (x, y + 12.0f, w, 36.0f).toNearestInt(), juce::Justification::topLeft, 3, 0.85f);
    const float frac = view.trialTarget > 0 ? juce::jlimit (0.0f, 1.0f, (float) view.trialCount / (float) view.trialTarget) : 0.0f;
    g.setColour (pal.hudDim.withAlpha (0.3f));
    g.fillRect (x, y + 52.0f, w, 2.0f);
    g.setColour (view.trialFailed ? juce::Colour (0xff8a3a2a) : (view.trialDone ? pal.hot : pal.amber));
    g.fillRect (x, y + 52.0f, w * frac, 2.0f);
    g.setColour (pal.hudDim);
    g.setFont (ink::hudFont (7.5f));
    g.drawText (juce::String (view.trialCount) + " / " + juce::String (view.trialTarget) + (view.trialDone ? "  DONE" : view.trialFailed ? "  FAILED" : ""),
                juce::Rectangle<float> (x, y + 57.0f, w, 10.0f), juce::Justification::centredLeft, false);
    if (view.roundsEnded > 0)
        g.drawText ("LAST " + stars (view.lastStars) + " " + juce::String (juce::roundToInt (view.lastAcc * 100.0f)) + "%",
                    juce::Rectangle<float> (x, y + 70.0f, w, 10.0f), juce::Justification::centredLeft, false);
}

void GauntletStage::drawRightHud (juce::Graphics& g)
{
    // two columns right of the highway: Fury layers and the take (x 632); the lanes' state (x 742; the gear sits above x 830)
    float x = 632.0f, w = 100.0f, y = 14.0f;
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
    auto title = [&] (const char* t)
    {
        g.setFont (ink::hudFont (8.0f).withExtraKerningFactor (0.4f));
        g.setColour (pal.hud.withAlpha (0.85f));
        g.drawText (t, juce::Rectangle<float> (x, y, w, 11.0f), juce::Justification::centredLeft, false);
        y += 16.0f;
    };

    title ("FURY LAYERS");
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

    // the take, under the layers
    y += 10.0f;
    {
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

    // the lanes
    x = 742.0f; w = 82.0f; y = 14.0f;
    title ("LANES");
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
    }
}

void GauntletStage::drawBanner (juce::Graphics& g)
{
    if (bannerAge >= bannerLife || bannerText.isEmpty()) return;
    const float a = juce::jmin (1.0f, bannerAge / 0.12f) * juce::jmin (1.0f, (bannerLife - bannerAge) / 0.6f);
    const bool asc = bannerText.startsWith ("A S C");
    const float size = asc ? 17.0f + 2.0f * beatPulse : 14.0f;
    const auto f = ink::hudFont (size).withExtraKerningFactor (asc ? 0.25f : 0.45f);
    const juce::Rectangle<float> r (cx() - 200.0f, 62.0f - (asc ? 0.0f : bannerAge * 6.0f), 400.0f, 26.0f);
    ink::glow (g, sprites.glow, cx(), r.getCentreY(), 120.0f, bannerCol.withAlpha (0.12f * a));
    g.setColour (bannerCol.withAlpha (a));
    g.setFont (f);
    g.drawText (bannerText, r, juce::Justification::centred, false);
}

void GauntletStage::drawOffer (juce::Graphics& g)
{
    const juce::Rectangle<float> box (cx() - 168.0f, 18.0f, 336.0f, 170.0f);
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
namespace
{
    // ---- the small pictures of the cards (150 x 46 drawings scaled into the card's picture box). Each reads every
    // parameter of its card, so it follows the dials and rows; nothing here is random or animated.
    struct Art
    {
        juce::Rectangle<float> r; float sx, sy;
        Art (juce::Rectangle<float> box) : r (box), sx (box.getWidth() / 150.0f), sy (box.getHeight() / 46.0f) {}
        juce::Point<float> at (float x, float y) const { return { r.getX() + x * sx, r.getY() + y * sy }; }
        void dot (juce::Graphics& g, float x, float y, float rad) const { const auto p = at (x, y); g.fillEllipse (p.x - rad * sx, p.y - rad * sy, rad * 2.0f * sx, rad * 2.0f * sy); }
        void ring (juce::Graphics& g, float x, float y, float rx, float ry, float w = 1.0f) const
        { const auto p = at (x, y); g.drawEllipse (p.x - rx * sx, p.y - ry * sy, rx * 2.0f * sx, ry * 2.0f * sy, w); }
        void line (juce::Graphics& g, float x0, float y0, float x1, float y1, float w = 1.0f) const { g.drawLine (juce::Line<float> (at (x0, y0), at (x1, y1)), w); }
    };

    // a parameter as 0..1 of its range
    float nrm (GauntletProcessor& p, int idx)
    {
        const auto& i = p.info (idx);
        return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - i.lo) / juce::jmax (1.0e-6f, i.hi - i.lo));
    }

    // WISP: a strike, then its echoes: Mix is how bright, Feedback how many and how slowly they fade, Throw how far apart, Tone their colour
    void artWisp (juce::Graphics& g, juce::Rectangle<float> box, GauntletProcessor& p)
    {
        const Art a (box);
        const float mix = nrm (p, pRcMix), fb = nrm (p, pRcFeedback), gr = std::sqrt (nrm (p, pRcGrain));
        const float tone = p.getParam (pRcTone) / 100.0f;
        const float gap = 9.0f + 20.0f * gr, keep = 0.35f + 0.6f * fb;
        const juce::Colour base = tone < 0.0f ? skc::brass.interpolatedWith (skc::dim, -tone * 0.7f) : skc::brass.interpolatedWith (skc::spark, tone * 0.8f);
        const float al = 0.25f + 0.75f * mix;
        a.line (g, 8.0f, 40.0f, 144.0f, 40.0f, 1.0f);
        g.setColour (skc::spark.withAlpha (0.35f + 0.65f * al));
        a.line (g, 14.0f, 40.0f, 14.0f, 6.0f, 1.4f);
        a.dot (g, 14.0f, 6.0f, 3.6f);
        float amp = 1.0f;
        for (int k = 1; k < 12; ++k)
        {
            const float x = 14.0f + gap * (float) k;
            amp *= keep;
            if (x > 144.0f || amp < 0.05f) break;
            const float h = 4.0f + 30.0f * amp;
            g.setColour (base.withAlpha (al * (0.35f + 0.65f * amp)));
            a.line (g, x, 40.0f, x, 40.0f - h, 1.2f);
            a.dot (g, x, 40.0f - h, 1.4f + 2.2f * amp);
            g.setColour (base.withAlpha (al * 0.4f * amp));
            a.ring (g, x, 40.0f - h, 3.0f + 5.0f * amp, 3.0f + 5.0f * amp, 0.8f);
        }
    }

    // WELL: the filter's curve: type (low, band, high), where the sweep starts (Depth), the peak (Resonance), brightness (Mix)
    void artWell (juce::Graphics& g, juce::Rectangle<float> box, GauntletProcessor& p)
    {
        const Art a (box);
        const int type = juce::jlimit (0, 2, (int) std::lround (p.getParam (pFsType)));
        const float depth = nrm (p, pFsDepth), res = nrm (p, pFsRes), mix = nrm (p, pFsMix);
        const float fc = 0.82f - 0.6f * depth;   // a deeper sweep starts darker
        const float q = 0.04f + 0.1f * (1.0f - res);
        const float al = 0.3f + 0.7f * mix;
        juce::Path curve, fill;
        constexpr int N = 56;
        for (int i = 0; i <= N; ++i)
        {
            const float u = 0.03f + 0.94f * (float) i / (float) N;
            const float lo = 1.0f / std::sqrt (1.0f + std::pow (u / fc, 4.0f));
            const float hi = 1.0f / std::sqrt (1.0f + std::pow (fc / u, 4.0f));
            float m = type == 0 ? lo : (type == 2 ? hi : lo * hi * 1.6f);
            m += res * 0.9f * std::exp (-std::pow ((u - fc) / q * 0.5f, 2.0f)) * (type == 1 ? 0.8f : 1.0f);
            const auto pt = a.at (10.0f + 130.0f * u, 42.0f - 30.0f * juce::jlimit (0.0f, 1.0f, m / 1.7f));
            if (i == 0) { curve.startNewSubPath (pt); fill.startNewSubPath (a.at (10.0f + 130.0f * u, 42.0f)); fill.lineTo (pt); }
            else { curve.lineTo (pt); fill.lineTo (pt); }
        }
        fill.lineTo (a.at (10.0f + 130.0f * 0.97f, 42.0f));
        fill.closeSubPath();
        g.setColour (skc::steel.withAlpha (0.16f * al));
        g.fillPath (fill);
        g.setColour (skc::dim.withAlpha (0.6f));
        a.line (g, 8.0f, 42.0f, 142.0f, 42.0f, 0.8f);
        g.setColour (skc::steel.withAlpha (al));
        g.strokePath (curve, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
        const float dashes[] = { 2.0f, 3.0f };
        juce::Path v, d;
        v.startNewSubPath (a.at (10.0f + 130.0f * fc, 6.0f));
        v.lineTo (a.at (10.0f + 130.0f * fc, 42.0f));
        juce::PathStrokeType (0.9f).createDashedStroke (d, v, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.7f * al));
        g.fillPath (d);
    }

    // BRAZIER: flames: Heat is the base height, Overheat how many tongues and how ragged, Cooling the length of the ember trail, Mix the glow
    void artBrazier (juce::Graphics& g, juce::Rectangle<float> box, GauntletProcessor& p)
    {
        const Art a (box);
        const float heat = nrm (p, pCdHeat), boil = nrm (p, pCdBoil), cool = std::sqrt (nrm (p, pCdCool)), mix = nrm (p, pCdMix);
        const float al = 0.3f + 0.7f * mix;
        const int tongues = 3 + (int) std::lround (boil * 4.0f);
        const float span = 78.0f, x0 = 75.0f - span * 0.5f, tw = span / (float) tongues;
        a.line (g, x0 - 6.0f, 43.0f, x0 + span + 6.0f, 43.0f, 1.4f);
        for (int i = 0; i < tongues; ++i)
        {
            const float mid = (float) i / (float) (tongues - 1) * 2.0f - 1.0f;   // -1 .. 1
            const float rag = 0.5f + 0.5f * std::sin ((float) i * 2.3f + 0.7f);   // fixed ragged look
            const float h = (8.0f + 22.0f * (0.25f + 0.75f * heat) * (1.0f - 0.45f * mid * mid)) * (1.0f - boil * 0.35f * rag + boil * 0.25f);
            const float cx = x0 + tw * ((float) i + 0.5f);
            juce::Path f;
            f.startNewSubPath (a.at (cx - tw * 0.55f, 42.0f));
            f.quadraticTo (a.at (cx - tw * 0.1f, 42.0f - h * 0.55f), a.at (cx + tw * 0.15f * (rag - 0.5f), 42.0f - h));
            f.quadraticTo (a.at (cx + tw * 0.1f, 42.0f - h * 0.5f), a.at (cx + tw * 0.55f, 42.0f));
            f.closeSubPath();
            g.setColour (skc::alert.withAlpha (0.22f * al));
            g.fillPath (f);
            g.setColour (skc::alert.withAlpha (al));
            g.strokePath (f, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved));
            g.setColour (skc::spark.withAlpha (0.6f * al));
            a.dot (g, cx, 41.0f - h * 0.22f, 1.5f);
        }
        const int embers = 2 + (int) std::lround (cool * 9.0f);   // a longer cool-down leaves more embers hanging
        for (int k = 0; k < embers; ++k)
        {
            const float t = (float) k / (float) juce::jmax (1, embers - 1);
            const float ex = 28.0f + 94.0f * (0.5f + 0.5f * std::sin ((float) k * 2.7f + 1.1f));
            const float ey = 30.0f - 24.0f * t * (0.4f + 0.6f * cool);
            g.setColour (skc::brass.withAlpha (al * (0.8f - 0.55f * t)));
            a.dot (g, ex, ey, 1.3f);
        }
    }

    // BONES: slices of the sound: Smoothing is the slant of each slice's edges, Mix how solid they are
    void artBones (juce::Graphics& g, juce::Rectangle<float> box, GauntletProcessor& p)
    {
        const Art a (box);
        const float sm = std::sqrt (nrm (p, pDcSmooth)), mix = nrm (p, pDcMix);
        const float al = 0.3f + 0.7f * mix;
        const float fade = 0.5f + 7.5f * sm;
        static const float hs[6] = { 18.0f, 30.0f, 12.0f, 34.0f, 22.0f, 28.0f };
        const float w = 18.0f, gap = 4.0f, x0 = 75.0f - (6.0f * w + 5.0f * gap) * 0.5f;
        for (int i = 0; i < 6; ++i)
        {
            const float x = x0 + (float) i * (w + gap), h = hs[i] * 0.5f;
            juce::Path s;
            s.startNewSubPath (a.at (x, 23.0f + h));
            s.lineTo (a.at (x + fade, 23.0f - h));
            s.lineTo (a.at (x + w - fade, 23.0f - h));
            s.lineTo (a.at (x + w, 23.0f + h));
            s.closeSubPath();
            g.setColour (skc::text.withAlpha (0.14f * al));
            g.fillPath (s);
            g.setColour (skc::text.withAlpha (0.8f * al));
            g.strokePath (s, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
        }
        g.setColour (skc::dim.withAlpha (0.6f));
        a.line (g, 8.0f, 23.0f, 142.0f, 23.0f, 0.6f);
    }

    // EYE: the strike line and the window ahead of it: Lookahead sets the window, Prediction draws the notes as ghosts
    void artEye (juce::Graphics& g, juce::Rectangle<float> box, GauntletProcessor& p)
    {
        const Art a (box);
        const int la = juce::jlimit (0, 3, (int) std::lround (p.getParam (pLookahead)));
        const bool pred = p.getParam (pPredict) > 0.5f;
        static const float widths[4] = { 30.0f, 52.0f, 86.0f, 124.0f };
        const float x0 = 16.0f, x1 = x0 + widths[la];
        const int beats = (int) kLookBeats[la] < 1 ? 1 : (int) kLookBeats[la];
        juce::Path win;
        win.addRectangle (a.r.withLeft (a.at (x0, 0.0f).x).withRight (a.at (x1, 0.0f).x).reduced (0.0f, 4.0f * a.sy));
        g.setColour (skc::brass.withAlpha (pred ? 0.06f : 0.14f));
        g.fillPath (win);
        g.setColour (skc::brass.withAlpha (0.8f));
        if (pred)
        {
            const float dashes[] = { 3.0f, 3.0f };
            juce::Path o, d;
            o.addRectangle (a.r.withLeft (a.at (x0, 0.0f).x).withRight (a.at (x1, 0.0f).x).reduced (0.0f, 4.0f * a.sy));
            juce::PathStrokeType (1.0f).createDashedStroke (d, o, dashes, 2);
            g.fillPath (d);
        }
        else
            g.drawRect (a.r.withLeft (a.at (x0, 0.0f).x).withRight (a.at (x1, 0.0f).x).reduced (0.0f, 4.0f * a.sy), 1.0f);
        for (int b = 1; b <= beats; ++b)   // a tick for each beat in the window (half a beat shows none)
        {
            const float x = x0 + (x1 - x0) * (float) b / (float) juce::jmax (1, beats);
            g.setColour (skc::dim.withAlpha (0.7f));
            a.line (g, x, 36.0f, x, 42.0f, 1.0f);
        }
        static const float pos[5] = { 0.18f, 0.37f, 0.55f, 0.74f, 0.9f };
        static const float row[5] = { 14.0f, 27.0f, 17.0f, 29.0f, 15.0f };
        for (int i = 0; i < 5; ++i)
        {
            const float x = x0 + (x1 - x0) * pos[i];
            g.setColour ((pred ? skc::dim : skc::spark).withAlpha (pred ? 0.8f : 1.0f));
            if (pred) a.ring (g, x, row[i], 3.0f, 3.0f, 1.0f);
            else a.dot (g, x, row[i], 3.0f);
        }
        g.setColour (skc::spark);
        a.line (g, x0, 3.0f, x0, 43.0f, 1.6f);
        g.setColour (skc::brass.withAlpha (0.5f));
        a.line (g, x1 + 4.0f, 23.0f, 146.0f, 23.0f, 0.8f);
    }

    // SEAL: Output is how tall the two peaks stand, Ceiling the line that stops them, Width how far apart they are, Dry/Wet the ring's fill
    void artSeal (juce::Graphics& g, juce::Rectangle<float> box, GauntletProcessor& p)
    {
        const Art a (box);
        const float out = nrm (p, pOutput), wid = nrm (p, pWidth), mix = nrm (p, pMix), ceil = nrm (p, pCeiling);
        const float cyl = 42.0f - 34.0f * (0.15f + 0.85f * ceil);
        const float spread = 20.0f + 46.0f * wid;
        for (int s = -1; s <= 1; s += 2)
        {
            const float x = 75.0f + (float) s * spread, h = juce::jmin (3.0f + 36.0f * out, 42.0f - cyl + 0.0f);
            g.setColour (skc::brass.withAlpha (0.2f));
            g.fillRect (a.at (x - 5.0f, 42.0f - h).x, a.at (x - 5.0f, 42.0f - h).y, 10.0f * a.sx, h * a.sy);
            g.setColour (skc::brass);
            g.drawRect (a.at (x - 5.0f, 42.0f - h).x, a.at (x - 5.0f, 42.0f - h).y, 10.0f * a.sx, h * a.sy, 1.0f);
        }
        g.setColour (skc::alert.withAlpha (0.8f));
        a.line (g, 8.0f, cyl, 142.0f, cyl, 1.0f);
        const auto c = a.at (75.0f, 26.0f);
        const float rr = 12.0f * a.sy;
        g.setColour (skc::border);
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * juce::jmax (0.02f, mix), true);
        g.setColour (skc::spark);
        g.strokePath (arc, juce::PathStrokeType (2.0f));
    }

    // the small gear in the plate's corner: opens the extras
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // A call-out of stacked controls under small gold headings (the gear's extras, and the chart's sensitivities and bands).
    // The Listening rows keep the kit's output-section rule: LFE and Headphones only matter in some output modes.
    class Sheet : public juce::Component, private juce::Timer
    {
    public:
        enum Kind { head, rowK, toggleK, choiceK };
        struct Item { Kind kind; int param; juce::String label; int cols; };

        Sheet (GauntletProcessor& p, const std::vector<Item>& items, bool listening) : proc (p)
        {
            int y = 10;
            auto add = [this] (std::unique_ptr<juce::Component> c) { auto* r = c.get(); addAndMakeVisible (*r); parts.push_back (std::move (c)); return r; };
            for (const auto& it : items)
            {
                switch (it.kind)
                {
                    case head:    heads.push_back ({ y, it.label }); y += 22; break;
                    case rowK:    add (std::make_unique<sk::ui::Row> (p, it.param, it.label))->setBounds (10, y, kW - 20, 22); y += 26; break;
                    case toggleK: add (std::make_unique<sk::ui::ToggleRow> (p, it.param, it.label))->setBounds (10, y, kW - 20, 22); y += 26; break;
                    case choiceK:
                    {
                        const int n = p.info (it.param).numChoices, h = 25 * ((n + it.cols - 1) / it.cols);
                        add (std::make_unique<sk::ui::ChoiceGrid> (p, it.param, it.cols))->setBounds (10, y, kW - 20, h);
                        y += h + 6;
                        break;
                    }
                }
            }
            if (listening)
            {
                heads.push_back ({ y, "LISTENING" }); y += 22;
                phones = static_cast<sk::ui::ToggleRow*> (add (std::make_unique<sk::ui::ToggleRow> (p, p.headphonesParam(), "Headphones (Binaural)")));
                phones->setBounds (10, y, kW - 20, 22); y += 26;
                lfe = static_cast<sk::ui::Row*> (add (std::make_unique<sk::ui::Row> (p, p.lfeParam(), "LFE Send")));
                lfe->setBounds (10, y, kW - 20, 22); y += 26;
                add (std::make_unique<sk::ui::ToggleRow> (p, p.lockParam(), "Lock Randomness (repeatable)"))->setBounds (10, y, kW - 20, 22); y += 26;
                timerCallback();
                startTimerHz (5);
            }
            setSize (kW, y + 6);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::bg);
            for (const auto& h : heads)
            {
                g.setColour (skc::brass);
                g.setFont (grimoire::on() ? grimoire::display (13.0f).withExtraKerningFactor (0.1f) : skc::title (10.5f));
                g.drawText (h.second, juce::Rectangle<int> (12, h.first, kW - 24, 18), juce::Justification::centredLeft, false);
            }
        }

    private:
        static constexpr int kW = 320;
        void timerCallback() override
        {
            const bool surround = proc.getOutputMode() >= 2;
            lfe->setDimmed (! surround, "5.1 / 7.1 only");
            phones->setAlpha (surround ? 0.4f : 1.0f);
            phones->setInterceptsMouseClicks (! surround, ! surround);
        }
        GauntletProcessor& proc;
        std::vector<std::unique_ptr<juce::Component>> parts;
        std::vector<std::pair<int, juce::String>> heads;
        sk::ui::ToggleRow* phones = nullptr;
        sk::ui::Row* lfe = nullptr;
    };
}

//==============================================================================
GauntletEditor::GauntletEditor (GauntletProcessor& p)
    : Editor (p, { "Gaunt", "let", "a rhythm run on your own track",
                   "GAUNTLET", "A RHYTHM RUN ON YOUR OWN TRACK", { "RUN" }, sk::ui::Emblem::rune, 3, "BOOK II", 2, 6 }),
      typed (p), stage (p)
{
    setMap (stage);

    // the gear in the plate's corner (plate coordinates): what the old WISP, FIRE and OUT pages held that the cards have no room for
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: the Wisp's timing (sync, note, free time), the Well's filter type, the Brazier's tone, headphones, LFE send and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 830, 5, 22, 22 });
    }

    // ---- the row of six cards (78 px header and picture, dial = diameter + 46, rows 33, 46 px foot, card 308)
    auto art = [this] (void (*draw) (juce::Graphics&, juce::Rectangle<float>, GauntletProcessor&))
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, draw] (juce::Graphics& g, juce::Rectangle<float> r) { draw (g, r, typed); });
    };
    // keeps a note out of the card's foot (the foot starts 46 px above the card's end)
    auto limited = [] (sk::ui::Note* n) { if (n != nullptr) n->setBounds (n->getBounds().withBottom (juce::jmin (n->getBottom(), 258))); };

    wideCard (0, "THE WISP", "echoes that follow", art (artWisp));
    dial (0, pRcMix, "Wisp", 40);
    row (0, pRcFeedback, "Feedback");
    row (0, pRcGrain, "Throw");
    row (0, pRcTone, "Tone");

    wideCard (0, "THE WELL", "a sweep that drowns", art (artWell));
    dial (0, pFsMix, "Well", 40);
    row (0, pFsDepth, "Depth");
    row (0, pFsRes, "Resonance");
    limited (note (0, "Low, band or high-pass gear.", 3));

    wideCard (0, "THE BRAZIER", "heat that bites", art (artBrazier));
    dial (0, pCdMix, "Brazier", 40);
    row (0, pCdHeat, "Heat");
    row (0, pCdBoil, "Overheat");
    row (0, pCdCool, "Cooling");

    wideCard (0, "THE BONES", "slices that stutter", art (artBones));
    dial (0, pDcMix, "Bones", 46);
    row (0, pDcSmooth, "Smoothing");
    limited (note (0, "Three strikes cast a rune.", 3));

    wideCard (0, "THE EYE", "what it sees coming", art (artEye));
    dial (0, pLookahead, "Lookahead", 46);
    toggle (0, pPredict, "Predict");
    {
        auto* chart = button (0, "SENSITIVITY", {});
        chart->onClick = [this, chart] { openChart (chart); };
        chart->setTooltip ("How easily hits become notes on each lane, and the frequency band each lane listens to.");
    }

    wideCard (0, "THE SEAL", "what leaves", art (artSeal));
    dial (0, pOutput, "Output", 40);
    row (0, pWidth, "Width");
    row (0, pMix, "Dry/Wet");
    row (0, pCeiling, "Ceiling");

    finish();
}

void GauntletEditor::openExtras()
{
    if (gearButton == nullptr) return;
    using S = Sheet;
    std::vector<S::Item> items {
        { S::head, 0, "WISP TIMING", 0 },
        { S::toggleK, pRcSync, "Sync to Tempo", 0 },
        { S::choiceK, pRcDiv, {}, 4 },
        { S::rowK, pRcEcho, "Echo (free)", 0 },
        { S::head, 0, "WELL", 0 },
        { S::choiceK, pFsType, {}, 3 },
        { S::head, 0, "BRAZIER", 0 },
        { S::rowK, pCdTone, "Tone", 0 },
        { S::head, 0, "TIME AND COLOUR (WET SIGNAL)", 0 },
        { S::rowK, pEaseIn, "Ease In", 0 },
        { S::rowK, pRelax, "Relax", 0 },
        { S::rowK, pRelaxTime, "Relax Time", 0 },
        { S::rowK, pTilt, "Tilt", 0 },
        { S::rowK, pDuck, "Duck", 0 },
        { S::rowK, pDrift, "Drift", 0 },
        { S::head, 0, "LEVEL", 0 },
        { S::rowK, pLevelMatch, "Level Match", 0 } };
    juce::CallOutBox::launchAsynchronously (std::make_unique<Sheet> (typed, items, true), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void GauntletEditor::openChart (juce::Component* anchor)
{
    if (anchor == nullptr) return;
    using S = Sheet;
    std::vector<S::Item> items {
        { S::head, 0, "SENSITIVITY", 0 },
        { S::rowK, pSensWisp, "Wisp", 0 },
        { S::rowK, pSensWell, "Well", 0 },
        { S::rowK, pSensBrazier, "Brazier", 0 },
        { S::rowK, pSensBones, "Bones", 0 },
        { S::head, 0, "BANDS", 0 },
        { S::rowK, pEdgeWisp, "Wisp above", 0 },
        { S::rowK, pEdgeWell, "Well above", 0 },
        { S::rowK, pEdgeBrazier, "Brazier below", 0 },
        { S::rowK, pEdgeBones, "Bones around", 0 } };
    juce::CallOutBox::launchAsynchronously (std::make_unique<Sheet> (typed, items, false), getLocalArea (anchor, anchor->getLocalBounds()), this);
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
