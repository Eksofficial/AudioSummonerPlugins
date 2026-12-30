#pragma once

// SkFolderUI.h (opt-in, JUCE): "point the banks at a folder". A small bar for the sounds page with FOLDER...
// (or drop a folder on it) and RESHUFFLE, and a line of status. It reads every audio file under the folder
// on a background thread, analyses the first seconds of each (SkFolder.h), lets the plugin's Targets (its
// banks and what each looks for) choose, and loads the picks into the engine's memory slots, the same
// slots a dropped file goes to.
//
// - A sound you loaded by hand is never replaced (a slot with a name that did not come from a folder);
//   sounds from an earlier folder pick are replaced or cleared by the next one.
// - RESHUFFLE picks other files that fit nearly as well (seed 1, 2, 3 ...); the same seed gives the same picks.
// - UCS file names (CRWDWalla_Busy Tavern_..., DSGNStngr_...) are read first: the CatID decides the bank. Other names are
//   judged by their words and by how the sound behaves. Folder names below the one you choose are read as well.
// - The sounds are copied into the session, so a project does not need the folder afterwards.
// - The folder path is saved in the state tree ("sampleFolder") so RESHUFFLE works after a reload.
// Include after SkUI.h and SkRender.h. Siegecraft, Legion.

#include "SkFolder.h"
#include "SkRender.h"
#include "SkBank.h"
#include <set>
#include <string>

namespace sk::ui
{
    template <class Proc>
    class FolderPicker : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        // numSlots: how many slots the engine has; maxSoundSeconds: the length of a slot
        FolderPicker (Proc& p, std::vector<sk::folder::Target> t, int numSlots, double maxSoundSeconds)
            : proc (p), targets (std::move (t)), slots (numSlots), maxSeconds (maxSoundSeconds),
              folderBtn ("FOLDER..."), shuffleBtn ("RESHUFFLE")
        {
            addAndMakeVisible (folderBtn);
            addAndMakeVisible (shuffleBtn);
            folderBtn.setTooltip ("Choose a folder of sounds: every bank takes what fits it. Names in the UCS style (CRWDWalla_..., DSGNStngr_...) are read first; other names, the folder names and how the sound behaves (a sharp hit, a held tone, a steady bed) come after. Sounds you loaded by hand stay. You can also drop a folder here.");
            shuffleBtn.setTooltip ("Pick other files from the same folder that fit about as well. The same click count gives the same picks.");
            folderBtn.onClick = [this] { choose(); };
            shuffleBtn.onClick = [this] { reshuffle(); };
            const auto saved = savedFolder();
            if (saved.isNotEmpty()) status = "Folder: " + saved;
            else status = "Point the banks at a folder of sounds.";
            shuffleBtn.setEnabled (saved.isNotEmpty());
        }

        ~FolderPicker() override { stopTimer(); worker.reset(); }

        std::function<void()> onChanged;   // after sounds were loaded (repaint the bank)
        sk::render::TileKit tiles;     // opt-in: tiles that hold several files, or take several slots (SkRender.h)
        int filesPerTile = 1;          // opt-in, with tiles: how many files the folder pick puts in a tile at most
        std::function<std::vector<sk::folder::Target>()> targetsFn;   // opt-in: the targets as they are when you click (Biome: each layer's category is a setting)
        sk::render::Cutter cutter;     // opt-in, without tiles: a picked file may hold several sounds; further ones fill its bank's empty tiles
        std::function<std::pair<int, int> (const float*, int, double)> takeFn;   // opt-in: the best sound of a file that holds several (samples from, to; 0, 0 = one sound), so the search judges that

        void resized() override
        {
            auto r = getLocalBounds();
            folderBtn.setBounds (r.removeFromLeft (92).reduced (0, 1));
            r.removeFromLeft (4);
            shuffleBtn.setBounds (r.removeFromLeft (92).reduced (0, 1));
            r.removeFromLeft (8);
            textArea = r;
        }

