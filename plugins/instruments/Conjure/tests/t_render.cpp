// Offline test of Conjure's batch and ladder render (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conjure/Source plugins/instruments/Conjure/tests/t_render.cpp -o t_render && ./t_render
#include "ConjureRender.h"
#include <cstdio>
#include <iostream>
#include <set>
using namespace conjure;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { std::printf ("FAIL: " __VA_ARGS__); std::printf ("\n"); ++fails; } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = params()[i].def; return v; }
static std::vector<float> presetVec (int idx) { auto v = defaults(); for (auto& kv : presets()[(size_t) idx].values) v[(size_t) kv.first] = kv.second; return v; }
static std::string slurp (const std::filesystem::path& p) { std::ifstream f (p, std::ios::binary); return std::string ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>()); }
struct Wav { int ch = 0, bits = 0, fmt = 0; double sr = 0; std::vector<double> s; bool ok = false; };
static Wav readWav (const std::filesystem::path& p)
{
    Wav w; const std::string b = slurp (p);
    if (b.size() < 44 || b.compare (0, 4, "RIFF") != 0 || b.compare (8, 4, "WAVE") != 0) return w;
    auto u32 = [&] (size_t o) { return (uint32_t) (uint8_t) b[o] | ((uint32_t) (uint8_t) b[o + 1] << 8) | ((uint32_t) (uint8_t) b[o + 2] << 16) | ((uint32_t) (uint8_t) b[o + 3] << 24); };
    w.fmt = (int) (u32 (20) & 0xffff); w.ch = (int) (u32 (22) & 0xffff); w.sr = u32 (24); w.bits = (int) (u32 (34) & 0xffff);
    const uint32_t n = u32 (40);
    if (44 + n > b.size()) return w;
    const int by = w.bits / 8;
    for (uint32_t i = 0; i + by <= n; i += by)
    {
        if (w.fmt == 3) { uint32_t u = u32 (44 + i); float f; std::memcpy (&f, &u, 4); w.s.push_back (f); }
        else
        {
            long v = 0; for (int k = 0; k < by; ++k) v |= (long) (uint8_t) b[44 + i + k] << (8 * k);
            if (v & (1L << (w.bits - 1))) v -= 1L << w.bits;
            w.s.push_back ((double) v / (double) (1L << (w.bits - 1)));
        }
    }
    w.ok = true; return w;
}

