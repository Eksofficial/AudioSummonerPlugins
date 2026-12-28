#include "AetherEditor.h"
#include <algorithm>
#include <cmath>

using namespace aet;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void aetherPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff141a2a);
        P.line = juce::Colour (0xff2c3652);
        P.ink = juce::Colour (0xffe9edf8);
        P.dim = juce::Colour (0xff8d98b8);
        P.accent = juce::Colour (0xff7fb2ff);
        P.accent2 = juce::Colour (0xfff2e6c4);
        P.glow = juce::Colour (0xff9cc6ff);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the mark beside the title: a rising arc of three
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        for (int i = 0; i < 3; ++i)
        {
            const float s = 0.5f + 0.25f * (float) i;
            g.drawEllipse (r.getCentreX() - r.getWidth() * s * 0.5f, r.getBottom() - r.getHeight() * s, r.getWidth() * s, r.getHeight() * s, 1.3f);
        }
    }

    const char* const kAbout =
        "Aether moves the pitch of any sound, live, and keeps it clean. It does not stretch: the sound keeps its length, and with Keep Formants on a voice keeps its own character, so it can sing higher without turning into a chipmunk.\n\n"
        "Under the hood every steady note is tracked as it moves, so its partials stay locked together as they shift (no phasiness, no warble). Hits are detected and kept sharp, everything above the Tonality Limit is left alone so cymbals and breath stay natural, and the two stereo channels are shifted together so the image does not smear.\n\n"
        "Drag the dial up and down to set the pitch; the small mark on the inner ring is where the formants sit. Quality trades delay for cleanliness: Live 21 ms, Balanced 43 ms, Ultra 85 ms, the one to use for low, close chords (Low Detail, in the settings, doubles the delay and keeps bass notes apart). The delay is reported to the host.\n\n"
        "MODE: Spectral for anything; Voice moves the pitch of a single voice and keeps the singer's throat, breath and consonants; PSOLA cuts a single voice into grains at each period (the most natural for speech with Keep Formants, 33 ms at any Quality); Chord changes single notes inside a chord, even one that is already distorted: set the notes in the middle of the dial, or press Listen while the chord rings and correct what it got wrong. Body, in the settings, fills the gaps that pitching up leaves between the harmonics with the voice's own breath.";
}

juce::AudioProcessorEditor* AetherTraits::createEditor (sk::SkProcessorBase& p)
{
    aetherPalette();
    return sk::rite::makeEditor<AetherEditor> (static_cast<AetherProcessor&> (p));
}

//==============================================================================
AetherStage::AetherStage (AetherProcessor& p) : Stage (p), typed (p) {}

void AetherStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    inSm += (view.in - inSm) * 0.3f;
    outSm += (view.out - outSm) * 0.3f;
    transSm = juce::jmax (transSm * 0.88f, view.transient);
    const float semis = 12.0f * std::log2 (juce::jmax (0.05f, view.ratio));
    needle += (semis - needle) * 0.35f;
    if (listening && ready.load())
    {
        worker.join(); listening = false; ready = false;
        heard (found);
    }
    for (int j = 0; j < 3; ++j) if (unsure[j] && noteMidi (param (pNote1 + j)) != guess[j]) unsure[j] = false;      // (changed by hand: no longer a guess)
}

//------------------------------------------------------------------------------ Chord mode
juce::Rectangle<float> AetherStage::column (int j) const { return juce::Rectangle<float> (47.0f, 94.0f).withCentre ({ centre().x + 52.0f * (float) (j - 1), centre().y - 13.0f }); }
juce::Rectangle<float> AetherStage::listenKey() const { return juce::Rectangle<float> (canPutBack ? 58.0f : 80.0f, 19.0f).withCentre ({ centre().x - (canPutBack ? 35.0f : 0.0f), centre().y + 47.0f }); }
juce::Rectangle<float> AetherStage::backKey() const { return juce::Rectangle<float> (66.0f, 19.0f).withCentre ({ centre().x + 31.0f, centre().y + 47.0f }); }
int AetherStage::columnAt (juce::Point<float> p) const { for (int j = 0; j < 3; ++j) if (column (j).contains (p)) return j; return -1; }
void AetherStage::setNote (int j, int midi) { setParam (pNote1 + j, midi < 28 || midi > 76 ? 0.0f : (float) (midi - 27)); }