        void paint (juce::Graphics& g) override
        {
            g.setColour (dropHover ? skc::brass : skc::dim);
            g.setFont (skc::sans (9.5f));
            g.drawFittedText (status, textArea, juce::Justification::centredLeft, 2, 0.8f);
        }

        // ---- a folder dropped on the bar
        bool isInterestedInFileDrag (const juce::StringArray& files) override
        {
            for (auto& f : files) if (juce::File (f).isDirectory()) return true;
            return false;
        }
        void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }
        void filesDropped (const juce::StringArray& files, int, int) override
        {
            dropHover = false;
            for (auto& f : files) if (juce::File (f).isDirectory()) { startScan (juce::File (f)); return; }
        }

    private:
        struct Cache { std::vector<sk::folder::Candidate> cands; juce::String root; };
        struct Loaded { int slot; std::vector<float> audio; double rate; float peak; juce::String name; };

        class Worker : public juce::Thread
        {
        public:
            explicit Worker (std::function<void (Worker&)> j) : juce::Thread ("Folder scan"), job (std::move (j)) {}
            ~Worker() override { stopThread (8000); }
            void run() override { job (*this); }
        private:
            std::function<void (Worker&)> job;
        };

        static constexpr int kMaxFiles = 1500;

        juce::String savedFolder() const { return proc.state->state.getProperty ("sampleFolder", "").toString(); }

        void choose()
        {
            const auto saved = savedFolder();
            chooser = std::make_unique<juce::FileChooser> ("Choose a folder of sounds", saved.isNotEmpty() ? juce::File (saved) : juce::File());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [safe = juce::Component::SafePointer<FolderPicker> (this)] (const juce::FileChooser& fc)
                {
                    if (safe == nullptr) return;
                    const auto d = fc.getResult();
                    if (d.isDirectory()) safe->startScan (d);
                });
        }

        void reshuffle()
        {
            if (busy) return;
            const juce::File dir (savedFolder());
            if (! dir.isDirectory()) { status = "That folder is not there any more. Choose it again."; repaint(); return; }
            if (cache != nullptr && cache->root == savedFolder()) launchPick (cache, ++seed);
            else { seed = 1; startScan (dir, 1); }
        }

        // which slots may be filled, and which hold an earlier folder pick (message thread)
        void readSlots (std::vector<bool>& freeSlot, std::vector<bool>& fromFolder) const
        {
            freeSlot.assign ((size_t) slots, true);
            fromFolder.assign ((size_t) slots, false);
            for (int s = 0; s < slots; ++s)
            {
                const auto nm = proc.state->state.getProperty ("bankName" + juce::String (s), "").toString();
                const bool folder = proc.state->state.getProperty ("bankFolder" + juce::String (s), "").toString() == "1";
                fromFolder[(size_t) s] = folder;
                if (nm.isNotEmpty() && ! folder) freeSlot[(size_t) s] = false;
            }
        }

        void startScan (const juce::File& dir, uint32_t useSeed = 0)
        {
            if (busy) return;
            proc.state->state.setProperty ("sampleFolder", dir.getFullPathName(), nullptr);
            shuffleBtn.setEnabled (true);
            seed = useSeed;
            if (dir.getFullPathName().toStdString() != usedRoot) { usedPaths.clear(); usedRoot = dir.getFullPathName().toStdString(); }   // a new folder starts again
            busy = true; progress = 0; total = 0;
            folderBtn.setEnabled (false); shuffleBtn.setEnabled (false);
            status = "Reading " + dir.getFullPathName() + "...";
            repaint();
            startTimerHz (8);

            std::vector<bool> freeSlot, fromFolder;
            readSlots (freeSlot, fromFolder);
            auto tg = targetsFn ? targetsFn() : targets;
            const double maxSec = maxSeconds;
            const uint32_t sd = seed;
            worker.reset();
            worker = std::make_unique<Worker> ([this, dir, tg, freeSlot, fromFolder, maxSec, sd, avoid = usedPaths, own = tiles, per = filesPerTile,
                                                safe = juce::Component::SafePointer<FolderPicker> (this), cut = cutter, takeOf = takeFn] (Worker& w)
            {
                juce::AudioFormatManager fm;
                fm.registerBasicFormats();
                juce::Array<juce::File> found;
                dir.findChildFiles (found, juce::File::findFiles, true, "*");
                std::vector<juce::File> list;
                for (auto& f : found) if (sk::render::isAudioFile (f.getFullPathName()) && ! f.getFileName().startsWith (".")) list.push_back (f);
                std::sort (list.begin(), list.end(), [] (const juce::File& a, const juce::File& b) { return a.getFullPathName() < b.getFullPathName(); });
                if ((int) list.size() > kMaxFiles)   // an even sample of a very large library
                {
                    std::vector<juce::File> keep;
                    for (int i = 0; i < kMaxFiles; ++i) keep.push_back (list[(size_t) ((juce::int64) i * (juce::int64) list.size() / kMaxFiles)]);
                    list.swap (keep);
                }
                total = (int) list.size();

                auto c = std::make_shared<Cache>();
                c->root = dir.getFullPathName();
                for (auto& f : list)
                {
                    if (w.threadShouldExit()) return;
                    ++progress;
                    std::vector<float> mono; double rate = 48000.0; float fileSec = 0.0f;
                    if (! readForAnalysis (fm, f, maxSec, mono, rate, fileSec) || fileSec < 0.03f) continue;
                    sk::folder::Candidate cd;
                    cd.path = f.getFullPathName().toStdString();
                    {
                        // a UCS name (CRWDWalla_Busy Tavern_...): the CatID is kept apart and the rest, with the CatID's own letters, are the words
                        const std::string stem = f.getFileNameWithoutExtension().toStdString();
                        std::string rest;
                        cd.ucs = sk::folder::parseUcs (stem, cd.catId, rest);
                        cd.name = sk::folder::normalizeName (cd.ucs ? stem.substr (0, cd.catId.size()) + "_" + rest : stem);
                    }
                    // the folders between the chosen one and the file (deepest first, three at most)
                    auto d = f.getParentDirectory();
                    for (int k = 0; k < 3 && d != dir && d.getFullPathName().length() > dir.getFullPathName().length(); ++k, d = d.getParentDirectory())
                        cd.folders += (cd.folders.empty() ? "" : " ") + sk::folder::normalizeName (d.getFileName().toStdString());
                    cd.f = sk::folder::analyze (mono.data(), (int) mono.size(), rate, fileSec);
                    if (takeOf)
                        if (const auto t = takeOf (mono.data(), (int) mono.size(), rate); t.second > t.first)
                        {
                            cd.hasTake = true;
                            cd.take = sk::folder::analyze (mono.data() + t.first, t.second - t.first, rate, (float) ((t.second - t.first) / rate));
                        }
                    c->cands.push_back (std::move (cd));
                }
                if (w.threadShouldExit()) return;
                pickAndDeliver (w, c, tg, freeSlot, fromFolder, maxSec, sd, avoid, own, per, safe, cut);
            });
            worker->startThread();
        }

        void launchPick (std::shared_ptr<Cache> c, uint32_t useSeed)
        {
            if (busy) return;
            busy = true; progress = 0; total = 0;
            folderBtn.setEnabled (false); shuffleBtn.setEnabled (false);
            status = "Choosing...";
            repaint();
            startTimerHz (8);
            std::vector<bool> freeSlot, fromFolder;
            readSlots (freeSlot, fromFolder);
            auto tg = targetsFn ? targetsFn() : targets;
            const double maxSec = maxSeconds;
            worker.reset();
            worker = std::make_unique<Worker> ([c, tg, freeSlot, fromFolder, maxSec, useSeed, avoid = usedPaths, own = tiles, per = filesPerTile,
                                                safe = juce::Component::SafePointer<FolderPicker> (this), cut = cutter] (Worker& w)
            {
                pickAndDeliver (w, c, tg, freeSlot, fromFolder, maxSec, useSeed, avoid, own, per, safe, cut);
            });
            worker->startThread();
        }

        // worker thread: choose, decode the picks, hand them to the message thread
        static void pickAndDeliver (Worker& w, std::shared_ptr<Cache> c, const std::vector<sk::folder::Target>& tg,
                                    const std::vector<bool>& freeSlot, const std::vector<bool>& fromFolder,
                                    double maxSec, uint32_t sd, const std::set<std::string>& avoidPaths,
                                    const sk::render::TileKit& own, int per, juce::Component::SafePointer<FolderPicker> safe, const sk::render::Cutter& cut)
        {
            // files picked in earlier rounds of this folder are only taken again when nothing new fits
            std::vector<bool> avoid (c->cands.size(), false);
            for (size_t i = 0; i < c->cands.size(); ++i) avoid[i] = avoidPaths.count (c->cands[i].path) > 0;
            if (own) { pickTiles (w, c, tg, freeSlot, fromFolder, sd, avoid, own, juce::jmax (1, per), safe); return; }
            const auto picks = sk::folder::assign (c->cands, tg, freeSlot, sd, 0.4f, &avoid);
            std::vector<Loaded> loads;
            std::vector<bool> got (freeSlot.size(), false);
            std::vector<std::string> usedNow;
            struct Spare { int target; juce::String name; std::vector<sk::render::Piece> pieces; };
            std::vector<Spare> spare;   // further sounds of the picked files (cutter)
            auto filled = picks;
            for (auto& p : picks)
            {
                if (w.threadShouldExit()) return;
                const juce::File f (juce::String (c->cands[(size_t) p.cand].path));
                juce::String err, name = f.getFileNameWithoutExtension();
                int target = -1;
                for (int t = 0; t < (int) tg.size(); ++t) if (p.slot >= tg[(size_t) t].first && p.slot < tg[(size_t) t].first + tg[(size_t) t].count) target = t;
                std::vector<sk::render::Piece> pieces;
                if (cut && target >= 0)
                {
                    if (! cut (f, tg[(size_t) target].first, pieces, err) || pieces.empty()) continue;
                }
                else
                {
                    std::vector<float> audio, meta;
                    if (! sk::render::loadPacked (f, maxSec, audio, meta, err)) continue;
                    pieces.push_back ({ std::move (audio), meta.size() >= 4 ? (double) meta[0] : 48000.0, meta.size() >= 4 ? meta[3] : 1.0f });
                }
                loads.push_back ({ p.slot, std::move (pieces.front().audio), pieces.front().rate, pieces.front().peak, pieces.size() > 1 ? name + " #1" : name });
                pieces.erase (pieces.begin());
                if (! pieces.empty()) spare.push_back ({ target, name, std::move (pieces) });
                got[(size_t) p.slot] = true;
                usedNow.push_back (c->cands[(size_t) p.cand].path);
            }
            for (size_t round = 0; ; ++round)   // one more from each file in turn, while its bank has an empty tile
            {
                bool more = false;
                for (auto& sp : spare)
                {
                    if (round >= sp.pieces.size()) continue;
                    more = true;
                    const auto& t = tg[(size_t) sp.target];
                    for (int s = t.first; s < t.first + t.count; ++s)
                        if ((size_t) s < freeSlot.size() && freeSlot[(size_t) s] && ! got[(size_t) s])
                        {
                            loads.push_back ({ s, std::move (sp.pieces[round].audio), sp.pieces[round].rate, sp.pieces[round].peak, sp.name + " #" + juce::String ((int) round + 2) });
                            got[(size_t) s] = true;
                            filled.push_back ({ 0, s, 1.0f });
                            break;
                        }
                }
                if (! more) break;
            }
            for (int s = 0; s < (int) fromFolder.size(); ++s)   // an earlier pick nothing replaced goes away
                if (fromFolder[(size_t) s] && ! got[(size_t) s]) loads.push_back ({ s, {}, 48000.0, 0.0f, {} });
            const juce::String text = juce::String (sk::folder::summary (filled, tg, freeSlot, (int) c->cands.size()));
            juce::MessageManager::callAsync ([safe, loads, text, c, sd, usedNow]() mutable
            {
                if (safe != nullptr) { for (auto& u : usedNow) safe->usedPaths.insert (u); safe->apply (loads, text, c, sd); }
            });
        }

        // message thread
        void apply (const std::vector<Loaded>& loads, const juce::String& text, std::shared_ptr<Cache> c, uint32_t sd)
        {
            std::vector<sk::render::SlotLoad> sl;
            for (auto& l : loads) sl.push_back ({ l.slot, l.audio, l.rate, l.peak });
            if (! sl.empty()) sk::render::setMemorySlots (proc, sl);
            for (auto& l : loads)
            {
                proc.state->state.setProperty ("bankName" + juce::String (l.slot), l.audio.empty() ? juce::String() : l.name, nullptr);
                proc.state->state.setProperty ("bankFolder" + juce::String (l.slot), l.audio.empty() ? juce::String() : juce::String ("1"), nullptr);
            }
            finish (text, std::move (c), sd);
        }

        // the same for tiles that hold several files: up to `per` of the best for each, dealt out one by one so every tile gets a good one
        static void pickTiles (Worker& w, std::shared_ptr<Cache> c, const std::vector<sk::folder::Target>& tg, const std::vector<bool>& freeSlot, const std::vector<bool>& fromFolder,
                               uint32_t sd, const std::vector<bool>& avoid, const sk::render::TileKit& own, int per, juce::Component::SafePointer<FolderPicker> safe)
        {
            std::vector<sk::folder::Target> wide = tg;
            for (auto& t : wide) { t.first *= per; t.count *= per; }
            std::vector<bool> open (freeSlot.size() * (size_t) per, false);
            for (size_t s = 0; s < freeSlot.size(); ++s) for (int k = 0; k < juce::jmin (per, own.most ((int) s)); ++k) open[s * (size_t) per + (size_t) k] = freeSlot[s];
            const auto picks = sk::folder::assign (c->cands, wide, open, sd, 0.4f, &avoid);   // (in slot order, so the best of a bank come first)
            std::vector<std::vector<int>> files (freeSlot.size());
            for (auto& t : tg)
            {
                std::vector<int> best, to;
                for (auto& p : picks) if (p.slot >= t.first * per && p.slot < (t.first + t.count) * per) best.push_back (p.cand);
                for (int s = t.first; s < t.first + t.count; ++s) if (freeSlot[(size_t) s]) to.push_back (s);
                size_t at = 0;
                for (int b : best)
                    for (size_t k = 0; k < to.size(); ++k, ++at)
                        if (const int s = to[at % to.size()]; (int) files[(size_t) s].size() < juce::jmin (per, own.most (s))) { files[(size_t) s].push_back (b); ++at; break; }
            }
            std::vector<sk::render::SlotLoad> loads; std::vector<std::pair<int, juce::StringArray>> names; std::vector<std::string> usedNow; std::vector<sk::folder::Pick> filled; int sounds = 0;
            for (int s = 0; s < (int) files.size(); ++s)
            {
                if (w.threadShouldExit()) return;
                juce::Array<juce::File> in, left; juce::StringArray in2; juce::String err; std::vector<sk::render::SlotLoad> sl;
                for (int k : files[(size_t) s]) in.add (juce::File (juce::String (c->cands[(size_t) k].path)));
                if (! in.isEmpty() && own.load (in, s, nullptr, sl, in2, left, err) && ! sl.empty())
                {
                    for (auto& f : in) if (! left.contains (f)) usedNow.push_back (f.getFullPathName().toStdString());
                    for (auto& l : sl) loads.push_back (std::move (l));
                    names.push_back ({ s, in2 }); filled.push_back ({ 0, s, 1.0f }); sounds += in2.size();
                }
                else if (fromFolder[(size_t) s])                             // an earlier pick nothing replaced goes away
                {
                    loads.push_back ({ s, {}, 48000.0, 0.0f }); names.push_back ({ s, {} });
                    for (int k : own.parts (s)) loads.push_back ({ k, {}, 48000.0, 0.0f });
                }
            }
            const juce::String text = juce::String (sk::folder::summary (filled, tg, freeSlot, (int) c->cands.size())) + " " + juce::String (sounds) + " sounds in them.";
            juce::MessageManager::callAsync ([safe, loads = std::move (loads), names, text, c, sd, usedNow]() mutable
            {
                if (safe == nullptr) return;
                auto& me = *safe;
                for (auto& u : usedNow) me.usedPaths.insert (u);
                if (! loads.empty()) sk::render::setMemorySlots (me.proc, loads);
                for (auto& n : names)
                {
                    setTileNames (me.proc, n.first, n.second);
                    me.proc.state->state.setProperty ("bankFolder" + juce::String (n.first), n.second.isEmpty() ? juce::String() : juce::String ("1"), nullptr);
                }
                me.finish (text, c, sd);
            });
        }

        void finish (const juce::String& text, std::shared_ptr<Cache> c, uint32_t sd)
        {
            cache = std::move (c);
            seed = sd;
            busy = false;
            stopTimer();
            folderBtn.setEnabled (true);
            shuffleBtn.setEnabled (true);
            status = text + (sd > 0 ? "  (shuffle " + juce::String ((int) sd) + ")" : juce::String());
            repaint();
            if (onChanged) onChanged();
        }

        void timerCallback() override
        {
            if (! busy) { stopTimer(); return; }
            if (total > 0) { status = "Reading sounds: " + juce::String (progress.load()) + " of " + juce::String (total.load()) + "..."; repaint(); }
        }

        // the first seconds of a file as mono, leading silence trimmed, for analysis; fileSeconds = its whole length
        static bool readForAnalysis (juce::AudioFormatManager& fm, const juce::File& f, double maxSec, std::vector<float>& mono, double& rate, float& fileSeconds)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
            if (reader == nullptr || reader->sampleRate < 1000.0 || reader->lengthInSamples < 64) return false;
            rate = reader->sampleRate;
            fileSeconds = (float) ((double) reader->lengthInSamples / reader->sampleRate);
            const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
            const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) ((maxSec + 1.0) * reader->sampleRate));
            juce::AudioBuffer<float> buf (chans, n);
            reader->read (&buf, 0, n, 0, true, chans > 1);
            std::vector<float> m ((size_t) n);
            float peak = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                for (int c = 0; c < chans; ++c) s += buf.getSample (c, i);
                m[(size_t) i] = s / (float) chans;
                peak = juce::jmax (peak, std::abs (m[(size_t) i]));
            }
            if (peak < 1.0e-5f) return false;
            int start = 0;
            while (start < n - 1 && std::abs (m[(size_t) start]) < peak * 0.003f) ++start;
            const int len = juce::jmin (n - start, (int) (maxSec * reader->sampleRate));
            if (len < 64) return false;
            mono.assign (m.begin() + start, m.begin() + start + len);
            return true;
        }

        Proc& proc;
        std::vector<sk::folder::Target> targets;
        int slots;
        double maxSeconds;
        sk::ui::TextButton folderBtn, shuffleBtn;
        juce::Rectangle<int> textArea;
        juce::String status;
        bool dropHover = false, busy = false;
        uint32_t seed = 0;
        std::set<std::string> usedPaths;   // every file picked from this folder so far (RESHUFFLE and a new scan avoid them)
        std::string usedRoot;
        std::atomic<int> progress { 0 }, total { 0 };
        std::shared_ptr<Cache> cache;
        std::unique_ptr<juce::FileChooser> chooser;
        std::unique_ptr<Worker> worker;   // declared last: stopped first
    };
}
