#include "TonguesEditor.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace tng;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void tonguesPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff171428);
        P.line = juce::Colour (0xff3a3355);
        P.ink = juce::Colour (0xffece6f6);
        P.dim = juce::Colour (0xff9a90b8);
        P.accent = juce::Colour (0xffb48cf0);
        P.accent2 = juce::Colour (0xffe6d8ff);
        P.glow = juce::Colour (0xffc8a0ff);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the little tongue-of-flame / speech mark beside the title
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getY() + 2.0f);
        p.quadraticTo (r.getX(), r.getBottom(), r.getCentreX(), r.getBottom() - 1.0f);
        p.quadraticTo (r.getRight(), r.getBottom(), r.getRight(), r.getY() + 2.0f);
        g.strokePath (p, juce::PathStrokeType (2.0f));
        g.drawLine (r.getCentreX(), r.getY() + 3.0f, r.getCentreX(), r.getBottom() - 4.0f, 1.6f);
    }

    const char* const kAbout =
        "Tongues re-speaks your voice in an invented language, for the chatter of the people of your game.\n\n"
        "ARM INPUT and say something (or drop a file on the tablets), choose a language, and a moment later there are up to eight takes (the cards): each says "
        "something different, with your timing, your rhythm and your melody. Click a card to hear it; drag them all out of the chip as mono 24-bit WAVs. "
        "SUMMON makes a fresh batch.\n\n"
        "How it works: your speech is analysed (pitch, loudness, voiced and unvoiced), and a new voice is rendered from it. Every loudness peak is a syllable and gets "
        "a vowel from the language, the vowels gliding into each other; every unvoiced stretch becomes one of the language's consonants. It is not a pitch shifter and "
        "does not change what you said into other words: it changes what the mouth is doing.\n\n"
        "Size is the speaker's throat (and voice); Pitch shifts the voice; Lilt is how much of your melody is kept (50% as spoken, 0% flat, 100% sing-song); Mumble slurs the "
        "syllables together; Rasp is grit; Chirp turns every syllable into a short pitched blip on its own note, the way characters in cosy games babble (try the Critter language at 100%). Variety is how different the takes are from each other: at 0 every take says the same thing.";
}

juce::AudioProcessorEditor* TonguesTraits::createEditor (sk::SkProcessorBase& p)
{
    tonguesPalette();
    return sk::rite::makeEditor<TonguesEditor> (static_cast<TonguesProcessor&> (p));
}

//==============================================================================
TongueSet::TongueSet (TonguesProcessor& p) : proc (p)
{
    batch = (int) proc.state->state.getProperty ("batch", 0);
    refresh();
}

TongueSet::~TongueSet()
{
    renderer.stop();
    const juce::ScopedLock sl (session->lock);
    for (auto& path : session->written)
        if (! session->kept.contains (path)) juce::File (path).deleteFile();
}

void TongueSet::refresh()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    hasOwn = m.size() >= 5 && m[2] > 0.0f;
    secs = hasOwn && m[0] > 0.0f ? m[2] / m[0] : 0.0;
    peaks = hasOwn ? sk::render::waveformPeaks (a, m, 96) : std::vector<float>();
    // a cheap fingerprint of your speech, so our own writes of the takes never look like a change
    juce::uint64 h = 1469598103934665603ull;
    if (hasOwn)
    {
        const int len = (int) m[2];
        auto mixIn = [&h] (juce::uint64 v) { h ^= v; h *= 1099511628211ull; };
        mixIn ((juce::uint64) len);
        const int step = juce::jmax (1, len / 256);
        for (int i = 0; i < len && (size_t) i < a.size(); i += step) { float f = a[(size_t) i]; juce::uint32 u; std::memcpy (&u, &f, 4); mixIn (u); }
    }
    srcStamp = h;
}

juce::String TongueSet::soundName() const
{
    const auto n = proc.state->state.getProperty ("soundName", "").toString();
    return hasOwn ? (n.isNotEmpty() ? n : juce::String ("Your speech")) : juce::String();
}

void TongueSet::captured()
{
    proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
    refresh();
    dirty = true;
    pendingPlay = true;
}

bool TongueSet::load (const juce::File& f, juce::String& error)
{
    if (! sk::render::loadFileToSlot (proc, f, 0, tng::Dsp::kMaxSeconds, error, true)) return false;
    proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
    refresh();
    dirty = true;
    pendingPlay = true;
    return true;
}

