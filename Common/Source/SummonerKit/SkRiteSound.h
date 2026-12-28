#pragma once

// Opt-in helpers for Rites that keep a sound of their own and render files from
// it (Grindstone, Tongues, Ouroboros, Farcall). Nothing here changes an
// existing plugin.
//
//   SoundBox<Proc>  "your sound": load a file (drop or browse), forget it,
//                   a thumbnail, and a version that changes when the sound does
//   TakeSet<Proc>   renders a set of files in the background whenever the sound,
//                   a setting or the seed changes, and keeps them for the chip
//                   to drag out (only the newest few are kept while the window
//                   is open; on close, every render you did not drag out is
//                   deleted)

#include "SkRender.h"
#include "SkRite.h"
#include "SkLink.h"
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace sk::rite
{
    //==========================================================================
    template <class Proc>
    class SoundBox
    {
    public:
        SoundBox (Proc& p, double maxSecs) : proc (p), maxSeconds (maxSecs) { refresh(); }

        void refresh()
        {
            std::vector<float> a, m;
            proc.readMemory (a, m);
            has = m.size() >= 5 && m[2] > 0.0f;
            secs = has && m[0] > 0.0f ? (double) m[2] / (double) m[0] : 0.0;
            peaks = has ? sk::render::waveformPeaks (a, m, 128) : std::vector<float>();
            ++version;
        }

        // From the editor's timer: true when the sound changed (a capture, a load, a session restore).
        bool poll (int engineMemVersion)
        {
            if (engineMemVersion == lastEngine) return false;
            lastEngine = engineMemVersion;
            refresh();
            return true;
        }

        void captured()
        {
            proc.state->state.setProperty ("soundName", "Recorded from input", nullptr);
            refresh();
        }

        bool load (const juce::File& f, juce::String& error)
        {
            if (! sk::render::loadFileToSlot (proc, f, 0, maxSeconds, error)) return false;
            proc.state->state.setProperty ("soundName", f.getFileNameWithoutExtension(), nullptr);
            refresh();
            return true;
        }

        void forget()
        {
            proc.loadMemory ({}, { (float) proc.engineSampleRate(), 1.0f, 0.0f, 0.0f, 0.0f });
            proc.state->state.setProperty ("soundName", "", nullptr);
            refresh();
        }

        void browse (std::function<void (const juce::String&)> done)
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

        bool hasSound() const { return has; }
        double seconds() const { return secs; }
        const std::vector<float>& wave() const { return peaks; }
        int changes() const { return version; }
        juce::String soundName() const
        {
            const auto n = proc.state->state.getProperty ("soundName", "").toString();
            return has ? (n.isNotEmpty() ? n : juce::String ("Your sound")) : juce::String();
        }

    private:
        Proc& proc;
        double maxSeconds;
        std::vector<float> peaks;
        bool has = false;
        double secs = 0.0;
        int lastEngine = -1, version = 0;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    //==========================================================================
    template <class Proc>
    class TakeSet
    {
    public:
        struct Snapshot { std::vector<float> params, audio, meta; unsigned int seed = 1; double rate = 48000.0; };
        struct Out { std::vector<std::vector<float>> L, R; std::vector<juce::String> labels; double rate = 48000.0; };
        // runs on the render thread; fill 'out' (mono takes: R may equal L)
        using Job = std::function<bool (const Snapshot&, const std::atomic<bool>&, Out&)>;

        TakeSet (Proc& p, juce::String pluginName, Job j) : proc (p), plugin (std::move (pluginName)), job (std::move (j)) {}
        ~TakeSet()
        {
            renderer.stop();
            const juce::ScopedLock sl (session->lock);
            for (auto& path : session->written)
                if (! session->kept.contains (path)) juce::File (path).deleteFile();
        }

        // Opt-in: the takes render with the values Summoner Link has moved the parameters to (at the moment they render),
        // not the host's. Off by default: the takes follow the knobs, as before.
        void useLinkValues (bool on) { linkValues = on; }
        // Opt-in: a run of parameters the takes do not depend on (Horizon's live ones): moving them renders nothing.
        void ignoreParams (int first, int last) { skipFirst = first; skipLast = last; }

        // From the editor's timer. soundChanged: the sound just changed.
        void poll (bool soundChanged, bool hasSound)
        {
            if (soundChanged) dirty = true;
            const auto h = hash();
            if (h != lastHash) { lastHash = h; dirty = true; quiet = 0; }
            else ++quiet;
            if (dirty && quiet > 4)
            {
                dirty = false;
                if (hasSound) request();
                else { const juce::ScopedLock sl (session->lock); session->latest.clear(); }
            }
        }

        void renderNow() { dirty = true; quiet = 99; }
        std::vector<juce::File> files() const { const juce::ScopedLock sl (session->lock); return session->latest; }
        void keep (const std::vector<juce::File>& f) { const juce::ScopedLock sl (session->lock); for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName()); }
        bool busy() const { return renderer.busy() || dirty; }
        int doneCount() const { return renderer.doneCount(); }
        int takeCount() const { const juce::ScopedLock sl (session->lock); return (int) session->latest.size(); }

    private:
        int skipFirst = -1, skipLast = -2;
        juce::uint64 hash() const
        {
            juce::uint64 h = 1469598103934665603ull;
            auto mixIn = [&h] (const void* data, size_t n)
            {
                auto* b = static_cast<const unsigned char*> (data);
                for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
            };
            for (int i = 0; i < proc.numParams(); ++i) { if (i >= skipFirst && i <= skipLast) continue; const float v = proc.getParam (i); mixIn (&v, sizeof v); }
            const unsigned int sd = proc.currentSeed();
            mixIn (&sd, sizeof sd);
            const double r = proc.engineSampleRate();
            mixIn (&r, sizeof r);
            return h;
        }

        void request()
        {
            auto snap = std::make_shared<Snapshot>();
            proc.readMemory (snap->audio, snap->meta);
            if (! (snap->meta.size() >= 5 && snap->meta[2] > 0.0f)) return;
            snap->params.resize ((size_t) proc.numParams());
            for (int i = 0; i < proc.numParams(); ++i)
            {
                float v = proc.getParam (i);
                if (linkValues && proc.linkOn())   // (opt-in: the takes render with Summoner Link's moves as they are now, as you hear it)
                    if (const float o = proc.linkOffset (i); o != 0.0f)
                    {
                        const auto d = sk::link::descOf (proc.info (i)); const double k = sk::link::skewOf (d);
                        v = (float) sk::link::from01 (d, k, sk::link::to01 (d, k, v) + o);
                    }
                snap->params[(size_t) i] = v;
            }
            snap->seed = proc.currentSeed();
            snap->rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
            const auto folder = sk::render::renderFolder (plugin);
            const auto nm = proc.state->state.getProperty ("soundName", "").toString();
            const auto base = juce::File::createLegalFileName (plugin + " - " + (nm.isNotEmpty() ? nm : juce::String ("Your sound")) + " - "
                                                               + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
            auto sess = session;
            auto j = job;
            renderer.request ([snap, j, folder, base, sess] (juce::File& out, const std::atomic<bool>& cancel)
            {
                Out o;
                o.rate = snap->rate;
                if (! j (*snap, cancel, o) || o.L.empty()) return false;
                std::vector<juce::File> files;
                for (size_t k = 0; k < o.L.size(); ++k)
                {
                    const auto label = k < o.labels.size() ? o.labels[k] : juce::String ((int) k + 1);
                    files.push_back (folder.getChildFile (base + " - " + juce::File::createLegalFileName (label) + ".wav"));
                    const auto& R = k < o.R.size() && ! o.R[k].empty() ? o.R[k] : o.L[k];
                    if (! sk::render::writeWav (files.back(), o.L[k], R, o.rate)) return false;
                }
                out = files[0];
                const juce::ScopedLock sl (sess->lock);
                for (auto& f : files) sess->written.add (f.getFullPathName());
                sess->latest = files;
                const int keepN = (int) files.size() * 3;
                while (sess->written.size() > keepN)
                {
                    const auto old = sess->written[0];
                    if (! sess->kept.contains (old)) juce::File (old).deleteFile();
                    sess->written.remove (0);
                }
                return true;
            });
        }

        struct Session { juce::CriticalSection lock; juce::StringArray written, kept; std::vector<juce::File> latest; };
        Proc& proc;
        juce::String plugin;
        Job job;
        sk::render::Renderer renderer;
        bool dirty = true, linkValues = false;
        int quiet = 0, renderCount = 0;
        juce::uint64 lastHash = 0;
        std::shared_ptr<Session> session = std::make_shared<Session>();
    };

    // Files dropped on a Stage: call from the stage's FileDragAndDropTarget methods.
    inline bool wantsAudio (const juce::StringArray& files)
    {
        for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
        return false;
    }
}
