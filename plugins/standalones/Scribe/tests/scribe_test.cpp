#include "ScribeName.h"
#include "ScribeWav.h"
#include <cstdio>
#include <cstdlib>

static int fails = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main()
{
    using namespace scribe;
    Fields f;
    f.catId = "GUNRif"; f.fxName = "Rifle Close"; f.creatorId = "APK"; f.sourceId = "Library";
    f.numbering = false;
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close_APK_Library");
    f.userData = "01";
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close_APK_Library_01");
    f.userData.clear();
    f.userCategory = "Ak47"; f.vendorCategory = "Heavy";
    CHECK (build (f, 0, 1) == "GUNRif-Ak47_Heavy-Rifle Close_APK_Library");
    f.userCategory.clear(); f.vendorCategory.clear();
    f.numbering = true; f.startNumber = 8; f.digits = 2;
    CHECK (build (f, 0, 3) == "GUNRif_Rifle Close 08_APK_Library");
    CHECK (build (f, 2, 3) == "GUNRif_Rifle Close 10_APK_Library");
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close_APK_Library");     // a single file is not numbered
    f.fxName = "  Rifle_Close--  a/b ";
    CHECK (build (f, 0, 1) == "GUNRif_Rifle Close a b_APK_Library");
    CHECK (problem (f).empty());
    f.catId = "NOPE"; CHECK (! problem (f).empty());
    f.catId = "GUNRif"; f.creatorId = ""; CHECK (! problem (f).empty());

    CHECK (clashes ({ "a", "b", "a" }).size() == 2);
    CHECK (clashes ({ "a", "b" }).empty());

    auto r = search ("rifle");
    CHECK (! r.empty());
    bool found = false;
    for (int i : r) if (std::string (sk::ucs::kList[i].id) == "GUNRif") found = true;
    CHECK (found);
    CHECK (search ("weap gun").size() <= r.size());
    CHECK (search ("zzzzqq").empty());
    // every CatID in the list is found by its own name, first
    int n = (int) (sizeof (sk::ucs::kList) / sizeof (sk::ucs::kList[0])), bad = 0;
    for (int i = 0; i < n; ++i)
    {
        auto s = search (sk::ucs::kList[i].id);
        if (s.empty() || std::string (sk::ucs::kList[s[0]].id) != sk::ucs::kList[i].id)
        {
            // another id may start with it (AMB vs AMBAir); the entry itself must still be in the results
            bool in = false; for (int k : s) if (k == i) in = true;
            if (! in) ++bad;
        }
    }
    CHECK (bad == 0);

    // ---- lint, FX from filename, guess ----
    {
        auto l = lint ("GUNRif-Ak47_Heavy-Rifle Close 01_APK_Library_Take2");
        CHECK (l.ok && l.f.catId == "GUNRif" && l.f.userCategory == "Ak47" && l.f.vendorCategory == "Heavy" && l.f.fxName == "Rifle Close 01" && l.f.userData == "Take2");
        CHECK (! lint ("door_creak_03").ok);
        CHECK (! lint ("NOPE_Thing_APK_Lib").ok);
        CHECK (! lint ("GUNRif_Thing_APK").ok);
        CHECK (! lint ("GUNRif__APK_Lib").ok);
        CHECK (! lint ("GUNRif_a_b_c_d_e").ok);
        CHECK (fxFromFilename ("door_creak_03") == "door creak");
        CHECK (fxFromFilename ("Wood-Door-Slam-12") == "Wood Door Slam");
        CHECK (fxFromFilename ("GUNRif_Rifle Close_APK_Library") == "Rifle Close");
        CHECK (fxFromFilename ("42") == "42");
        auto name = [] (int i) { return std::string (sk::ucs::kList[i].id); };
        auto g = guess ("door_creak_03");
        std::printf ("guess door_creak_03:"); for (int i : g) std::printf (" %s", name (i).c_str()); std::printf ("\n");
        CHECK (! g.empty() && std::string (sk::ucs::kList[g[0]].category) == "DOORS");
        auto g2 = guess ("RifleShotClose.wav");
        std::printf ("guess RifleShotClose:"); for (int i : g2) std::printf (" %s", name (i).c_str()); std::printf ("\n");
        CHECK (! g2.empty() && std::string (sk::ucs::kList[g2[0]].category) == "GUNS");
        auto g3 = guess ("footsteps_gravel_run");
        std::printf ("guess footsteps_gravel_run:"); for (int i : g3) std::printf (" %s", name (i).c_str()); std::printf ("\n");
        CHECK (! g3.empty());
        CHECK (guess ("zzzz_qqqq").empty());
        CHECK (name (guess ("GUNRif_Rifle Close_APK_Library")[0]) == "GUNRif");
    }
    // ---- iXML into a WAV ----
    {
        namespace fs = std::filesystem;
        auto dir = fs::temp_directory_path() / "scribe_wav_test";
        fs::create_directories (dir);
        auto put32 = [] (std::string& s, uint32_t v) { for (int i = 0; i < 4; ++i) s += (char) (v >> (8 * i)); };
        std::string body = "WAVE";
        body += "fmt "; put32 (body, 16); body += std::string ("\x01\x00\x01\x00\x44\xac\x00\x00\x88\x58\x01\x00\x02\x00\x10\x00", 16);
        body += "LIST"; put32 (body, 5); body += std::string ("abcde\0", 6);                 // odd size with a pad byte
        std::string pcm; for (int i = 0; i < 100; ++i) pcm += (char) i;
        body += "data"; put32 (body, 100); body += pcm;
        std::string file = "RIFF"; put32 (file, (uint32_t) body.size()); file += body;
        { std::ofstream o (dir / "in.wav", std::ios::binary); o.write (file.data(), (std::streamsize) file.size()); }
        Fields f; f.catId = "GUNRif"; f.fxName = "Rifle & Close"; f.creatorId = "APK"; f.sourceId = "Library"; f.description = "A <loud> shot"; f.keywords = "rifle, close";
        std::string err;
        CHECK (rewriteIxml (dir / "in.wav", dir / "a.wav", buildIxml (f), err));
        CHECK (rewriteIxml (dir / "a.wav", dir / "b.wav", buildIxml (f), err));          // a second pass must replace, not add
        for (const char* n : { "a.wav", "b.wav" })
        {
            std::ifstream i (dir / n, std::ios::binary);
            std::string all ((std::istreambuf_iterator<char> (i)), std::istreambuf_iterator<char>());
            CHECK (all.size() >= 12 && detail::rd32 ((const unsigned char*) all.data() + 4) == all.size() - 8);
            size_t pos = 12; int ixml = 0; bool dataOk = false;
            while (pos + 8 <= all.size())
            {
                const auto size = detail::rd32 ((const unsigned char*) all.data() + pos + 4);
                const std::string id = all.substr (pos, 4);
                if (id == "iXML") { ++ixml; CHECK (all.substr (pos + 8, size).find ("<USER_CATID>GUNRif</USER_CATID>") != std::string::npos); CHECK (all.substr (pos + 8, size).find ("&lt;loud&gt;") != std::string::npos); }
                if (id == "data") dataOk = all.substr (pos + 8, 100) == pcm;
                pos += 8 + size + (size & 1);
            }
            CHECK (ixml == 1);
            CHECK (dataOk);
            CHECK (pos == all.size());
        }
        { std::ofstream o (dir / "junk.wav", std::ios::binary); o << "not a wav at all"; }
        CHECK (! rewriteIxml (dir / "junk.wav", dir / "j.wav", "x", err) && ! err.empty() && ! fs::exists (dir / "j.wav"));
        fs::remove_all (dir);
    }
    std::printf ("%d categories, %s\n", n, fails ? "FAILED" : "ok");
    return fails ? 1 : 0;
}