void TongueSet::forget()
{
    sk::render::setMemorySlot (proc, 0, {}, proc.engineSampleRate(), 0.0f);
    proc.state->state.setProperty ("soundName", "", nullptr);
    refresh();
    dirty = true;
}

void TongueSet::browse (std::function<void (const juce::String&)> done)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, done] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            load (f, err);
            if (done) done (err);
        });
}

void TongueSet::summon()
{
    ++batch;
    proc.state->state.setProperty ("batch", batch, nullptr);
    dirty = true;
    quiet = 99;
    pendingPlay = true;
}

std::vector<juce::File> TongueSet::files() const { const juce::ScopedLock sl (session->lock); return session->latest; }
std::vector<TakeInfo> TongueSet::infos() const { const juce::ScopedLock sl (session->lock); return session->infos; }

void TongueSet::keep (const std::vector<juce::File>& f)
{
    const juce::ScopedLock sl (session->lock);
    for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName());
}

// What a render depends on. 'look' covers what changes the character (the language): a change there plays the first take when it is ready.
juce::uint64 TongueSet::hash (juce::uint64& look) const
{
    juce::uint64 h = 1469598103934665603ull;
    auto mixIn = [&h] (const void* data, size_t n)
    {
        auto* b = static_cast<const unsigned char*> (data);
        for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
    };
    for (int i = 0; i < proc.numParams(); ++i)
    {
        if (i == pOutput || i == pCeiling) continue;   // level only: no new render
        const float v = proc.getParam (i);
        mixIn (&v, sizeof v);
    }
    const unsigned int sd = proc.currentSeed();
    mixIn (&sd, sizeof sd);
    mixIn (&batch, sizeof batch);
    const double r = proc.engineSampleRate();
    mixIn (&r, sizeof r);
    mixIn (&srcStamp, sizeof srcStamp);
    look = (juce::uint64) (proc.getParam (pLanguage) + 0.5f) + 1u;
    return h;
}

tng::Params TongueSet::currentParams (TonguesProcessor& p)
{
    tng::Params q;
    q.language = juce::roundToInt (p.getParam (pLanguage));
    q.takes = juce::roundToInt (p.getParam (pTakes));
    q.size = p.getParam (pSize);
    q.pitch = p.getParam (pPitch);
    q.lilt = p.getParam (pLilt);
    q.mumble = p.getParam (pMumble);
    q.rasp = p.getParam (pRasp);
    q.chirp = p.getParam (pChirp);
    q.variety = p.getParam (pVariety);
    return q;
}

void TongueSet::poll (int memVersion)
{
    if (memVersion != lastMem)
    {
        lastMem = memVersion;
        const auto before = srcStamp;
        refresh();
        if (srcStamp != before) dirty = true;
    }
    juce::uint64 look = 0;
    const auto h = hash (look);
    if (h != lastHash)
    {
        if (lastHash != 0 && look != lookHash) pendingPlay = true;
        lastHash = h; lookHash = look;
        dirty = true; quiet = 0;
    }
    else ++quiet;
    if (dirty && quiet > 3)   // a moment after the last change
    {
        dirty = false;
        request();
    }
}

namespace
{
    bool writeMono (const juce::File& f, const std::vector<float>& x, double sr)
    {
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 1, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        const float* chans[1] = { x.data() };
        return w->writeFromFloatArrays (chans, 1, (int) x.size());
    }
}