int main()
{
    namespace fs = std::filesystem;
    CHECK (render::fileName ("sword_{nn}", 0, 8, "x") == "sword_01" && render::fileName ("sword_{nn}", 11, 120, "x") == "sword_012", "padding");
    CHECK (render::fileName ("{name}-{n}", 4, 8, "Hit Heavy") == "Hit_Heavy-5", "name / n: %s", render::fileName ("{name}-{n}", 4, 8, "Hit Heavy").c_str());
    CHECK (render::fileName ("a/b:c*{nn}", 0, 8, "x") == "a_b_c_01", "unsafe characters");

    const fs::path root = fs::temp_directory_path() / "conjure_render_test";
    fs::remove_all (root);
    render::Job job; job.params = presetVec (eventPreset (evUI)); job.opt.folder = (root / "batch").string(); job.opt.soundName = "UI Click";
    job.opt.count = 5; job.opt.seed = 77; job.opt.name = "{name}_{nn}";
    const auto items = render::renderBatch (job);
    CHECK (items.size() == 5, "batch made %d files", (int) items.size());
    std::set<std::string> hashes;
    for (const auto& it : items)
    {
        const Wav w = readWav (root / "batch" / it.file);
        CHECK (w.ok && w.ch == 2 && w.bits == 24 && w.sr == 48000 && w.fmt == 1, "%s header", it.file.c_str());
        double pk = 0; for (double x : w.s) pk = std::max (pk, std::abs (x));
        CHECK (std::abs (20 * std::log10 (pk) + 1.0) < 0.05, "%s peak %.2f dB", it.file.c_str(), 20 * std::log10 (pk));
        CHECK (it.seconds > 0.08 && it.seconds < 2.0, "%s length %.2f", it.file.c_str(), it.seconds);
        CHECK (std::abs (w.s[w.s.size() - 1]) < 1e-3, "%s does not end at zero", it.file.c_str());
        hashes.insert (slurp (root / "batch" / it.file));
    }
    CHECK (hashes.size() == 5, "takes are not all different (%d)", (int) hashes.size());
    CHECK (items[0].file == "UI_Click_01.wav", "name %s", items[0].file.c_str());
    {
        const std::string man = slurp (root / "batch" / "manifest.csv");
        int lines = 0; for (char c : man) lines += c == '\n';
        CHECK (lines == 6 && man.rfind ("file,take,seed,seconds,peak_db", 0) == 0, "manifest");
    }
    // repeatable: same job, same bytes
    {
        render::Job j2 = job; j2.opt.folder = (root / "batch2").string();
        const auto again = render::renderBatch (j2);
        bool same = again.size() == 5;
        for (size_t i = 0; same && i < again.size(); ++i) same = slurp (root / "batch" / items[i].file) == slurp (root / "batch2" / again[i].file);
        CHECK (same, "re-render differs");
        // a different start seed gives different takes
        j2.opt.seed = 78; j2.opt.folder = (root / "batch3").string();
        const auto other = render::renderBatch (j2);
        CHECK (other.size() == 5 && slurp (root / "batch3" / other[0].file) != slurp (root / "batch" / items[0].file), "seed ignored");
    }
    // formats and mono, no normalise
    for (int bits : { 16, 32 })
    {
        render::Job j2 = job; j2.opt.bits = bits; j2.opt.stereo = false; j2.opt.count = 1; j2.opt.normalise = false; j2.opt.sr = 44100.0; j2.opt.folder = (root / ("f" + std::to_string (bits))).string();
        const auto r = render::renderBatch (j2);
        CHECK (r.size() == 1, "format %d", bits);
        if (! r.empty())
        {
            const Wav w = readWav (root / ("f" + std::to_string (bits)) / r[0].file);
            CHECK (w.ok && w.ch == 1 && w.bits == bits && w.sr == 44100 && w.fmt == (bits == 32 ? 3 : 1), "format %d header", bits);
            double pk = 0; for (double x : w.s) pk = std::max (pk, std::abs (x));
            CHECK (pk > 0.05 && pk < 1.0, "format %d level %.3f", bits, pk);
        }
    }
    // cancel
    {
        render::Job j2 = job; j2.opt.count = 20; j2.opt.folder = (root / "cancel").string();
        std::atomic<bool> stop { true };
        CHECK (render::renderBatch (j2, nullptr, &stop).empty(), "cancel ignored");
    }
    // ladder: lane 1 steers Body level
    {
        render::Job j2 = job; j2.opt.folder = (root / "ladder").string(); j2.opt.soundName = "Door";
        Dsp d; d.prepare (8000);
        d.event (8, 0, 1, (float) pl (1, lLevel)); d.event (8, 0, 0, 0); d.event (8, 0, 2, 0.2f); d.event (8, 0, 3, 1.0f); d.event (9, 1, 0, 0);
        j2.extra = d.saveExtra(); j2.opt.normalise = false;
        const auto lad = render::renderLadder (j2, 0);
        CHECK (lad.size() == 5, "ladder made %d files", (int) lad.size());
        double prev = -1; bool rising = true;
        for (const auto& it : lad)
        {
            const Wav w = readWav (root / "ladder" / it.file);
            double rms = 0; for (double x : w.s) rms += x * x;
            rms = std::sqrt (rms / std::max<size_t> (1, w.s.size()));
            if (rms < prev) rising = false;
            prev = rms;
        }
        CHECK (rising, "ladder files do not get louder with the lane");
        const std::string js = slurp (root / "ladder" / "Door_ladder.json");
        CHECK (js.find ("\"parameter\": \"l2_level\"") != std::string::npos && js.find ("Door_lane1_075.wav") != std::string::npos && js.find ("\"lane\": 1") != std::string::npos, "ladder json:\n%s", js.c_str());
        CHECK (lad[0].file == "Door_lane1_000.wav" && lad[4].file == "Door_lane1_100.wav", "ladder names");
    }
    fs::remove_all (root);
    std::printf (fails == 0 ? "t_render: all ok\n" : "t_render: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}