void AetherStage::listen()
{
    if (listening) return;
    listening = true; ready = false;
    if (worker.joinable()) worker.join();
    const auto& ear = typed.engineForUi().engine (0).hearing();
    worker = std::thread ([this, x = ear.last (4.0), fs = ear.rate()] { found = aether::hear (x, fs); ready = true; });
}

void AetherStage::heard (const aether::Heard& h)
{
    saidUntil = juce::Time::getMillisecondCounterHiRes() + 8000.0;
    if (h.why == aether::Heard::silent) { said = "nothing heard: play the chord, then press Listen"; return; }
    if (h.why != aether::Heard::chord) { said = "no clear chord: your notes stay"; return; }
    bool open = false;
    for (int j = 0; j < 3; ++j) before[j] = noteMidi (param (pNote1 + j));
    for (int j = 0; j < 3; ++j)
    {
        setNote (j, h.note[j]);
        guess[j] = h.note[j]; unsure[j] = h.note[j] != 0 && ! h.sure[j]; open = open || unsure[j];
    }
    canPutBack = true;
    said = open ? "a guess: check the octave marked ?" : "a guess: click a note if it's wrong";
}

juce::String AetherStage::chordStatus() const
{
    if (listening) return "listening";
    if (said.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() < saidUntil) return said;
    bool any = std::abs (param (pPitch)) > 0.004f || std::abs (param (pFine)) > 0.04f, notes = false;
    for (int j = 0; j < 3; ++j) { const bool on = noteMidi (param (pNote1 + j)) != 0; notes = notes || on; any = any || (on && std::abs (param (pMove1 + j)) > 0.5f); }
    if (! notes) return "no notes set: click a column or press Listen";
    return any ? "click a note, drag its middle" : "nothing moves yet: drag a middle box";
}

void AetherStage::noteMenu (int j)
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    static const char* const flats[12] = { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
    const int now = noteMidi (param (pNote1 + j));
    const auto nameOf = [] (int n) { return juce::String (flats[n % 12]) + (n % 12 == 1 || n % 12 == 3 || n % 12 == 6 || n % 12 == 8 || n % 12 == 10 ? " " : "") + juce::String (n / 12 - 1); };
    if (now != 0)
    {
        if (now - 12 >= 28) m.addItem (1000 + now - 12, "An octave lower: " + nameOf (now - 12));
        if (now + 12 <= 76) m.addItem (1000 + now + 12, "An octave higher: " + nameOf (now + 12));
        m.addSeparator();
    }
    for (int o = 1; o <= 5; ++o)
    {
        juce::PopupMenu s; s.setLookAndFeel (&getLookAndFeel());
        for (int n = (o + 1) * 12; n < (o + 2) * 12; ++n) if (n >= 28 && n <= 76) s.addItem (1000 + n, nameOf (n), true, n == now);
        m.addSubMenu ("Octave " + juce::String (o) + (o == 4 ? " (from middle C)" : ""), s, true, nullptr, now != 0 && now / 12 - 1 == o);
    }
    m.addSeparator();
    m.addItem (1, "Off (no note)", true, now == 0);
    const auto r = localAreaToGlobal (column (j).toNearestInt());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (r).withParentComponent (getTopLevelComponent()),
                     [safe = juce::Component::SafePointer<AetherStage> (this), j] (int id) { if (safe != nullptr && id > 0) { safe->unsure[j] = false; safe->setNote (j, id == 1 ? 0 : id - 1000); } });
}