void TongueSet::request()
{
    std::vector<float> a, m;
    proc.readMemory (a, m);
    const tng::Params prm = currentParams (proc);
    if (! (m.size() >= 5 && m[2] > 0.0f)) return;       // nothing to re-speak yet
    const size_t len = juce::jmin ((size_t) m[2], a.size());
    const std::vector<float> srcAudio (a.begin(), a.begin() + (long) len);
    const float srcPeak = m[3], srcFlag = m[4];
    const unsigned int sd = proc.currentSeed() ^ ((unsigned int) batch * 2654435761u);
    const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const auto folder = sk::render::renderFolder ("Tongues");
    const auto base = juce::File::createLegalFileName ("Tongues - " + juce::String (kLanguageNames[juce::jlimit (0, kLanguages - 1, prm.language)])
                                                       + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
    auto sess = session;
    auto* procPtr = &proc;
    renderer.request ([prm, srcAudio, srcPeak, srcFlag, sd, rate, folder, base, sess, procPtr] (juce::File& out, const std::atomic<bool>& cancel)
    {
        std::vector<tng::Take> takes;
        if (! tng::renderTakes (prm, srcAudio.data(), (int) srcAudio.size(), rate, sd, takes, &cancel)) return false;

        std::vector<juce::File> files;
        std::vector<TakeInfo> infos;
        for (size_t i = 0; i < takes.size(); ++i)
        {
            TakeInfo inf;
            inf.have = true;
            inf.seconds = takes[i].seconds;
            inf.f0 = takes[i].f0;
            inf.syllables = takes[i].syllables;
            const size_t n = takes[i].audio.size();
            for (size_t b = 0; b < inf.peaks.size(); ++b)
            {
                float pk = 0.0f;
                const size_t s0 = n * b / inf.peaks.size(), s1 = juce::jmax (s0 + 1, n * (b + 1) / inf.peaks.size());
                for (size_t k = s0; k < s1 && k < n; ++k) pk = juce::jmax (pk, std::abs (takes[i].audio[k]));
                inf.peaks[b] = pk;
            }
            infos.push_back (inf);
            files.push_back (folder.getChildFile (base + " - take " + juce::String ((int) i + 1) + " - " + juce::String (takes[i].seconds, 1) + "s.wav"));
            if (! writeMono (files.back(), takes[i].audio, rate)) return false;
        }

        // into the engine's memory: your speech (slot 0) and the takes, so they can be auditioned and saved
        {
            std::vector<float> na = srcAudio, nm { (float) rate, (float) tng::Dsp::SLOTS };
            nm.push_back ((float) srcAudio.size()); nm.push_back (srcPeak); nm.push_back (srcFlag);
            for (int s = 0; s < kMaxTakes; ++s)
            {
                if ((size_t) s < takes.size())
                {
                    float pk = 0.0f;
                    for (float v : takes[(size_t) s].audio) pk = juce::jmax (pk, std::abs (v));
                    nm.push_back ((float) takes[(size_t) s].audio.size()); nm.push_back (pk); nm.push_back (1.0f);
                    na.insert (na.end(), takes[(size_t) s].audio.begin(), takes[(size_t) s].audio.end());
                }
                else { nm.push_back (0.0f); nm.push_back (0.0f); nm.push_back (0.0f); }
            }
            procPtr->loadMemory (std::move (na), std::move (nm));
        }

        out = files.empty() ? juce::File() : files[0];
        const juce::ScopedLock sl (sess->lock);
        for (auto& f : files) sess->written.add (f.getFullPathName());
        sess->latest = files;
        sess->infos = infos;
        while (sess->written.size() > kMaxTakes * 3)
        {
            const auto old = sess->written[0];
            if (! sess->kept.contains (old)) juce::File (old).deleteFile();
            sess->written.remove (0);
        }
        return true;
    });
}

//==============================================================================
TonguesStage::TonguesStage (TonguesProcessor& p, TongueSet& s) : Stage (p), typed (p), set (s) {}

void TonguesStage::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f)) { if (onFile) onFile (juce::File (f)); return; }
}

juce::Rectangle<float> TonguesStage::tablet (int i)
{
    const auto c = centre();
    const auto p = sk::rite::onCircle (c, 76.0f, (float) i * kTwoPi / (float) kLanguages);
    return { p.x - 30.0f, p.y - 14.0f, 60.0f, 28.0f };
}

juce::Rectangle<float> TonguesStage::card (int i)
{
    const auto c = centre();
    return { c.x - 168.0f + 42.0f * (float) i, c.y + 100.0f, 38.0f, 20.0f };
}

int TonguesStage::hitTest (juce::Point<float> p) const
{
    for (int i = 0; i < kLanguages; ++i) if (tablet (i).expanded (3.0f).contains (p)) return i;
    for (int i = 0; i < kMaxTakes; ++i) if (card (i).expanded (2.0f).contains (p) && i < (int) infos.size()) return 100 + i;
    return -1;
}

void TonguesStage::stageMove (juce::Point<float> p) { hover = hitTest (p); }

void TonguesStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const int h = hitTest (p);
    if (h >= 0 && h < 100) setParam (pLanguage, (float) h);
    else if (h >= 100 && onTake) onTake (h - 100);
}

