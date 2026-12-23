// Not in the build. To run it: make a work folder as tools/screenshots/run.sh does, with this file as its main.cpp, build shot_<Name> and run it with the name.
// Does a dropped sound that no audio block has taken over yet survive a save, and a change of rate?
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>
extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter_plugin();
using AP = juce::AudioProcessor;
static juce::ValueTree tree (AP& p) { juce::MemoryBlock mb; p.getStateInformation (mb); auto x = AP::getXmlFromBinary (mb.getData(), (int) mb.getSize()); return juce::ValueTree::fromXml (*x); }
struct Mem { std::vector<float> meta, audio; int len (int s) const { return (int) meta.size() > 2 + s * 3 ? (int) meta[(size_t) (2 + s * 3)] : -1; } };
static Mem mem (AP& p)
{
    Mem r; auto t = tree (p); auto* mb = t.getProperty ("memory").getBinaryData(); if (! mb) return r;
    juce::MemoryInputStream in (*mb, false); in.readInt(); int n = in.readInt(); while (n-- > 0) r.meta.push_back (in.readFloat()); n = in.readInt(); while (n-- > 0) r.audio.push_back (in.readShort() / 32767.0f); return r;
}
static void drop (AP& p, int slots, int len, double freq)
{
    juce::MemoryOutputStream o; o.writeInt (1); o.writeInt (2 + slots * 3); o.writeFloat (48000.0f); o.writeFloat ((float) slots);
    for (int s = 0; s < slots; ++s) { o.writeFloat (s ? 0.0f : (float) len); o.writeFloat (s ? 0.0f : 0.5f); o.writeFloat (s ? 0.0f : 1.0f); }
    o.writeInt (len); for (int i = 0; i < len; ++i) o.writeShort ((short) (16000 * std::sin (6.2831853 * freq * i / 48000.0)));
    auto t = tree (p); t.setProperty ("memory", juce::var (o.getMemoryBlock()), nullptr);
    juce::MemoryBlock mb; AP::copyXmlToBinary (*t.createXml(), mb); p.setStateInformation (mb.getData(), (int) mb.getSize());
}
static void run (AP& p, int n = 8) { juce::AudioBuffer<float> b (juce::jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 256); juce::MidiBuffer m; for (int i = 0; i < n; ++i) { b.clear(); m.clear(); p.processBlock (b, m); } }
int main (int, char** v)
{
    juce::ScopedJuceInitialiser_GUI init; int bad = 0; juce::String out;
    auto fresh = [] { std::unique_ptr<AP> p (createPluginFilter_plugin()); p->setRateAndBufferSizeDetails (48000, 256); p->prepareToPlay (48000, 256); run (*p); return p; };
    auto ok = [&] (const char* what, const Mem& m, int want) { const int l = m.len (0); double e = 0; for (int i = 0; i < l && i < (int) m.audio.size(); ++i) e += std::abs (m.audio[(size_t) i]);
        const bool g = std::abs (l - want) < 8 && e / juce::jmax (1, l) > 0.2; if (! g) { ++bad; out << "  " << what << ": " << l << " samples, wanted " << want; } };
    { auto p = fresh(); const int slots = (int) mem (*p).meta[1]; drop (*p, slots, 9600, 300); run (*p); ok ("after audio", mem (*p), 9600);
      drop (*p, slots, 6000, 500); ok ("save before audio", mem (*p), 6000); run (*p); ok ("then audio", mem (*p), 6000);
      drop (*p, slots, 7200, 400); p->prepareToPlay (96000, 128); ok ("rate change before audio", mem (*p), 14400); run (*p); ok ("rate change then audio", mem (*p), 14400);
      drop (*p, slots, 5000, 400); p->prepareToPlay (96000, 512); run (*p); ok ("buffer change before audio", mem (*p), 10000);
      p->prepareToPlay (48000, 512); run (*p); ok ("back to 48k", mem (*p), 5000);
      auto q = fresh(); auto t = tree (*p); juce::MemoryBlock mb; AP::copyXmlToBinary (*t.createXml(), mb); q->setStateInformation (mb.getData(), (int) mb.getSize()); run (*q); ok ("reopened", mem (*q), 5000);
      p->releaseResources(); q->releaseResources(); }
    std::printf ("%-13s %s%s\n", v[1], bad ? "LOST" : "ok", out.toRawUTF8()); std::fflush (stdout); std::_Exit (bad ? 1 : 0);
}