void AetherStage::drawChord (juce::Graphics& g, float setSt)
{
    using namespace sk::rite;
    const auto& P = cardOrPal();
    const auto c = centre(), mouse = getMouseXYRelative().toFloat();
    const auto disc = juce::Rectangle<float> (kDisc * 2.0f, kDisc * 2.0f).withCentre (c);
    g.setColour (P.panel); g.fillEllipse (disc);
    g.setColour (P.line); g.drawEllipse (disc, 1.0f);
    g.setColour (P.accent); g.setFont (cinzel (9.5f).withExtraKerningFactor (0.18f));
    g.drawText ("THE CHORD", juce::Rectangle<float> (110.0f, 12.0f).withCentre ({ c.x, c.y - 71.0f }), juce::Justification::centred, false);
    const auto name = [] (int m) { return juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, m), true, true, 4); };
    for (int j = 0; j < 3; ++j)
    {
        const auto r = column (j); const int m = noteMidi (param (pNote1 + j)), mv = juce::roundToInt (param (pMove1 + j));
        const bool on = m != 0, moves = on && mv != 0, hot = r.contains (mouse);
        g.setColour (P.bg.withAlpha (0.75f)); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (moves || hot ? P.accent : P.line); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, moves ? 1.5f : 1.0f);
        const float h = r.getHeight() / 3.0f; auto a = r;
        const auto top = a.removeFromTop (h), mid = a.removeFromTop (h), low = a;
        g.setColour (P.line); for (const float y : { mid.getY(), low.getY() }) g.fillRect (r.getX() + 7.0f, y, r.getWidth() - 14.0f, 0.8f);
        g.setColour (on ? P.ink : P.dim); g.setFont (cinzel (on ? 17.0f : 12.0f));
        g.drawFittedText (on ? name (m) + (unsure[j] ? "?" : "") : juce::String ("Off"), top.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (moves ? P.accent2 : P.dim); g.setFont (cinzel (moves ? 14.0f : 11.5f));
        g.drawFittedText (! on ? juce::String ("-") : moves ? (mv > 0 ? "+" : "") + juce::String (mv) + " st" : juce::String ("stays"), mid.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setFont (cinzel (15.0f));
        if (on) g.drawFittedText (name (m + juce::roundToInt ((float) mv + setSt)), low.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    const auto key = [&] (juce::Rectangle<float> r, const juce::String& t, bool lit)
    {
        const bool hot = r.contains (mouse);
        g.setColour (P.accent.withAlpha (lit ? 0.30f : hot ? 0.24f : 0.12f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (P.accent.withAlpha (hot || lit ? 1.0f : 0.7f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (P.ink); g.setFont (cinzel (9.2f).withExtraKerningFactor (0.04f));
        g.drawFittedText (t, r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    };
    key (listenKey(), "LISTEN", listening);
    if (canPutBack) key (backKey(), "PUT BACK", false);
    g.setColour (P.ink); g.setFont (cinzel (12.5f));
    g.drawText ("All notes " + juce::String (setSt > 0.004f ? "+" : "") + juce::String (setSt, 2), juce::Rectangle<float> (130.0f, 15.0f).withCentre ({ c.x, c.y + 70.0f }), juce::Justification::centred, false);
}

void AetherStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = cardOrPal();   // (light mode: the stage sits on a dark card)
    const auto c = centre();
    const auto angleOf = [] (float st) { return juce::jlimit (-24.0f, 24.0f, st) / 24.0f * kPi * 0.75f; };

    glow (g, c, 150.0f, P.glow, 0.05f + 0.2f * outSm + 0.15f * transSm);
    g.setColour (P.panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f);
    for (float r : { 62.0f, 98.0f, 120.0f })
    {
        g.setColour (P.line.withAlpha (r == 98.0f ? 0.9f : 0.5f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
    }
    // semitone ticks, longer on the octaves
    for (int s = -24; s <= 24; ++s)
    {
        const bool oct = s % 12 == 0, fifth = s % 12 == 7 || s % 12 == -5;
        const float a = angleOf ((float) s);
        g.setColour ((oct ? P.ink : P.dim).withAlpha (oct ? 0.9f : fifth ? 0.55f : 0.3f));
        g.drawLine (juce::Line<float> (onCircle (c, oct ? 104.0f : 110.0f, a), onCircle (c, 120.0f, a)), oct ? 1.6f : 1.0f);
    }
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.15f));
    g.setColour (P.dim.withAlpha (0.9f));
    for (int s : { -24, -12, 0, 12, 24 })
    {
        const auto p = onCircle (c, std::abs (s) == 24 ? 84.0f : 132.0f, angleOf ((float) s));   // the range ends sit inside: outside they are under the knobs
        g.drawText (s > 0 ? "+" + juce::String (s) : juce::String (s), juce::Rectangle<float> (p.x - 14.0f, p.y - 6.0f, 28.0f, 12.0f), juce::Justification::centred, false);
    }

    // the set pitch (a faint wedge from 0) and the pitch now (the needle)
    const float setSt = param (pPitch) + param (pFine) * 0.01f;
    arc (g, c, 113.0f, 0.0f, angleOf (setSt), P.accent.withAlpha (0.5f), 5.0f);
    const float a = angleOf (needle);
    glow (g, onCircle (c, 113.0f, a), 14.0f, P.glow, 0.5f + 0.4f * transSm);
    g.setColour (P.accent2);
    g.drawLine (juce::Line<float> (onCircle (c, 70.0f, a), onCircle (c, 118.0f, a)), 2.2f);
    g.fillEllipse (onCircle (c, 118.0f, a).x - 3.5f, onCircle (c, 118.0f, a).y - 3.5f, 7.0f, 7.0f);

    // the formants, on the inner ring: where they sit now
    const bool lock = param (pLock) > 0.5f || ((int) std::lround (param (pMode)) == 1 && param (pSound) > 0.5f);      // (Voice always keeps the throat)
    const float formantSt = lock ? param (pFormant) : setSt + param (pFormant);
    const auto fp = onCircle (c, 98.0f, angleOf (formantSt));
    g.setColour (lock ? P.accent2 : P.dim);
    g.drawEllipse (fp.x - 5.0f, fp.y - 5.0f, 10.0f, 10.0f, 1.5f);
    g.fillEllipse (fp.x - 1.8f, fp.y - 1.8f, 3.6f, 3.6f);

    if (chordMode()) { drawChord (g, setSt); return; }      // (the note columns take the middle)

    // level rings: in on the inside, out on the outside of the hub
    glow (g, c, 30.0f + 18.0f * inSm, P.dim, 0.18f + 0.3f * inSm);
    g.setColour (P.ink);
    g.setFont (cinzel (24.0f).withExtraKerningFactor (0.06f));
    juce::String t = (setSt > 0.004f ? "+" : "") + juce::String (setSt, 2);
    g.drawText (t, juce::Rectangle<float> (c.x - 56.0f, c.y - 24.0f, 112.0f, 26.0f), juce::Justification::centred, false);
    g.setColour (P.accent);
    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.3f));
    g.drawText ("SEMITONES", juce::Rectangle<float> (c.x - 56.0f, c.y + 4.0f, 112.0f, 14.0f), juce::Justification::centred, false);
    g.setColour (P.dim);
    juce::String under = lock ? "FORMANTS KEPT" : "FORMANTS FOLLOW";
    g.drawText (under, juce::Rectangle<float> (c.x - 100.0f, c.y + 20.0f, 200.0f, 14.0f), juce::Justification::centred, false);
}

void AetherStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    const auto c = centre();
    const float d = std::hypot (p.x - c.x, p.y - c.y);
    dragColumn = -1;
    if (chordMode() && d < kDisc)
    {
        if (e.mods.isPopupMenu()) { if (const int j = columnAt (p); j >= 0) noteMenu (j); return; }
        if (listenKey().contains (p)) { listen(); return; }
        if (canPutBack && backKey().contains (p)) { for (int j = 0; j < 3; ++j) { setNote (j, before[j]); unsure[j] = false; } canPutBack = false; said.clear(); return; }
        if (const int j = columnAt (p); j >= 0)
        {
            if (noteMidi (param (pNote1 + j)) == 0 || p.y < column (j).getY() + column (j).getHeight() / 3.0f) { noteMenu (j); return; }
            dragColumn = j; dragging = true; startY = p.y; dragBegin (pMove1 + j);
            return;
        }
        if (p.y < c.y + 60.0f) return;      // (the gaps between the columns do nothing; "All notes" drags Pitch)
    }
    if (d < 135.0f)
    {
        dragging = true;
        startY = p.y;
        dragBegin (pPitch);
    }
}

void AetherStage::stageDrag (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (! dragging) return;
    if (dragColumn >= 0) { dragSet (std::round (dragStartValue - (p.y - startY) / 9.0f)); return; }
    const float per = e.mods.isShiftDown() ? 40.0f : 5.0f;   // pixels per semitone
    dragSet (dragStartValue - (p.y - startY) / per);
}

void AetherStage::stageWheel (juce::Point<float> p, const juce::MouseWheelDetails& w)
{
    if (chordMode())
        if (const int j = columnAt (p); j >= 0)
        {
            wheelSum += w.deltaY * 4.0f;      // whole semitones: a notch or a short swipe each
            if (std::abs (wheelSum) >= 1.0f || (! w.isSmooth && w.deltaY != 0.0f))
            {
                setParam (pMove1 + j, param (pMove1 + j) + (wheelSum > 0.0f ? 1.0f : -1.0f));
                wheelSum = 0.0f;
            }
            return;
        }
    setParam (pPitch, param (pPitch) + w.deltaY * 4.0f);
}

void AetherStage::stageDouble (juce::Point<float> p)
{
    const auto c = centre();
    if (chordMode() && std::hypot (p.x - c.x, p.y - c.y) < kDisc && p.y < c.y + 60.0f)
    {
        if (const int j = columnAt (p); j >= 0 && p.y > column (j).getY() + column (j).getHeight() / 3.0f) resetParam (pMove1 + j);
        return;
    }
    resetParam (pPitch);
}

//==============================================================================
AetherEditor::AetherEditor (AetherProcessor& p)
    : Editor (p, { "Aether", kAbout, drawMark, 0, 0, {}, {}, false, 0, "pitch and formants, kept clean" }), typed (p), stage (p)
{
    setStage (stage);

    node (pFine,    "Fine",      0.0f);
    node (pFormant, "Formant",  45.0f);
    nodeTonal = node (pTonal, "Tonality", 90.0f);
    nodeTrans = node (pTrans, "Transients", 135.0f);
    node (pMix,     "Mix",     180.0f);
    node (pOutput,  "Output",  225.0f);
    nodeWeight = node (pWeight, "Weight", 270.0f);
    nodePunch = node (pPunch, "Punch", 315.0f);

    lockButton = button ("KEEP FORMANTS: OFF", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pLock).id);
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (proc.getParam (pLock) > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    });
    lockButton->setTooltip ("On: a voice keeps its own character while the pitch moves. Off: the character moves with the pitch, like a tape.");
    linkButton = button ("STEREO LINK: ON", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pLink).id);
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (proc.getParam (pLink) > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    });
    linkButton->setTooltip ("On: both channels move together and the stereo image survives.");
    modeButton = button ("MODE: SPECTRAL", [this]
    {
        juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
        static const char* const what[4] = { "Spectral: anything", "Voice: one voice, throat kept", "PSOLA: one voice, in grains", "Chord: single notes in a chord" };
        const int now = juce::jlimit (0, 3, (int) std::lround (proc.getParam (pMode)));
        for (int i = 0; i < 4; ++i) m.addItem (i + 1, what[i], true, i == now);
        const juce::Component::SafePointer<AetherEditor> safe (this);      // (not in the inner lambda's capture: MSVC reads `this` there as the outer lambda)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (modeButton).withParentComponent (getTopLevelComponent()),
                         [safe] (int id)
                         {
                             if (safe == nullptr || id < 1) return;
                             if (id == 2 || id == 4) safe->set (pSound, 1.0f);      // picked by hand in a session from before 1.24: the new Voice and Chord
                             safe->set (pMode, (float) (id - 1));
                         });
    });
    modeButton->setTooltip ("Spectral: anything. Voice: one voice; the pitch moves, the throat, breath and consonants stay. PSOLA: one voice cut into grains at each period (33 ms). Chord: moves single notes inside a chord, distorted or not (181 ms). PSOLA and Chord change the delay, so don't automate Mode while it plays.");
    { int k = 0; for (auto* n : { nodeTonal, nodeTrans, nodeWeight, nodePunch }) { addChildComponent (veil[k]); veil[k].setBounds (n->getBounds()); ++k; } }
    addChildComponent (oldSound);
    oldSound.setBounds (W - 18 - 230, H - 72, 230, 18);
    oldSound.setTooltip ("This session was made before 1.24 and keeps the sound it had. Click for the new sound: Voice keeps the throat, Keep Formants and Formant work in Chord, and Keep Formants holds the level of high voices. Engine sound, in the settings, goes back.");
    oldSound.onClick = [this] { set (pSound, 1.0f); };

    sk::rite::dialsOnCard() = true;
    enableLightMode (aetherPalette);   // the Light mode row, first in the settings
    setting (pQuality, "Quality");
    setting (pOutput, "Output");
    setting (pBody, "Body");
    setting (pFTrack, "Formant tracking");
    setting (pLowDetail, "Low detail");
    for (int k = pNote1; k <= pMove3; ++k) claimMain (k);      // (on the dial, in Chord mode)
    setting (pSound, "Engine sound");
    enableCardFx (sk::fx::calm, sk::fx::embersFx);   // card effects, always Calm with embers (no switch in the drawer; delete this line for the original window)
    tick();      // the buttons and the dimmed dials are right from the first picture
}

