// g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/instrument_test.cpp -o /tmp/inst_test && /tmp/inst_test
#include "SkInstrument.h"
#include <cstdio>

static int fails = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main()
{
    using namespace sk::inst;

    CHECK (std::abs (noteToHz (69) - 440.0) < 1e-9);
    CHECK (std::abs (noteToHz (81) - 880.0) < 1e-9);
    CHECK (std::abs (velToIntensity (127) - 1.0) < 1e-12);
    CHECK (velToIntensity (0) == 0.0);
    CHECK (velToIntensity (64, 0.5) > velToIntensity (64, 1.0));
    CHECK (velToIntensity (64, 2.0) < velToIntensity (64, 1.0));
    CHECK (semitonesFrom (72, 60) == 12.0);

    KeyMap km { 36, 16 };
    CHECK (km.slot (36) == 0 && km.slot (51) == 15);
    CHECK (km.slot (35) == -1 && km.slot (52) == -1);

    // free voices fill first, then the oldest is stolen
    VoicePool<4> p;
    int seen = 0;
    for (int i = 0; i < 4; ++i) { auto s = p.noteOn (60 + i); CHECK (! s.stolen); CHECK (s.voice == i); seen |= 1 << s.voice; }
    CHECK (seen == 15 && p.activeCount() == 4);
    auto st = p.noteOn (70);
    CHECK (st.stolen && st.voice == 0 && st.chokeMask == 0);   // oldest = first note
    st = p.noteOn (71);
    CHECK (st.stolen && st.voice == 1);

    // a finished voice is reused before anything is stolen
    p.voiceDone (2);
    auto fr = p.noteOn (72);
    CHECK (! fr.stolen && fr.voice == 2);

    // note off releases only held voices of that note; one-shots can ignore the mask
    VoicePool<4> q;
    q.noteOn (60); q.noteOn (60); q.noteOn (64);
    CHECK (q.noteOff (60) == 3u);
    CHECK (q.noteOff (60) == 0u);
    CHECK (q.releaseAll() == 4u);

    // choke group: new hit cuts the others of the group, reuses a choked voice if none is free
    VoicePool<2> g;
    g.noteOn (36, 1); g.noteOn (37, 1);
    auto c = g.noteOn (38, 1);
    CHECK (! c.stolen && c.voice == 0 && c.chokeMask == 2u);
    VoicePool<4> g2;
    g2.noteOn (36, 1); g2.noteOn (40, 2); g2.noteOn (37, 1);
    auto c2 = g2.noteOn (38, 1);
    CHECK (c2.chokeMask == 5u || c2.chokeMask == 4u || c2.chokeMask == 1u);
    CHECK (c2.voice == 3 || (c2.chokeMask & (1u << c2.voice)) == 0);
    CHECK (g2.slot[1].active);   // other group untouched

    p.reset();
    CHECK (p.activeCount() == 0);

    std::printf (fails == 0 ? "instrument_test: ok\n" : "instrument_test: %d failures\n", fails);
    return fails == 0 ? 0 : 1;
}
