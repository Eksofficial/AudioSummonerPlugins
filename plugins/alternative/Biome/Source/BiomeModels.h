#pragma once

// Picture import's one-time download (web/reader.js runs what it fetches): two models and the program that runs them, about 121 MB,
// kept in the user's app data for every project. Each file is pinned to a version and checked against its SHA-256 before it is kept.

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>

namespace bio
{
    struct ModelFile { const char* name; const char* url; juce::int64 bytes; const char* sha256; };

    inline constexpr ModelFile kModelFiles[] = {
        { "depth.onnx",                  // Depth Anything V2 Small (Apache-2.0)
          "https://huggingface.co/onnx-community/depth-anything-v2-small/resolve/4472b7362082ad9968fee890ca0f1e5aca36b93d/onnx/model_q4f16.onnx",
          19126267, "eca72971aea64216d767c70c534160de53b5435b588d362bac6dbd5a73f9bf1e" },
        { "seg.onnx",                    // DETR ResNet-50 panoptic (Apache-2.0)
          "https://huggingface.co/Xenova/detr-resnet-50-panoptic/resolve/ea24b2d4e0bfae31f0a1299ba3fb892a2df064de/onnx/model_fp16.onnx",
          86559030, "afd9f02d864302d690356fd4bfcb2feed2397a1190bf46a7306cb430464d734a" },
        { "ort-wasm-simd-threaded.wasm", // onnxruntime-web 1.31.1 (MIT), the same version as web/ort.wasm.min.mjs
          "https://cdn.jsdelivr.net/npm/onnxruntime-web@1.31.1/dist/ort-wasm-simd-threaded.wasm",
          14848852, "4b884c203b0fa48d057be3332c65513ff85aa3c5bddd6946acc0fab7ecda001d" } };

    // One for the whole plugin, not the window's: closing the window leaves a download going. It goes when the last instance is unloaded.
    class Models : private juce::Thread, private juce::DeletedAtShutdown
    {
    public:
        Models() : juce::Thread ("Biome download") {}
        ~Models() override { stopThread (20000); clearSingletonInstance(); }
        JUCE_DECLARE_SINGLETON_INLINE (Models, false)

        static juce::File folder()
        {
            auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
           #if JUCE_MAC
            f = f.getChildFile ("Application Support");
           #endif
            return f.getChildFile ("Audio Summoner").getChildFile ("Biome").getChildFile ("models");
        }
        static bool present (const ModelFile& m) { return folder().getChildFile (m.name).getSize() == m.bytes; }   // (the checksum was checked when it was saved)
        static bool have() { for (auto& m : kModelFiles) if (! present (m)) return false; return true; }
        static juce::int64 total() { juce::int64 n = 0; for (auto& m : kModelFiles) n += m.bytes; return n; }

        void start() { if (! isThreadRunning()) { setError ({}); startThread(); } }
        void stop() { signalThreadShouldExit(); }
        bool busy() const { return isThreadRunning(); }
        juce::int64 done() const { return got.load(); }
        juce::String error() const { const juce::ScopedLock l (lock); return message; }

    private:
        void setError (const juce::String& e) { const juce::ScopedLock l (lock); message = e; }

        void run() override
        {
            got = 0;
            if (! folder().createDirectory().wasOk()) { setError ("Could not make the folder " + folder().getFullPathName()); return; }
            juce::int64 before = 0;
            for (auto& m : kModelFiles)
            {
                if (! present (m) && ! fetch (m, before)) return;
                before += m.bytes; got = before;
            }
        }

        bool fetch (const ModelFile& m, juce::int64 before)
        {
            const juce::TemporaryFile part (folder().getChildFile (m.name));
            {
                int status = 0;
                auto in = juce::URL (m.url).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                                   .withConnectionTimeoutMs (15000).withNumRedirectsToFollow (8).withStatusCode (&status));
                if (in == nullptr || status >= 300) { setError ("Could not reach the download. Check the internet connection and try again."); return false; }
                juce::FileOutputStream out (part.getFile());
                if (! out.openedOk()) { setError ("Could not write to " + folder().getFullPathName()); return false; }
                juce::HeapBlock<char> block (1 << 16);
                juce::int64 n = 0;
                while (! in->isExhausted())
                {
                    if (threadShouldExit()) return false;
                    const int read = in->read (block.getData(), 1 << 16);
                    if (read <= 0) break;
                    if (! out.write (block.getData(), (size_t) read)) { setError ("The disk is full."); return false; }
                    n += read; got = before + n;
                    if (n > m.bytes) break;
                }
                out.flush();
            }
            if (part.getFile().getSize() != m.bytes || juce::SHA256 (part.getFile()).toHexString() != m.sha256)
            {
                setError ("The download arrived damaged. Try again.");
                return false;
            }
            if (! part.overwriteTargetFileWithTemporary()) { setError ("Could not save " + juce::String (m.name)); return false; }
            return true;
        }

        std::atomic<juce::int64> got { 0 };
        juce::CriticalSection lock;
        juce::String message;
    };
}
