#include "Sanctum2Look.h"
#include "Sanctum2Assets.h"
#include <map>

namespace snc::ui
{
    namespace
    {
        // (kept in one place that goes when JUCE shuts down, not at the unload of the plugin)
        struct Kept : juce::DeletedAtShutdown
        {
            juce::Typeface::Ptr face[3];
            std::map<std::string, juce::Image> art;
            static inline Kept* one = nullptr;
            static Kept& get() { if (one == nullptr) one = new Kept(); return *one; }
            ~Kept() override { one = nullptr; }
        };
        juce::Font from (int k, const char* data, int size, float px)
        {
            auto& f = Kept::get().face[k];
            if (f == nullptr) f = juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            return juce::Font (juce::FontOptions (f).withPointHeight (px));
        }
        juce::Colour h (juce::uint32 rgb) { return juce::Colour (0xff000000u | rgb); }
    }
    juce::Font caps (float px)   { return from (0, Sanctum2Assets::CinzelBold_ttf, Sanctum2Assets::CinzelBold_ttfSize, px).withExtraKerningFactor (0.045f); }
    juce::Font plain (float px)  { return from (1, Sanctum2Assets::IBMPlexSansCondensedMedium_ttf, Sanctum2Assets::IBMPlexSansCondensedMedium_ttfSize, px); }
    juce::Font strong (float px) { return from (2, Sanctum2Assets::IBMPlexSansCondensedSemiBold_ttf, Sanctum2Assets::IBMPlexSansCondensedSemiBold_ttfSize, px); }

