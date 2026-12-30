#pragma once

// Batch II helpers for one-shot plugins (Castbound, Loot):
//
//   - loadPacked(): decode a dropped audio file into the engine's packed
//     memory format (one slot), so it is resampled, used and saved with the
//     session like captured audio
//   - renderOneShot(): run a private copy of an engine offline (stereo) and
//     collect the whole one-shot, start to finish
//   - Renderer: does that on a background thread whenever something changes,
//     writing a WAV into "Audio Summoner/Renders/<Plugin>". Only a few are
//     kept while the plugin is open, and when its window closes every render
//     you didn't drag into your DAW is deleted.
//   - DragChip: the "drag it into your DAW" handle (right-click to save a copy)
//   - waveformPeaks(): a small thumbnail of the loaded sound

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include "SkUI.h"
#include "SkTake.h"
#include "SkSpatial.h"

namespace sk::render
{
    inline bool isAudioFile (const juce::String& path)
    {
        const auto ext = juce::File (path).getFileExtension().toLowerCase();
        return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg" || ext == ".mp3"
            || ext == ".m4a" || ext == ".caf" || ext == ".wma";
    }

    // Decodes a file to mono (at most maxSeconds, leading silence trimmed) as
    // packed memory for one slot: meta = [rate, 1, length, peak, 1].
    // tidyEnds (opt-in): the silence at the end goes too, and both cuts are faded outside the sound (SkTake.h).
    inline bool loadPacked (const juce::File& file, double maxSeconds, std::vector<float>& audio, std::vector<float>& meta, juce::String& error,
                            bool tidyEnds = false)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr) { error = "That file isn't an audio format I can read."; return false; }
        if (reader->sampleRate < 1000.0 || reader->lengthInSamples < 16) { error = "That file is empty."; return false; }

        const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
        // read a little more than needed, so trimming the start still leaves maxSeconds
        const auto want = (juce::int64) ((maxSeconds + 1.0) * reader->sampleRate);
        const int n = (int) juce::jmin (reader->lengthInSamples, want);
        juce::AudioBuffer<float> buf (chans, n);
        reader->read (&buf, 0, n, 0, true, chans > 1);

        std::vector<float> mono ((size_t) n);
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < chans; ++c) s += buf.getSample (c, i);
            mono[(size_t) i] = s / (float) chans;
            peak = juce::jmax (peak, std::abs (mono[(size_t) i]));
        }
        if (peak < 1.0e-5f) { error = "That file is silent."; return false; }

        int start = 0, end = n;
        if (tidyEnds) end = sk::take::tidy (mono.data(), nullptr, n, peak, 0.0, reader->sampleRate, true, false);
        else while (start < n - 1 && std::abs (mono[(size_t) start]) < peak * 0.003f) ++start;
        start = juce::jmax (0, start - (int) (0.002 * reader->sampleRate));
        const int len = juce::jmin (end - start, (int) (maxSeconds * reader->sampleRate));
        audio.assign (mono.begin() + start, mono.begin() + start + len);
        // a short fade at the end in case it was cut
        const int fade = juce::jmin (len, (int) (0.005 * reader->sampleRate));
        for (int i = 0; i < fade; ++i) audio[(size_t) (len - 1 - i)] *= (float) i / (float) fade;

        meta = { (float) reader->sampleRate, 1.0f, (float) len, peak, 1.0f };
        return true;
    }

    // A tiny min/max picture of the loaded sound.
    inline std::vector<float> waveformPeaks (const std::vector<float>& audio, const std::vector<float>& meta, int bins)
    {
        std::vector<float> out ((size_t) bins, 0.0f);
        if (meta.size() < 5) return out;
        const int len = juce::jmin ((int) audio.size(), (int) meta[2]);
        if (len <= 0) return out;
        float pk = 1.0e-6f;
        for (int b = 0; b < bins; ++b)
        {
            const int a = (int) ((juce::int64) b * len / bins), e = juce::jmax (a + 1, (int) ((juce::int64) (b + 1) * len / bins));
            float m = 0.0f;
            for (int i = a; i < e && i < len; ++i) m = juce::jmax (m, std::abs (audio[(size_t) i]));
            out[(size_t) b] = m;
            pk = juce::jmax (pk, m);
        }
        for (auto& v : out) v /= pk;
        return out;
    }

    inline juce::File renderFolder (const juce::String& plugin)
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Renders").getChildFile (plugin);
    }

    inline bool writeWav (const juce::File& f, const std::vector<float>& L, const std::vector<float>& R, double sr)
    {
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        const float* chans[2] = { L.data(), R.data() };
        return w->writeFromFloatArrays (chans, 2, (int) L.size());
    }

    inline bool writeMono (const juce::File& f, const std::vector<float>& x, double sr)
    {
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

    // the saved sounds of a plugin into an offline engine's slots
    template <class Dsp>
    void loadSlots (Dsp& d, const std::vector<float>& memAudio, const std::vector<float>& memMeta, double sr)
    {
        // every slot (an engine with layers keeps them in slots 1 and up), laid out as the engine wants: slot s at s * cap
        bool any = false;
        if (memMeta.size() >= 5)
        {
            auto& a = d.memAudio();
            auto& m = d.memMeta();
            const int cap = d.memSlotCap();
            const double ratio = memMeta[0] > 1000.0f ? memMeta[0] / sr : 1.0;
            const int slots = juce::jmin ((int) memMeta[1], (int) (memMeta.size() - 2) / 3, d.memSlots());
            size_t off = 0;
            for (int s = 0; s < slots; ++s)
            {
                const int packed = juce::jmax (0, (int) memMeta[(size_t) (2 + s * 3)]);
                const int srcLen = juce::jmin (packed, (int) memAudio.size() - (int) off);
                if (srcLen > 0 && (int) a.size() >= (s + 1) * cap && (int) m.size() >= (s + 1) * 3)
                {
                    const int len = juce::jmin (cap, (int) (srcLen / ratio));
                    sk::resampleSinc (memAudio.data() + off, srcLen, ratio, a.data() + (size_t) s * (size_t) cap, len);
                    m[(size_t) (s * 3)] = (float) len; m[(size_t) (s * 3 + 1)] = memMeta[(size_t) (3 + s * 3)]; m[(size_t) (s * 3 + 2)] = memMeta[(size_t) (4 + s * 3)];
                    any = true;
                }
                off += (size_t) packed;
            }
        }
        if (any) d.memorySwapped();
    }

    //==========================================================================
    // Runs a private copy of an engine offline and collects one whole shot.
    // 'memAudio' / 'memMeta' are the packed memory (as readMemory gives it).
    template <class Dsp>
    bool renderOneShot (const std::vector<float>& params, unsigned int seed, double sr,
                        const std::vector<float>& memAudio, const std::vector<float>& memMeta,
                        int startCommand, double maxSeconds, const std::atomic<bool>& cancel,
                        std::vector<float>& L, std::vector<float>& R)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (seed);
        loadSlots (*d, memAudio, memMeta, sr);
        d->setOutput (sk::OutMode::stereo, 0.0);
        d->setParams (params.data());
        d->command (startCommand);

        const int lat = d->getLatencySamples();
        const int maxN = (int) (maxSeconds * sr);
        L.clear(); R.clear();
        L.reserve ((size_t) (sr * 6)); R.reserve ((size_t) (sr * 6));
        for (int i = 0; i < maxN; ++i)
        {
            if ((i & 1023) == 0)
            {
                if (cancel.load()) return false;
                d->setParams (params.data());
            }
            double o[8];
            d->process (0.0, 0.0, o);
            if (i >= lat) { L.push_back ((float) o[0]); R.push_back ((float) o[1]); }
            if (i > lat + 64 && d->finished()) break;
        }
        // trim the silent end, then a short fade
        size_t end = L.size();
        while (end > 1 && std::abs (L[end - 1]) < 1.0e-4f && std::abs (R[end - 1]) < 1.0e-4f) --end;
        end = juce::jmin (L.size(), end + (size_t) (0.02 * sr));
        L.resize (end); R.resize (end);
        const size_t fade = juce::jmin (end, (size_t) (0.01 * sr));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[end - 1 - i] *= g; R[end - 1 - i] *= g; }
        return ! L.empty();
    }

    // Opt-in: a set length of an engine that never ends, in the output the track has (stereo, binaural, 5.1 or 7.1),
    // not only stereo. The channels come back in WAV order (L R C LFE, then rears, then sides). The engine needs memoryReady().
    template <class Dsp>
    bool renderBed (const std::vector<float>& params, unsigned int seed, double sr,
                    const std::vector<float>& memAudio, const std::vector<float>& memMeta, sk::OutMode mode, double lfe,
                    double seconds, const std::atomic<bool>& cancel, std::vector<std::vector<float>>& out)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (seed);
        loadSlots (*d, memAudio, memMeta, sr);
        d->memoryReady();
        d->setOutput (mode, lfe);
        d->setParams (params.data());

        const int chans = mode == sk::OutMode::surround71 ? 8 : (mode == sk::OutMode::surround51 ? 6 : 2);
        const int from[8] = { 0, 1, 2, 3, chans == 8 ? 6 : 4, chans == 8 ? 7 : 5, 4, 5 };   // 7.1: the engine has sides first
        const int lat = d->getLatencySamples();
        const int n = (int) (seconds * sr);
        out.assign ((size_t) chans, std::vector<float> ((size_t) n, 0.0f));
        for (int i = 0; i < n + lat; ++i)
        {
            if ((i & 1023) == 0)
            {
                if (cancel.load()) return false;
                d->setParams (params.data());
            }
            double o[8] = {};
            d->process (0.0, 0.0, o);
            if (i >= lat) for (int c = 0; c < chans; ++c) out[(size_t) c][(size_t) (i - lat)] = (float) o[from[c]];
        }
        const int fade = juce::jmin (n, (int) (0.01 * sr));
        for (auto& c : out) for (int i = 0; i < fade; ++i) c[(size_t) (n - 1 - i)] *= (float) i / (float) fade;
        return n > 0;
    }

    // 2, 6 or 8 channels in WAV order, 24 bit, with the speaker layout written in the file
    inline bool writeSpeakerWav (const juce::File& f, const std::vector<std::vector<float>>& ch, double sr)
    {
        using CS = juce::AudioChannelSet;
        CS set = CS::stereo();
        if (ch.size() == 6) set = CS::create5point1();
        if (ch.size() == 8)
        {
            set = CS::create5point1();
            set.addChannel (CS::leftSurroundSide);
            set.addChannel (CS::rightSurroundSide);
        }
        if (ch.empty() || (size_t) set.size() != ch.size()) return false;
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, set, 24, {}, 0));
        if (w == nullptr) return false;
        os.release();   // the writer owns the stream now
        std::vector<const float*> p;
        for (auto& c : ch) p.push_back (c.data());
        return w->writeFromFloatArrays (p.data(), (int) p.size(), (int) ch[0].size());
    }

    //==========================================================================
    // Renders in the background whenever asked (the newest request wins).
    class Renderer : private juce::Thread
    {
    public:
        // runs on the render thread; fills 'out' with the file it wrote
        using Job = std::function<bool (juce::File& out, const std::atomic<bool>& cancel)>;

        Renderer() : juce::Thread ("Audio Summoner render") {}
        ~Renderer() override { stop(); }
        void stop() { cancel.store (true); signalThreadShouldExit(); notify(); stopThread (5000); }

        void request (Job j)
        {
            {
                const juce::ScopedLock sl (lock);
                pending = std::move (j);
                hasPending.store (true);
            }
            cancel.store (true);   // drop a render that is out of date
            if (! isThreadRunning()) startThread (juce::Thread::Priority::low);
            notify();
        }

        bool busy() const { return working.load() || hasPending.load(); }
        int doneCount() const { return done.load(); }
        juce::File latest() const { const juce::ScopedLock sl (lock); return lastFile; }

    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                Job j;
                {
                    const juce::ScopedLock sl (lock);
                    j = std::move (pending);
                    pending = nullptr;
                    hasPending.store (false);
                }
                if (! j) { wait (-1); continue; }
                cancel.store (false);
                working.store (true);
                juce::File f;
                const bool ok = j (f, cancel);
                working.store (false);
                if (ok)
                {
                    const juce::ScopedLock sl (lock);
                    lastFile = f;
                    done.fetch_add (1);
                }
            }
        }

        juce::CriticalSection lock;
        Job pending;
        juce::File lastFile;
        std::atomic<bool> hasPending { false }, working { false }, cancel { false };
        std::atomic<int> done { 0 };
    };

    // Keeps the render folder small: the newest 'keep' files stay.
    inline void pruneRenders (const juce::File& folder, int keep)
    {
        auto files = folder.findChildFiles (juce::File::findFiles, false, "*.wav");
        if (files.size() <= keep) return;
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (int i = keep; i < files.size(); ++i) files.getReference (i).deleteFile();
    }

    //==========================================================================
    // "Drag it to your DAW": a scroll you pick up and drop on a track.
    class DragChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<juce::File()> file;        // the newest render (may not exist yet)
        std::function<bool()> busy;
        std::function<void (const juce::File&)> onDragged;   // a render went to the DAW: keep it
        juce::String readyText = "DRAG TO DAW", busyText = "BINDING...";

        DragChip()
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            setTooltip ("Drag this onto a track in your DAW. Right-click to save a copy.");
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool isBusy = busy && busy();
            const bool ready = file && file().existsAsFile();
            g.setColour (skc::panel.withAlpha (0.95f));
            g.fillRoundedRectangle (b, 3.0f);
            g.setColour (dragging || isMouseOver() ? skc::alert : skc::brass);
            g.drawRoundedRectangle (b, 3.0f, 1.2f);

            // a rolled scroll
            const float sx = b.getX() + 8.0f, sy = b.getCentreY() - 8.0f;
            g.setColour (skc::spark.withAlpha (ready ? 0.9f : 0.4f));
            g.fillRoundedRectangle (sx + 3.0f, sy + 2.0f, 12.0f, 12.0f, 1.5f);
            g.setColour (skc::brass);
            g.fillRoundedRectangle (sx, sy, 3.5f, 16.0f, 1.5f);
            g.fillRoundedRectangle (sx + 14.5f, sy, 3.5f, 16.0f, 1.5f);
            g.setColour (skc::bg.withAlpha (0.6f));
            for (int i = 0; i < 3; ++i) g.fillRect (sx + 5.5f, sy + 5.0f + 2.5f * (float) i, 7.0f, 1.0f);

            g.setColour (ready ? skc::text : skc::dim);
            g.setFont (skc::sans (10.5f, true));
            const juce::String t = isBusy && ! ready ? busyText : readyText;
            g.drawFittedText (t, b.withTrimmedLeft (30.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            if (isBusy && ready)
            {
                const float a = (float) (juce::Time::getMillisecondCounter() % 1000) / 1000.0f;
                g.setColour (skc::brass.withAlpha (0.4f + 0.4f * std::sin (a * juce::MathConstants<float>::twoPi)));
                g.fillEllipse (b.getRight() - 10.0f, b.getCentreY() - 2.5f, 5.0f, 5.0f);
            }
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) showMenu();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! file) return;
            const auto f = file();
            if (! f.existsAsFile()) return;
            dragging = true;
            repaint();
            if (onDragged) onDragged (f);
            juce::DragAndDropContainer::performExternalDragDropOfFiles (juce::StringArray (f.getFullPathName()), false, this,
                [safe = juce::Component::SafePointer<DragChip> (this)]
                {
                    if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
                });
        }

        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }

    private:
        void showMenu()
        {
            juce::PopupMenu m;
            const bool ok = file && file().existsAsFile();
            m.addItem (1, "Save a copy as...", ok);
            m.addItem (2, "Show renders folder", ok);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                [safe = juce::Component::SafePointer<DragChip> (this)] (int r)
                {
                    if (safe == nullptr || r == 0 || ! safe->file) return;
                    const auto f = safe->file();
                    if (r == 2) { f.revealToUser(); return; }
                    safe->chooser = std::make_unique<juce::FileChooser> ("Save the render", juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
                                                                             .getChildFile (f.getFileName()), "*.wav");
                    safe->chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                        [f] (const juce::FileChooser& fc)
                        {
                            const auto dest = fc.getResult();
                            if (dest != juce::File()) f.copyFileTo (dest.withFileExtension ("wav"));
                        });
                    if (safe->onDragged) safe->onDragged (f);
                });
        }

        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    //==========================================================================
    // The memory a slot edit starts from: a load still waiting for the audio thread counts
    // (SkProcessor::readLatestMemory), so two edits before the next audio block both stay.
    namespace detail
    {
        template <class Proc>
        auto readLatest (Proc& proc, std::vector<float>& a, std::vector<float>& m, int) -> decltype (proc.readLatestMemory (a, m), void())
        { proc.readLatestMemory (a, m); }
        template <class Proc>
        void readLatest (Proc& proc, std::vector<float>& a, std::vector<float>& m, long) { proc.readMemory (a, m); }
    }

    // Replace one slot of an engine's memory, keeping the others (any number of
    // slots; audio is resampled to the memory's rate).
    template <class Proc>
    void setMemorySlot (Proc& proc, int slot, const std::vector<float>& audio, double audioRate, float peak)
    {
        std::vector<float> a, m;
        detail::readLatest (proc, a, m, 0);
        const double rate = m.size() >= 2 && m[0] > 1000.0f ? (double) m[0] : (proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0);
        if (m.size() < 2) m = { (float) rate, 0.0f };
        const int slots = std::max ({ (int) m[1], slot + 1, proc.numMemorySlots() });
        std::vector<std::vector<float>> parts ((size_t) slots);
        std::vector<std::array<float, 3>> metas ((size_t) slots, { 0.0f, 0.0f, 0.0f });
        size_t off = 0;
        for (int s = 0; s < (int) m[1] && (size_t) (2 + s * 3 + 2) < m.size(); ++s)
        {
            const int len = (int) m[(size_t) (2 + s * 3)];
            if (off + (size_t) len > a.size()) break;
            parts[(size_t) s].assign (a.begin() + (long) off, a.begin() + (long) off + len);
            metas[(size_t) s] = { (float) len, m[(size_t) (3 + s * 3)], m[(size_t) (4 + s * 3)] };
            off += (size_t) len;
        }
        // the new sound, at the memory's rate
        std::vector<float> rs;
        if (! audio.empty())
        {
            const double ratio = audioRate / rate;
            const int outLen = (int) (audio.size() / ratio);
            rs.resize ((size_t) std::max (0, outLen));
            sk::resampleSinc (audio.data(), (int) audio.size(), ratio, rs.data(), outLen);
        }
        parts[(size_t) slot] = rs;
        metas[(size_t) slot] = { (float) rs.size(), rs.empty() ? 0.0f : peak, rs.empty() ? 0.0f : 1.0f };
        std::vector<float> na, nm { (float) rate, (float) slots };
        for (int s = 0; s < slots; ++s)
        {
            nm.insert (nm.end(), metas[(size_t) s].begin(), metas[(size_t) s].end());
            na.insert (na.end(), parts[(size_t) s].begin(), parts[(size_t) s].end());
        }
        proc.loadMemory (std::move (na), std::move (nm));
    }


    // Several slots at once (an empty audio clears the slot): one copy of the memory instead of one per slot.
    // flag, tail (opt-in): the slot's third number and its further ones (Dsp::kMemTail), for the engine
    struct SlotLoad { int slot; std::vector<float> audio; double rate; float peak; float flag = 1.0f; std::vector<float> tail {}; };

    // (opt-in, SoundBank and FolderPicker) a plugin's own way of filling its tiles, for tiles that hold several files or take several slots.
    // The functions may run on a worker thread, so they only use what they hold by value.
    struct TileKit
    {
        // reads files into a tile: adds what goes in which slots to loads (the tile's own slot first) and the names of the files that went in;
        // have: what the tile holds already and keeps (null = it starts empty); left: the files there was no room for. False + error: nothing could be read
        std::function<bool (const juce::Array<juce::File>&, int slot, const SlotLoad* have, std::vector<SlotLoad>& loads, juce::StringArray& names, juce::Array<juce::File>& left, juce::String& error)> load;
        std::function<std::vector<int> (int slot)> parts;               // the further slots a tile's sound takes (cleared with it)
        std::function<int (int slot)> most;                             // how many files a tile can hold
        std::function<bool (SlotLoad&, int index)> remove;              // takes one file out of what a tile holds
        explicit operator bool() const { return load != nullptr; }
    };

    // (opt-in, SoundBank and FolderPicker) what a plugin takes from a file for the bank whose first slot is `bank`: its
    // separate sounds, best first, at least one. False + error: the file can't be read. Runs on a worker thread.
    struct Piece { std::vector<float> audio; double rate = 48000.0; float peak = 0.0f; };
    using Cutter = std::function<bool (const juce::File&, int bank, std::vector<Piece>& pieces, juce::String& error)>;

    template <class Proc>
    void setMemorySlots (Proc& proc, const std::vector<SlotLoad>& loads)
    {
        std::vector<float> a, m;
        detail::readLatest (proc, a, m, 0);
        const double rate = m.size() >= 2 && m[0] > 1000.0f ? (double) m[0] : (proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0);
        if (m.size() < 2) m = { (float) rate, 0.0f };
        int slots = std::max ((int) m[1], proc.numMemorySlots());
        for (auto& l : loads) slots = std::max (slots, l.slot + 1);
        std::vector<std::vector<float>> parts ((size_t) slots);
        std::vector<std::array<float, 3>> metas ((size_t) slots, { 0.0f, 0.0f, 0.0f });
        size_t off = 0;
        for (int s = 0; s < (int) m[1] && (size_t) (2 + s * 3 + 2) < m.size(); ++s)
        {
            const int len = (int) m[(size_t) (2 + s * 3)];
            if (off + (size_t) len > a.size()) break;
            parts[(size_t) s].assign (a.begin() + (long) off, a.begin() + (long) off + len);
            metas[(size_t) s] = { (float) len, m[(size_t) (3 + s * 3)], m[(size_t) (4 + s * 3)] };
            off += (size_t) len;
        }
        for (auto& l : loads)
        {
            std::vector<float> rs;
            if (! l.audio.empty())
            {
                const double ratio = l.rate / rate;
                const int outLen = (int) (l.audio.size() / ratio);
                rs.resize ((size_t) std::max (0, outLen));
                sk::resampleSinc (l.audio.data(), (int) l.audio.size(), ratio, rs.data(), outLen);
            }
            parts[(size_t) l.slot] = rs;
            metas[(size_t) l.slot] = { (float) rs.size(), rs.empty() ? 0.0f : l.peak, rs.empty() ? 0.0f : l.flag };
        }
        // the slots' further numbers (Dsp::kMemTail), if the engine has them
        const int had = (int) m[1]; const size_t base = 2 + (size_t) had * 3;
        int each = had > 0 && m.size() > base ? (int) ((m.size() - base) / (size_t) had) : 0;
        for (auto& l : loads) each = std::max (each, (int) l.tail.size());
        std::vector<float> tails ((size_t) (slots * each), 0.0f);
        if (each > 0)
        {
            if (m.size() >= base + (size_t) (had * each)) std::copy (m.begin() + (long) base, m.begin() + (long) base + had * each, tails.begin());
            for (auto& l : loads)
                for (int i = 0; i < each; ++i) tails[(size_t) (l.slot * each + i)] = i < (int) l.tail.size() && ! l.audio.empty() ? l.tail[(size_t) i] : 0.0f;
        }
        std::vector<float> na, nm { (float) rate, (float) slots };
        for (int s = 0; s < slots; ++s)
        {
            nm.insert (nm.end(), metas[(size_t) s].begin(), metas[(size_t) s].end());
            na.insert (na.end(), parts[(size_t) s].begin(), parts[(size_t) s].end());
        }
        nm.insert (nm.end(), tails.begin(), tails.end());
        proc.loadMemory (std::move (na), std::move (nm));
    }

    // What one slot holds now, as it could be loaded again (false: nothing).
    template <class Proc>
    bool readSlotLoad (Proc& proc, int slot, SlotLoad& out)
    {
        std::vector<float> a, m;
        detail::readLatest (proc, a, m, 0);
        if (m.size() < 2 || slot >= (int) m[1]) return false;
        const int slots = (int) m[1]; size_t off = 0;
        for (int s = 0; s < slot; ++s) off += (size_t) m[(size_t) (2 + s * 3)];
        const size_t at = (size_t) (2 + slot * 3), len = (size_t) m[at], base = 2 + (size_t) slots * 3, each = (m.size() - base) / (size_t) slots;
        if (len == 0 || off + len > a.size()) return false;
        out = { slot, { a.begin() + (long) off, a.begin() + (long) (off + len) }, (double) m[0], m[at + 1], m[at + 2] };
        out.tail.assign (m.begin() + (long) (base + (size_t) slot * each), m.begin() + (long) (base + ((size_t) slot + 1) * each));
        return true;
    }

    // Load a file into one memory slot (false + error if it can't be read).
    template <class Proc>
    bool loadFileToSlot (Proc& proc, const juce::File& f, int slot, double maxSeconds, juce::String& error, bool tidyEnds = false)
    {
        std::vector<float> fa, fm;
        if (! loadPacked (f, maxSeconds, fa, fm, error, tidyEnds)) return false;
        setMemorySlot (proc, slot, fa, fm.size() >= 4 ? (double) fm[0] : 48000.0, fm.size() >= 4 ? fm[3] : 1.0f);
        return true;
    }

    //==========================================================================
    // Everything a one-shot plugin's map needs around "your sound": loading a
    // file (drop or browse), forgetting it, a thumbnail, and an always-fresh
    // render to drag out. Call poll() from the map's timer.
    template <class Proc, class Dsp>
    class OneShot
    {
    public:
        // tweak: adjusts the parameters for the render (e.g. no dry input)
        OneShot (Proc& p, juce::String plugin, int playCommand, double maxSoundSeconds, std::function<void (std::vector<float>&)> tweak)
            : proc (p), pluginName (std::move (plugin)), playCmd (playCommand), maxSeconds (maxSoundSeconds), tweakParams (std::move (tweak))
        {
            chip.file = [this] { return renderer.latest(); };
            chip.busy = [this] { return renderer.busy() || dirty; };
            chip.onDragged = [this] (const juce::File& f) { const juce::ScopedLock sl (session->lock); session->kept.addIfNotAlreadyThere (f.getFullPathName()); };
            refreshWave();
        }

        // The window is closing: every render this session made that never went
        // to the DAW is deleted, so they don't pile up on the disk.
        ~OneShot()
        {
            renderer.stop();
            const juce::ScopedLock sl (session->lock);
            for (auto& path : session->written)
                if (! session->kept.contains (path)) juce::File (path).deleteFile();
        }

        // ---- the extra sound slots (slot 0 is "your sound", the others are layers) ----
        bool loadSlot (const juce::File& f, int slot, juce::String& error)
        {
            std::vector<float> fa, fm;
            if (! loadPacked (f, maxSeconds, fa, fm, error)) return false;
            setSlot (slot, fa, fm.size() >= 4 ? (double) fm[0] : 48000.0, fm.size() >= 4 ? fm[3] : 1.0f);
            proc.state->state.setProperty ("soundName" + juce::String (slot), f.getFileNameWithoutExtension(), nullptr);
            dirty = true;
            return true;
        }

        void forgetSlot (int slot)
        {
            setSlot (slot, {}, 48000.0, 0.0f);
            proc.state->state.setProperty ("soundName" + juce::String (slot), "", nullptr);
            dirty = true;
        }

        juce::String slotName (int slot) const { return proc.state->state.getProperty ("soundName" + juce::String (slot), "").toString(); }

        void browseSlot (int slot, std::function<void (const juce::String& error)> done)
        {
            chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this, slot, done] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (f == juce::File()) return;
                    juce::String err;
                    loadSlot (f, slot, err);
                    if (done) done (err);
                });
        }

        bool load (const juce::File& f, juce::String& error)
        {
            std::vector<float> a, m;
            if (! loadPacked (f, maxSeconds, a, m, error)) return false;
            if (proc.numMemorySlots() > 1) { setSlot (0, a, m[0], m[3]); proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr); refreshWave(); dirty = true; return true; }
            proc.loadMemory (std::move (a), std::move (m));
            proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
            refreshWave();
            dirty = true;
            return true;
        }

        void forget()
        {
            if (proc.numMemorySlots() > 1) { setSlot (0, {}, 48000.0, 0.0f); proc.state->state.setProperty ("soundName", "", nullptr); refreshWave(); dirty = true; return; }
            proc.loadMemory ({}, { (float) proc.engineSampleRate(), 1.0f, 0.0f, 0.0f, 0.0f });
            proc.state->state.setProperty ("soundName", "", nullptr);
            refreshWave();
            dirty = true;
        }

        void browse (std::function<void (const juce::String& error)> done)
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

        // Your sound (slot 0) as a mono WAV, where the person says: a recorded one lives only in the session otherwise.
        void saveSound (std::function<void (const juce::String& error)> done)
        {
            std::vector<float> a, m;
            detail::readLatest (proc, a, m, 0);
            if (m.size() < 5 || m[2] < 1.0f || (size_t) m[2] > a.size()) { if (done) done ("There is no sound to save yet."); return; }
            a.resize ((size_t) m[2]);
            const auto name = juce::File::createLegalFileName (soundName().isNotEmpty() ? soundName() : juce::String ("Your sound")) + ".wav";
            chooser = std::make_unique<juce::FileChooser> ("Save your sound", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name), "*.wav");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                [a = std::move (a), rate = (double) m[0], done] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (f == juce::File()) return;
                    const bool ok = writeMono (f.withFileExtension ("wav"), a, rate);
                    if (done) done (ok ? juce::String() : juce::String ("That file could not be written."));
                });
        }

        // Something the render depends on that is not a parameter changed (the host tempo, the output layout): render again.
        void touch() { dirty = true; quiet = 0; }

        bool hasSound() const { return hasOwn; }
        juce::String soundName() const
        {
            const auto n = proc.state->state.getProperty ("soundName", "").toString();
            return hasOwn ? (n.isNotEmpty() ? n : juce::String ("Your sound")) : juce::String();
        }
        double soundSeconds() const { return seconds; }
        const std::vector<float>& wave() const { return peaks; }
        // for a drag handle other than `chip` (a Rite's DragSet): the latest render, whether it is still being made, and "it went to the DAW"
        juce::File latestRender() const { return renderer.latest(); }
        bool renderBusy() const { return renderer.busy() || dirty; }
        void keepRender (const juce::File& f) { const juce::ScopedLock sl (session->lock); session->kept.addIfNotAlreadyThere (f.getFullPathName()); }

        // The engine recorded a new sound from the input (ARM INPUT): name it.
        // captures: the engine's capture counter (the first value seen is only noted).
        void pollCaptures (int captures)
        {
            if (lastCaptures >= 0 && captures != lastCaptures)
            {
                proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
                refreshWave();
                dirty = true;
            }
            lastCaptures = captures;
        }

        // memVersion: the engine's counter (changes when it captures or swaps memory)
        void poll (int memVersion)
        {
            if (memVersion != lastMem) { lastMem = memVersion; refreshWave(); dirty = true; }
            const auto h = hash();
            if (h != lastHash) { lastHash = h; dirty = true; quiet = 0; }
            else ++quiet;
            if (dirty && quiet > 10)   // a third of a second after the last change
            {
                dirty = false;
                requestRender();
            }
            chip.repaint();
        }

        DragChip chip;
        Renderer renderer;
        // opt-in: the render's name when it is not an untouched preset (null = "Custom"), and a sound just loaded counts before the audio thread has it
        std::function<juce::String()> labelFn;
        bool latestMemory = false;

    private:
        void readMem (std::vector<float>& a, std::vector<float>& m) { if (latestMemory) detail::readLatest (proc, a, m, 0); else proc.readMemory (a, m); }
        int lastCaptures = -1;
        struct Session { juce::CriticalSection lock; juce::StringArray written, kept; };

        void setSlot (int slot, const std::vector<float>& audio, double audioRate, float peak) { setMemorySlot (proc, slot, audio, audioRate, peak); }

        void refreshWave()
        {
            std::vector<float> a, m;
            readMem (a, m);
            hasOwn = m.size() >= 5 && m[2] > 0.0f;
            seconds = hasOwn && m[0] > 0.0f ? m[2] / m[0] : 0.0;
            peaks = hasOwn ? waveformPeaks (a, m, 96) : std::vector<float>();
        }

        juce::uint64 hash() const
        {
            juce::uint64 h = 1469598103934665603ull;
            auto mixIn = [&h] (const void* data, size_t n)
            {
                auto* b = static_cast<const unsigned char*> (data);
                for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
            };
            for (int i = 0; i < proc.numParams(); ++i) { const float v = proc.getParam (i); mixIn (&v, sizeof v); }
            const unsigned int sd = proc.currentSeed();
            mixIn (&sd, sizeof sd);
            const double r = proc.engineSampleRate();
            mixIn (&r, sizeof r);
            return h;
        }

        void requestRender()
        {
            std::vector<float> params ((size_t) proc.numParams());
            for (int i = 0; i < proc.numParams(); ++i) params[(size_t) i] = proc.getParam (i);
            if (tweakParams) tweakParams (params);
            std::vector<float> a, m;
            readMem (a, m);
            const unsigned int sd = proc.currentSeed();
            const double rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
            const int pi = proc.getPresetIndex();
            juce::String label = juce::isPositiveAndBelow (pi, proc.numPresets()) && ! proc.presetIsEdited() ? proc.presetName (pi) : (labelFn ? labelFn() : juce::String ("Custom"));
            if (hasOwn) label = soundName() + " - " + label;
            const auto folder = renderFolder (pluginName);
            const auto name = juce::File::createLegalFileName (pluginName + " - " + label + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S")
                                                               + "-" + juce::String (++renderCount));
            const int cmd = playCmd;
            auto sess = session;
            renderer.request ([params, a, m, sd, rate, folder, name, cmd, sess] (juce::File& out, const std::atomic<bool>& cancel)
            {
                std::vector<float> L, R;
                if (! renderOneShot<Dsp> (params, sd, rate, a, m, cmd, 60.0, cancel, L, R)) return false;
                out = folder.getChildFile (name + ".wav");
                if (! writeWav (out, L, R, rate)) return false;
                const juce::ScopedLock sl (sess->lock);
                sess->written.add (out.getFullPathName());
                // while open, keep only the newest few renders that never went to the DAW
                while (sess->written.size() > 4)
                {
                    const auto old = sess->written[0];
                    if (! sess->kept.contains (old)) juce::File (old).deleteFile();
                    sess->written.remove (0);
                }
                return true;
            });
        }

        Proc& proc;
        juce::String pluginName;
        int playCmd;
        double maxSeconds;
        std::function<void (std::vector<float>&)> tweakParams;
        std::unique_ptr<juce::FileChooser> chooser;
        std::vector<float> peaks;
        bool hasOwn = false, dirty = true;
        double seconds = 0.0;
        int lastMem = -1, quiet = 0, renderCount = 0;
        juce::uint64 lastHash = 0;
        std::shared_ptr<Session> session = std::make_shared<Session>();
    };

    //==========================================================================
    // The sound card: the loaded sound's picture and name, or a hint.
    inline void drawSoundCard (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<float>& wave, const juce::String& name,
                               double seconds, bool hasSound, bool hover, bool dropping, const juce::String& builtInName)
    {
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (dropping ? skc::alert : (hover ? skc::brass : skc::border));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, dropping ? 2.0f : 1.0f);

        auto wr = r.reduced (8.0f, 6.0f).withTrimmedBottom (14.0f);
        const float mid = wr.getCentreY();
        if (hasSound && ! wave.empty())
        {
            const float bw = wr.getWidth() / (float) wave.size();
            g.setColour (skc::brass.withAlpha (0.8f));
            for (size_t i = 0; i < wave.size(); ++i)
            {
                const float h = juce::jmax (1.0f, wave[i] * wr.getHeight() * 0.5f);
                g.fillRect (wr.getX() + (float) i * bw, mid - h, juce::jmax (1.0f, bw - 0.6f), h * 2.0f);
            }
        }
        else
        {
            // the built-in sound: a little drawn spark
            juce::Path p;
            p.startNewSubPath (wr.getX(), mid);
            for (float x = 0.0f; x < wr.getWidth(); x += 2.0f)
            {
                const float u = x / wr.getWidth();
                p.lineTo (wr.getX() + x, mid + std::sin (x * 0.45f) * wr.getHeight() * 0.45f * std::exp (-u * 4.0f));
            }
            g.setColour (skc::dim.withAlpha (0.6f));
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }
        g.setFont (skc::sans (9.5f, true));
        g.setColour (hasSound ? skc::text : skc::dim);
        const juce::String label = dropping ? juce::String ("DROP TO BIND THIS SOUND")
                                 : (hasSound ? name + "  (" + juce::String (seconds, 2) + " s)" : builtInName + "  -  drop a sound or click");
        g.drawFittedText (label, r.reduced (8.0f, 3.0f).withTrimmedTop (r.getHeight() - 18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
}