void TonguesStage::update (float dt)
{
    if (typed.copyView (view)) haveView = true;
    infos = set.infos();
    levelSm += (view.level - levelSm) * 0.35f;
    mouth += ((view.playing ? 0.25f + 0.75f * juce::jmin (1.0f, view.level * 2.0f) : 0.0f) - mouth) * 0.3f;
    busyAngle += dt * 3.0f;
    const int lang = juce::jlimit (0, kLanguages - 1, juce::roundToInt (param (pLanguage)));
    for (int i = 0; i < kLanguages; ++i) litSm[(size_t) i] += ((i == lang ? 1.0f : 0.0f) - litSm[(size_t) i]) * 0.25f;

    // runes rise from the mouth while a take is speaking
    spawn += dt * (view.playing ? 10.0f + 20.0f * levelSm : 0.0f);
    juce::Random rnd;
    while (spawn >= 1.0f)
    {
        spawn -= 1.0f;
        const float a = rnd.nextFloat() * kTwoPi, sp = 30.0f + 40.0f * rnd.nextFloat();
        runes.push_back ({ 0.0f, 0.0f, std::sin (a) * sp, -std::cos (a) * sp * 0.8f - 10.0f, 1.0f, rnd.nextInt (8) });
    }
    for (auto& r : runes) { r.x += r.vx * dt; r.y += r.vy * dt; r.life -= dt * 0.8f; }
    runes.erase (std::remove_if (runes.begin(), runes.end(), [] (const Rune& r) { return r.life <= 0.0f; }), runes.end());
}

void TonguesStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = sk::rite::cardOrPal();
    const auto c = centre();
    const float t = (float) time;
    const int lang = juce::jlimit (0, kLanguages - 1, juce::roundToInt (param (pLanguage)));

    // the tablets, in a ring, with the way to the middle
    for (int i = 0; i < kLanguages; ++i)
    {
        const auto r = tablet (i);
        const float lit = litSm[(size_t) i];
        const bool hot = hover == i;
        if (lit > 0.02f)
        {
            glow (g, r.getCentre(), 34.0f, P.glow, 0.28f * lit);
            g.setColour (P.accent.withAlpha (0.25f * lit));
            g.drawLine (c.x, c.y, r.getCentreX(), r.getCentreY(), 1.0f);
        }
        g.setColour (P.panel.interpolatedWith (P.accent.withAlpha (1.0f), 0.15f * lit));
        grimoire::fillBox (g, r, 4.0f);
        g.setColour ((hot ? P.accent2 : P.line).interpolatedWith (P.accent, lit));
        grimoire::drawBox (g, r, 4.0f, 1.0f + lit);
        g.setColour (P.ink.withAlpha (0.55f + 0.45f * lit));
        g.setFont (cinzel (9.5f).withExtraKerningFactor (0.1f));
        g.drawFittedText (juce::String (kLanguageNames[i]).toUpperCase(), r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.6f);
    }

    // your voice, as bars, carried through the language to the mouth
    {
        const auto& w = set.wave();
        const int n = (int) w.size();
        if (n > 0)
        {
            juce::Path p;
            for (int i = 0; i < n; ++i)
            {
                const float x = c.x - 38.0f + 76.0f * (float) i / (float) n;
                const float h = 1.0f + 12.0f * std::sqrt (w[(size_t) i]);
                p.startNewSubPath (x, c.y - 28.0f - h * 0.5f);
                p.lineTo (x, c.y - 28.0f + h * 0.5f);
            }
            g.setColour (P.dim.withAlpha (0.8f));
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }
        else
        {
            g.setColour (P.line);
            g.drawLine (c.x - 38.0f, c.y - 28.0f, c.x + 38.0f, c.y - 28.0f, 1.0f);
        }
    }

    // the mouth: a ring that opens as a take speaks
    {
        const float rr = 10.0f + 7.0f * mouth;
        glow (g, c, 36.0f, P.glow, 0.08f + 0.5f * levelSm);
        g.setColour (P.bg);
        g.fillEllipse (c.x - rr - 3.0f, c.y - rr * 0.6f - 3.0f, (rr + 3.0f) * 2.0f, rr * 1.2f + 6.0f);
        g.setColour (P.accent2.withAlpha (0.9f));
        g.drawEllipse (c.x - rr, c.y - rr * 0.6f, rr * 2.0f, rr * 1.2f, 1.6f);
        g.setColour (P.accent.withAlpha (0.35f + 0.5f * mouth));
        g.fillEllipse (c.x - rr * 0.6f, c.y - rr * 0.3f, rr * 1.2f, rr * 0.6f);
    }

    // runes rising out of it
    for (const auto& r : runes)
    {
        const juce::Point<float> p (c.x + r.x, c.y + r.y);
        g.setColour (P.accent2.withAlpha (juce::jlimit (0.0f, 1.0f, r.life)));
        juce::Path gl;
        const float s = 4.5f;
        switch (r.glyph)
        {
            case 0: gl.startNewSubPath (p.x - s, p.y - s); gl.lineTo (p.x, p.y + s); gl.lineTo (p.x + s, p.y - s); break;
            case 1: gl.startNewSubPath (p.x, p.y - s); gl.lineTo (p.x, p.y + s); gl.startNewSubPath (p.x - s, p.y); gl.lineTo (p.x + s, p.y); break;
            case 2: gl.addEllipse (p.x - s * 0.7f, p.y - s * 0.7f, s * 1.4f, s * 1.4f); gl.startNewSubPath (p.x, p.y + s * 0.7f); gl.lineTo (p.x, p.y + s * 1.6f); break;
            case 3: gl.startNewSubPath (p.x - s, p.y + s); gl.lineTo (p.x - s, p.y - s); gl.lineTo (p.x + s, p.y); gl.lineTo (p.x - s, p.y + s * 0.2f); break;
            case 4: gl.startNewSubPath (p.x - s, p.y - s); gl.lineTo (p.x + s, p.y + s); gl.startNewSubPath (p.x + s, p.y - s); gl.lineTo (p.x - s, p.y + s); break;
            case 5: gl.addTriangle (p.x, p.y - s, p.x - s, p.y + s, p.x + s, p.y + s); break;
            case 6: gl.startNewSubPath (p.x - s, p.y - s); gl.lineTo (p.x + s, p.y - s); gl.lineTo (p.x - s, p.y + s); gl.lineTo (p.x + s, p.y + s); break;
            default: gl.startNewSubPath (p.x - s, p.y); gl.quadraticTo (p.x, p.y - s * 1.6f, p.x + s, p.y); break;
        }
        g.strokePath (gl, juce::PathStrokeType (1.2f));
    }

    // the takes, as cards
    for (int i = 0; i < kMaxTakes; ++i)
    {
        const auto r = card (i);
        const bool have = i < (int) infos.size() && infos[(size_t) i].have;
        const bool playing = haveView && view.playing && view.playSlot == i + 1;
        const bool hot = hover == 100 + i;
        g.setColour (P.panel.withAlpha (have || sk::lightmode::on() ? 1.0f : 0.4f));   // (on paper an empty card is a dark one, not a grey veil)
        grimoire::fillBox (g, r, 3.0f);
        g.setColour (playing ? P.accent2 : (hot ? P.accent : P.line.withAlpha (have ? 1.0f : 0.5f)));
        grimoire::drawBox (g, r, 3.0f, playing ? 1.8f : 1.0f);
        if (have)
        {
            const auto& pk = infos[(size_t) i].peaks;
            juce::Path p;
            for (size_t b = 0; b < pk.size(); ++b)
            {
                const float x = r.getX() + 3.0f + (r.getWidth() - 6.0f) * (float) b / (float) pk.size();
                const float h = 1.0f + 8.0f * pk[b];
                p.startNewSubPath (x, r.getCentreY() - h); p.lineTo (x, r.getCentreY() + h);
            }
            g.setColour (playing ? P.accent2 : P.accent.withAlpha (0.8f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
            if (playing)
            {
                const float x = r.getX() + 3.0f + (r.getWidth() - 6.0f) * view.pos;
                g.setColour (P.ink);
                g.drawLine (x, r.getY() + 3.0f, x, r.getBottom() - 3.0f, 1.2f);
            }
        }
    }

    // readout
    g.setColour (P.bg.withAlpha (0.88f));
    grimoire::fillBox (g, c.x - 125.0f, c.y + 83.0f, 250.0f, 16.0f, 3.0f);
    g.setColour (P.accent);
    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.3f));
    g.drawText (juce::String (kLanguageBlurb[lang]).toUpperCase(), juce::Rectangle<float> (c.x - 150.0f, c.y + 84.0f, 300.0f, 14.0f), juce::Justification::centred, false);

    if (set.busy())
    {
        arc (g, c, 116.0f, busyAngle, busyAngle + 1.2f, P.accent.withAlpha (0.8f), 2.0f);
        glow (g, onCircle (c, 116.0f, busyAngle + 1.2f), 10.0f, P.glow, 0.7f);
    }
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.18f));
        g.fillEllipse (c.x - 150.0f, c.y - 150.0f, 300.0f, 300.0f);
        g.setColour (P.accent2);
        g.setFont (cinzel (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("DROP TO BE SPOKEN", juce::Rectangle<float> (c.x - 150.0f, c.y - 80.0f, 300.0f, 20.0f), juce::Justification::centred, false);
    }
    juce::ignoreUnused (t);
}