    const juce::Image& sigil (const char* name)
    {
        auto& im = Kept::get().art[name];
        if (! im.isValid())
        {
            int size = 0;
            if (const char* data = Sanctum2Assets::getNamedResource ((juce::String ("sg_") + name + "_png").toRawUTF8(), size)) im = juce::ImageFileFormat::loadFrom (data, (size_t) size);
            jassert (im.isValid());
        }
        return im;
    }
    void drawSigil (juce::Graphics& g, const char* name, juce::Rectangle<float> r, juce::Colour col)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setColour (col);
        g.drawImage (sigil (name), r, juce::RectanglePlacement::centred, true);
    }

    juce::String formatValue (const sk::ParamInfo& info, float v)
    {
        if (info.kind == 2 && info.choices != nullptr) return info.choices[juce::jlimit (0, info.numChoices - 1, juce::roundToInt (v))];
        if (info.kind == 1) return v > 0.5f ? "On" : "Off";
        const juce::String unit (info.unit);
        if (unit == "Hz" && info.hi > 100.0f) return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 9950.0f ? 0 : 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        if (unit == ":1") return juce::String (v, v >= 10.0f ? 0 : 1) + ":1";
        const int dec = std::abs (v) >= 100.0f ? 0 : info.decimals;
        auto plainly = [dec] (float x) { return dec == 0 ? juce::String (juce::roundToInt (x)) : juce::String (x, dec); };
        juce::String s = plainly (v);
        if (s.getDoubleValue() == 0.0) s = plainly (0.0f);   // never "-0"
        if (info.signedDisplay && s.getDoubleValue() > 0.0) s = "+" + s;
        return unit.isEmpty() ? s : s + " " + unit;
    }

    const Look& look (int m)
    {
        static const Look l[kNumModules] =
        {
            { "", "bell", h (0x2c2623), h (0x141211), h (0xb8945a), h (0xe9dcbd), h (0x141211), h (0xe9dcbd), h (0xe0823f) },
            { "FILTER", "veil",           h (0x47324f), h (0x241828), h (0xc9a468), h (0xecdcc8), h (0x2f2036), h (0xecdcc8), h (0xc9a0e6) },
            { "EQUALISER", "mandorla",    h (0x8c2a26), h (0x4d1412), h (0xdcb36a), h (0xf6e2c0), h (0x631a18), h (0xf6e2c0), h (0xf3c878) },
            { "DE-ESSER", "grille",       h (0x68472c), h (0x321f12), h (0xd6aa62), h (0xf2dfc0), h (0x46301d), h (0xf2dfc0), h (0xf0c06a) },
            { "COMPRESSOR", "scales",     h (0x3d5641), h (0x1e2c21), h (0xcaa862), h (0xe9e2c6), h (0x293b2c), h (0xe9e2c6), h (0xe3cf74) },
            { "SATURATOR", "irons",       h (0x3b2b20), h (0x1d140f), h (0xc9824b), h (0xeed3b6), h (0x251a13), h (0xf2b27c), h (0xf0702f) },
            { "LOW END", "bell",          h (0x24463d), h (0x152c26), h (0xc9a45c), h (0xe9dcbd), h (0x1a332c), h (0xf0dfb4), h (0xe8bd62) },
            { "REVERB", "moon",           h (0xddd5c4), h (0xc5bba6), h (0x8b7449), h (0x332c23), h (0xefe9dc), h (0x332c23), h (0xa06a1c), true },
            { "LOUDNESS", "rod",          h (0x494a55), h (0x22232a), h (0xc8ab72), h (0xe8e2d2), h (0x31323b), h (0xe8e2d2), h (0xf0c878) },
            { "GATE", "lantern",          h (0x37302b), h (0x1b1714), h (0xbd9455), h (0xe8d9bd), h (0x241f1b), h (0xe8d9bd), h (0xffb84f) },
            { "LIMITER", "padlock",       h (0x755518), h (0x332408), h (0xf0cd7c), h (0xf8e9c4), h (0x4b360e), h (0xf8e9c4), h (0xffd166) },
            { "TRANSIENTS", "anvil",      h (0x3a322c), h (0x1f1a17), h (0xb9935a), h (0xe6d6bb), h (0x26201c), h (0xe6d6bb), h (0xe79a4b) },
            { "CHORUS", "lyre",           h (0x2b3b63), h (0x141d34), h (0xc9ab6a), h (0xe6e2d6), h (0x1c2847), h (0xe6e2d6), h (0x86b6f2) },
            { "DELAY", "arches",          h (0x4a4539), h (0x23201a), h (0xbfa164), h (0xe8dfc8), h (0x312d25), h (0xe8dfc8), h (0xe6b65c) },
            { "PASSIVE EQ", "sunleaf",    h (0x2b2622), h (0x151210), h (0xe0b558), h (0xf2e3bf), h (0x1c1815), h (0xf2d58a), h (0xf5c451) },
            { "COMPRESSOR", "shackle",    h (0x5e332c), h (0x30180f), h (0xc49a62), h (0xecd7ba), h (0x40211c), h (0xecd7ba), h (0xe6a95e) },
            { "BUS COMPRESSOR", "covenant", h (0x5b4129), h (0x2c1e11), h (0xd0a865), h (0xf0dfc0), h (0x3d2b1a), h (0xf0dfc0), h (0xeebd66) },
            { "TAPE", "ouroboros",        h (0x8a5230), h (0x3c2112), h (0xecc07c), h (0xfae5c6), h (0x5b341c), h (0xfae5c6), h (0xffc070) },
            { "CLIPPER", "shears",        h (0x6b6153), h (0x302b24), h (0xd9c396), h (0xf1e9d6), h (0x484137), h (0xf1e9d6), h (0xf2d79a) },
            { "STEREO", "wings",          h (0x1d4d49), h (0x0e2826), h (0xc9ad68), h (0xe4e6d2), h (0x143734), h (0xe4e6d2), h (0x7fd8c4) },
            { "RESONANCE", "dove",        h (0x4b362c), h (0x231712), h (0xcba263), h (0xeedcc2), h (0x33231c), h (0xeedcc2), h (0xf0b45a) },
            { "DISTANCE", "pilgrim",      h (0x786442), h (0x352b19), h (0xe6cb8c), h (0xf6ebd0), h (0x4f412a), h (0xf6ebd0), h (0xffe09a) },
            { "COMPRESSOR", "eye",        h (0x211d1b), h (0x100d0c), h (0xa98a52), h (0xe2d3b4), h (0x141110), h (0xe2d3b4), h (0xe0432c) },
        };
        return l[juce::jlimit (0, kNumModules - 1, m)];
    }

    const Plan& plan (int m)
    {
        static const Plan p[kNumModules] =
        {
            {},
            { true, { { vlHp, 'M' }, { vlLp, 'M' }, { vlDrive, 'M' }, { vlHaunt, 'M' }, { vlSlope, 'M' } }, {}, {} },
            { false, { { eqHg, 'F' }, { eqPg, 'F' }, { eqBg, 'F' }, { eqLg, 'F' } }, { eqHf, eqPf, eqBf }, { eqLf, eqShape, eqSwing } },
            { true, { { hsFreq, 'B' }, { hsAmt, 'M' }, { hsMercy, 'M' } }, { hsAuto }, { hsListen } },
            { true, {}, { cpChar, cpThr, cpRatio, cpMake, cpAuto }, { cpAtt, cpRel, cpTremble, cpSchp } },
            { true, { { brType, 'W' } }, { brTone, brMix }, { brHunger, brAuto } },
            { true, { { unWeight, 'B' }, { unTune, 'M' }, { unRoom, 'M' }, { unPull, 'M' } }, {}, {} },
            { true, { { rvDecay, 'B' } }, { rvRoom, rvSize, rvPre, rvMix }, { rvSeance, rvDuck, rvFreeze } },
            { true, { { lmGain, 'B' } }, { lmTarget, lmCeil, lmRel }, { lmLook, lmIron, lmTp } },
            { true, { { vgThr, 'B' } }, { vgRange, vgRel }, { vgDarken, vgKey } },
            { true, { { seGain, 'B' }, { seCeil, 'M' }, { seRel, 'M' }, { seWax, 'M' } }, {}, {} },
            { true, { { stAttack, 'B' }, { stSustain, 'B' }, { stSpeed, 'S' }, { stAnvil, 'S' }, { stTune, 'S' } }, {}, {} },
            { true, { { chMix, 'B' } }, { chVoices, chRate, chDepth }, { chWidth, chAge } },
            { true, { { ecTime, 'B' } }, { ecFb, ecMix, ecTone }, { ecWear, ecScatter, ecPing } },
            { true, {}, { gdLowFreq, gdLowBoost, gdLowAtten }, { gdHighFreq, gdHighBoost, gdHighAtten } },
            { true, { { shSqueeze, 'B' }, { shStrain, 'F' } }, { shSpeed, shRattle }, { shMix } },
            { true, { { cvThr, 'B' } }, { cvRatio, cvAttack, cvRelease }, { cvMix, cvOath } },
            { true, { { scDrive, 'B' } }, { scSpeed, scWow, scFlutter }, { scBump, scHiss, scAge } },
            { true, { { srCeil, 'B' } }, { srType, srInput }, { srShatter, srOutput } },
            { true, { { wgWidth, 'B' } }, { wgBass, wgMono }, { wgFlap, wgRate } },
            { true, { { abDepth, 'B' }, { abFocus, 'M' }, { abSpeed, 'M' }, { abSharp, 'M' } }, {}, {} },
            { true, { { pgDistance, 'B' }, { pgAir, 'M' }, { pgWander, 'M' }, { pgSide, 'M' } }, {}, {} },
            { true, {}, { flVow, flPenance, flOmen, flAbsolution, flTithe }, { flCommunion, flVeil, flVoice, flHeresy, flSacrifice } },
        };
        return p[juce::jlimit (0, kNumModules - 1, m)];
    }

    juce::String label (int p)
    {
        switch (p) { case eqHf: return "High at"; case eqPf: return "Pres. at"; case eqBf: return "Body at"; case eqLf: return "Low at"; case eqHg: return "High"; case eqPg: return "Pres."; case eqBg: return "Body"; case eqLg: return "Low";
                     case eqShape: return "Shape"; case gdLowFreq: return "Low at"; case gdHighFreq: return "High at"; case gdLowAtten: return "Low cut"; case gdHighAtten: return "High cut"; case gdLowBoost: return "Low"; case gdHighBoost: return "High";
                     case hsFreq: return "Where"; case unRoom: return "Room"; case unWeight: return "Weight"; case cpThr: return "Thresh."; case cpChar: return "Kind"; case cpSchp: return "Skip lows"; case brAuto: return "Auto"; case wgBass: return "Mono under";
                     case ecFb: return "Feedback"; case ecPing: return "Ping pong"; case lmTp: return "True peak"; case lmLook: return "Look"; case rvPre: return "Before"; case flAbsolution: return "Absolve"; case flCommunion: return "Commune"; default: break; }
        return juce::String (kParams[p].name).fromFirstOccurrenceOf (" ", false, false);
    }
}
