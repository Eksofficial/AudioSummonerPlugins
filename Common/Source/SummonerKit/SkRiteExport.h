#pragma once

// Opt-in helper for Rites that make sound by themselves (no sound of their own
// to load) and let you drag the result out: Quarrel, Plate. Nothing here changes
// an existing plugin.
//
//   ExportSet<Proc>   renders a set of variations in the background whenever a
//                     setting or the seed changes (0.4 s after the last change),
//                     keeps the newest few sets for the chip to drag out, and on
//                     close deletes every render you did not drag out.
//
// The job runs on the render thread with a snapshot of the parameters. It is
// plain C++ on the plugin's side (see QuarrelRender.h): it fills one pair of
// L / R vectors and a label per variation. The seed of variation k is
// variationSeed (seed, k), so any variation can be made again by typing its seed.

#include "SkRender.h"
#include "SkRite.h"
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace sk::rite
{
    inline int variationSeed (int seed, int k) { return (seed - 1 + k) % 9999 + 1; }

    template <class Proc>
    class ExportSet
    {
    public:
        struct Snapshot { std::vector<float> params; double rate = 48000.0; };
        struct Out { std::vector<std::vector<float>> L, R; std::vector<juce::String> labels; double rate = 48000.0; };
        using Job = std::function<bool (const Snapshot&, const std::atomic<bool>&, Out&)>;

        ExportSet (Proc& p, juce::String pluginName, Job j) : proc (p), plugin (std::move (pluginName)), job (std::move (j)) {}
        ~ExportSet()
        {
            renderer.stop();
            const juce::ScopedLock sl (session->lock);
            for (auto& path : session->written)
                if (! session->kept.contains (path)) juce::File (path).deleteFile();
        }

        // From the editor's timer (10 Hz).
        void poll()
        {
            const auto h = hash();
            if (h != lastHash) { lastHash = h; dirty = true; quiet = 0; }
            else ++quiet;
            if (dirty && quiet > 4) { dirty = false; request(); }
        }

        void renderNow() { dirty = true; quiet = 99; }
        std::vector<juce::File> files() const { const juce::ScopedLock sl (session->lock); return session->latest; }
        void keep (const std::vector<juce::File>& f) { const juce::ScopedLock sl (session->lock); for (auto& x : f) session->kept.addIfNotAlreadyThere (x.getFullPathName()); }
        bool busy() const { return renderer.busy() || dirty; }

    private:
        juce::uint64 hash() const
        {
            juce::uint64 h = 1469598103934665603ull;
            auto mixIn = [&h] (const void* data, size_t n)
            {
                auto* b = static_cast<const unsigned char*> (data);
                for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
            };
            for (int i = 0; i < proc.numParams(); ++i) { const float v = proc.getParam (i); mixIn (&v, sizeof v); }
            const double r = proc.engineSampleRate();
            mixIn (&r, sizeof r);
            return h;
        }

        void request()
        {
            auto snap = std::make_shared<Snapshot>();
            snap->params.resize ((size_t) proc.numParams());
            for (int i = 0; i < proc.numParams(); ++i) snap->params[(size_t) i] = proc.getParam (i);
            snap->rate = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
            const auto folder = sk::render::renderFolder (plugin);
            const auto base = juce::File::createLegalFileName (plugin + " - " + juce::Time::getCurrentTime().formatted ("%H%M%S") + "-" + juce::String (++renderCount));
            auto sess = session;
            auto j = job;
            renderer.request ([snap, j, folder, base, sess] (juce::File& out, const std::atomic<bool>& cancel)
            {
                Out o;
                o.rate = snap->rate;
                if (! j (*snap, cancel, o) || o.L.empty()) return false;
                std::vector<juce::File> files;
                auto fail = [&files] { for (auto& f : files) f.deleteFile(); return false; };
                for (size_t k = 0; k < o.L.size(); ++k)
                {
                    const auto label = k < o.labels.size() ? o.labels[k] : juce::String ((int) k + 1);
                    files.push_back (folder.getChildFile (base + " - " + juce::File::createLegalFileName (label) + ".wav"));
                    const auto& R = k < o.R.size() && ! o.R[k].empty() ? o.R[k] : o.L[k];
                    if (! sk::render::writeWav (files.back(), o.L[k], R, o.rate)) return fail();
                }
                if (cancel.load()) return fail();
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
        bool dirty = true;
        int quiet = 0, renderCount = 0;
        juce::uint64 lastHash = 0;
        std::shared_ptr<Session> session = std::make_shared<Session>();
    };
}