//==============================================================================
TonguesEditor::TonguesEditor (TonguesProcessor& p)
    : Editor (p, []
      {
          sk::rite::Spec s { "Tongues", kAbout, drawMark };
          s.sub = "your voice in an invented tongue";
          return s;
      }()), typed (p), set (p), stage (p, set)
{
    setStage (stage);
    sk::rite::dialsOnCard() = true;
    enableLightMode (tonguesPalette);   // the Light mode row, first in the settings

    // seven dials on the ring
    static const struct { int param; const char* label; } dials[7] = {
        { pSize, "Size" }, { pPitch, "Pitch" }, { pLilt, "Lilt" }, { pMumble, "Mumble" }, { pRasp, "Rasp" }, { pChirp, "Chirp" }, { pVariety, "Variety" } };
    for (int i = 0; i < 7; ++i) node (dials[i].param, dials[i].label, 360.0f * (float) i / 7.0f);

    armButton = button ("ARM INPUT", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then speak (or play something on the track): it is recorded and re-spoken. Click again to cancel.");
    summonButton = button ("SUMMON", [this] { set.summon(); });
    summonButton->setTooltip ("A fresh batch of takes.");

    chip.readyText = "DRAG THE TAKES";
    chip.busyText = "SPEAKING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the takes into your DAW or game project as mono 24-bit WAVs. Right-click to save copies.");
    setDragSet (chip);

    stage.onTake = [this] (int i) { typed.sendCommand (cmdTake0 + i); };
    stage.onFile = [this] (const juce::File& f)
    {
        juce::String err;
        if (set.load (f, err)) msg = "Speaking: " + f.getFileNameWithoutExtension();
        else msg = err;
        msgTicks = 30;
    };

    setting (pTakes, "Takes");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    outputSettings();
    settingButton ("LOAD FILE", [this] { set.browse ([this] (const juce::String& e) { if (e.isNotEmpty()) { msg = e; msgTicks = 30; } }); });
    settingButton ("FORGET SPEECH", [this] { set.forget(); });
}

void TonguesEditor::tick()
{
    const auto& v = stage.view;
    if (stage.haveView)
    {
        set.poll (v.memVersion);
        if (lastCaptures >= 0 && v.captures != lastCaptures)
        {
            set.captured();
            msg = "Speech recorded";
            msgTicks = 30;
        }
        lastCaptures = v.captures;
        armButton->setToggleState (v.armed || v.recording, juce::dontSendNotification);
        armButton->setButtonText (v.recording ? "RECORDING" : (v.armed ? "ARMED..." : "ARM INPUT"));
        summonButton->busy = set.busy();
        const int done = set.doneCount();
        if (done != lastDone)
        {
            lastDone = done;
            if (set.wantsPlay()) typed.sendCommand (cmdTake0);
        }
    }
    if (msgTicks > 0) --msgTicks;
}

void TonguesEditor::status (juce::String& s)
{
    if (msgTicks > 0 && msg.isNotEmpty()) { s = msg; return; }
    if (! set.hasSound())
    {
        s = stage.view.recording ? juce::String ("Recording...") : (stage.view.armed ? juce::String ("Armed: speak, or play something on the track") : juce::String ("Arm input and speak, or drop a sound on the tablets"));
        return;
    }
    const auto infos = set.infos();
    const juce::String who = kLanguageNames[juce::jlimit (0, kLanguages - 1, juce::roundToInt (typed.getParam (pLanguage)))];
    if (set.busy()) { s = "Speaking " + who + "..."; return; }
    s = who + " from " + set.soundName() + "   .   " + juce::String ((int) infos.size()) + " takes ready: click one to hear it";
}