void AetherEditor::Veil::paint (juce::Graphics& g)
{
    g.setColour (sk::rite::screenPal().bg.withAlpha (0.6f));      // (the dials stand on the dark ink in both looks)
    const float x = (float) getWidth() * 0.5f;
    g.fillEllipse (x - 27.0f, 6.0f, 54.0f, 54.0f);
    g.fillRoundedRectangle (x - 40.0f, 62.0f, 80.0f, 17.0f, 5.0f);
}

void AetherEditor::OldSound::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    g.setColour (isMouseOver() ? P.ink : P.accent);
    g.setFont (sk::rite::cinzel (11.0f));
    g.drawFittedText ("1.23 sound: click for the new one", getLocalBounds(), juce::Justification::centredRight, 1, 0.8f);
}

void AetherEditor::set (int index, float plain)
{
    if (auto* p = proc.state->getParameter (proc.info (index).id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void AetherEditor::tick()
{
    const bool lk = proc.getParam (pLock) > 0.5f, ln = proc.getParam (pLink) > 0.5f, fresh = proc.getParam (pSound) > 0.5f;
    const int md = juce::jlimit (0, 3, (int) std::lround (proc.getParam (pMode)));
    if (const int now = md * 8 + (lk ? 1 : 0) + (ln ? 2 : 0) + (fresh ? 4 : 0); now != lastState && modeButton != nullptr && lockButton != nullptr && linkButton != nullptr)
    {
        lastState = now;
        const bool always = md == 1 && fresh, chordOld = md == 3 && ! fresh, blocks = md >= 2;      // PSOLA and Chord work on the whole sound
        lockButton->setButtonText (always ? "KEEP FORMANTS: ALWAYS" : lk ? "KEEP FORMANTS: ON" : "KEEP FORMANTS: OFF");
        linkButton->setButtonText (blocks ? "STEREO LINK: ALWAYS" : ln ? "STEREO LINK: ON" : "STEREO LINK: OFF");
        modeButton->setButtonText ("MODE: " + juce::String (kModeNames[md]).toUpperCase());
        // what the mode does not use is dimmed (it can still be turned and automated: it counts again in the other modes)
        const juce::String no = "Not used in " + juce::String (kModeNames[md]) + ". ";
        const auto dim = [] (juce::Component& c, bool off) { c.setAlpha (off ? 0.45f : 1.0f); };
        int k = 0;
        for (auto [n, id] : { std::pair<sk::rite::Node*, int> { nodeTonal, pTonal }, { nodeTrans, pTrans }, { nodeWeight, pWeight }, { nodePunch, pPunch } })
        {
            veil[k++].setVisible (blocks);
            n->setTooltip ((blocks ? no : juce::String()) + proc.paramHelp (id));
        }
        dim (*linkButton, blocks); dim (*lockButton, always || chordOld);
        linkButton->setTooltip (blocks ? "Not used in " + juce::String (kModeNames[md]) + ": both channels always move together." : juce::String ("On: both channels move together and the stereo image survives."));
        lockButton->setTooltip (always ? "Voice always keeps the singer's throat. Formant makes the voice smaller or larger."
                                : chordOld ? "Does nothing in Chord with the 1.23 sound."
                                : md == 3 ? "On: the chord keeps its own tone while its notes move. You hear it with Pitch and big moves, hardly when one note moves a semitone."
                                : "On: a voice keeps its own character while the pitch moves. Off: the character moves with the pitch, like a tape.");
        oldSound.setVisible (! fresh && (md == 1 || md == 3 || (md == 0 && lk)));
        for (juce::Component* c : { (juce::Component*) lockButton, (juce::Component*) linkButton, (juce::Component*) modeButton }) c->repaint();
    }
    if (stage.haveView && nodeTrans != nullptr)
    {
        nodeTrans->lit = juce::jlimit (0.0f, 1.0f, stage.view.transient);
        nodeTrans->repaint();
    }
}

void AetherEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    const int md = juce::jlimit (0, 3, v.mode);
    s = juce::String (kModeNames[md]) + (md >= 2 ? juce::String() : "   .   " + juce::String (kQualityNames[juce::jlimit (0, 2, v.quality)]))
        + "   .   latency " + juce::String ((double) v.latencyMs10 * 0.1, 1) + " ms";
    if (md == 3) s = "Chord   .   181 ms   .   " + stage.chordStatus();
    else if (md == 1 && v.quality == 0) s += "   .   low voices: use Balanced";
    else if (md > 0) s += v.voiceHz > 0.0f ? "   .   voice " + juce::String (juce::roundToInt (v.voiceHz)) + " Hz" : juce::String ("   .   no voice heard");
    else s += "   .   drag the dial to set the pitch";
}
