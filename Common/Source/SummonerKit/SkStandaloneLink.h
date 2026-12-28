#pragma once
// Summoner Link for a plugin that has its own processor (Hollow, Masonry, Pan71): Puppeteer can move its controls. A kit plugin gets this from
// its traits (kLink); Warband and Matterize do it by hand. Values move once per block: these engines rebuild a room when its size changes.
//
//   sk::sa::PuppetStrings link { *this, apvts, "Hollow", hp::ids, hp::Count, { "seed", "preview" } };   // the last: what Puppeteer never moves
//   audio thread, once per block:   link.begin (getPlayHead(), sampleRate, buffer, numIn);  ... link.at (i, host value) ...  link.end (buffer, sampleRate);
//
// Host parameters, presets, the window's dials and the room link always see the host's own values.
#include <initializer_list>
#include <string>
#include <vector>
#include "SkLinkHost.h"

namespace sk::sa
{
    class PuppetStrings
    {
    public:
        PuppetStrings (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, const char* name, const char* const* ids, int count,
                       std::initializer_list<const char*> never)
        {
            // the table is in the host's order of the parameters, because a touched control is told by that
            const auto& all = p.getParameters();
            text.reserve ((size_t) all.size() * 2);
            for (auto* a : all)
            {
                auto* r = dynamic_cast<juce::RangedAudioParameter*> (a);
                if (r == nullptr) { table.push_back (sk::toggle ("", "", false)); raw.push_back (nullptr); continue; }
                const auto& range = r->getNormalisableRange();
                text.push_back (r->paramID.toStdString()); const char* id = text.back().c_str();
                text.push_back (r->getName (64).toStdString()); const char* label = text.back().c_str();
                const float def = range.convertFrom0to1 (r->getDefaultValue());
                sk::ParamInfo q = sk::cont (id, label, range.start, range.end, range.interval, def, 2, "", 0.0f);
                if (dynamic_cast<juce::AudioParameterBool*> (a) != nullptr) q.kind = 1;
                else if (a->isDiscrete() || dynamic_cast<juce::AudioParameterChoice*> (a) != nullptr || dynamic_cast<juce::AudioParameterInt*> (a) != nullptr)
                    { q.kind = 2; q.numChoices = (int) std::lround (range.end - range.start) + 1; }
                else if (range.skew != 1.0f) q.skewCentre = range.convertFrom0to1 (0.5f);
                table.push_back (q);
                raw.push_back (s.getRawParameterValue (r->paramID));
                bool kept = false;
                for (auto* n : never) kept = kept || r->paramID == n;
                if (! kept) pick.push_back ((int16_t) (table.size() - 1));
            }
            place.assign ((size_t) count, -1);
            for (int i = 0; i < count; ++i)
                for (int k = 0; k < (int) table.size(); ++k)
                    if (juce::String (table[(size_t) k].id) == ids[i]) place[(size_t) i] = k;
            host.resize (table.size()); moved.resize (table.size());
            side = std::make_unique<sk::link::LinkSide> (p, s, name, table.data(), (int) table.size(), nullptr, 0, pick);
        }

        template <class Props> void setTrack (const Props& props) { side->setTrack (props); }

        // the audio thread, before the engine reads its values: what Puppeteer adds in this block
        void begin (juce::AudioPlayHead* ph, double sampleRate, const juce::AudioBuffer<float>& in, int numIn)
        {
            bool playing = false; double bpm = 120.0, ppq = 0.0;
            if (ph != nullptr)
                if (const auto pos = ph->getPosition())
                {
                    playing = pos->getIsPlaying();
                    if (const auto b = pos->getBpm()) bpm = *b;
                    if (const auto q = pos->getPpqPosition()) ppq = *q;
                }
            on = side->target.beginBlock (sampleRate, playing, bpm, ppq);
            if (on)
            {
                for (size_t k = 0; k < host.size(); ++k) host[k] = raw[k] != nullptr ? raw[k]->load() : 0.0f;
                side->target.modulate (host.data(), moved.data(), 0, in.getNumSamples());
            }
            levelIn = peak (in, numIn);
        }
        // a control's value for the engine: moved, or exactly the host's
        float at (int i, float hostValue) const { return on && place[(size_t) i] >= 0 ? moved[(size_t) place[(size_t) i]] : hostValue; }
        void end (const juce::AudioBuffer<float>& out, double sampleRate)
        {
            const int n = out.getNumSamples();
            if (on) side->target.endBlock (n);
            on = false;
            // the levels a Listen source can follow: -60 dBFS = 0, full scale = 1, falling 60 dB in a second and a half
            const auto to01 = [] (float p) { return juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (p, -60.0f) / 60.0f); };
            const float fall = sampleRate > 0.0 ? (float) (n / sampleRate / 1.5) : 0.0f;
            shownIn = juce::jmax (to01 (levelIn), shownIn - fall); shownOut = juce::jmax (to01 (peak (out, out.getNumChannels())), shownOut - fall);
            side->target.publish (shownIn, shownOut, nullptr);
        }
        float offsetOf (int i) const { return place[(size_t) i] >= 0 ? side->target.offsetOf (place[(size_t) i]) : 0.0f; }

    private:
        static float peak (const juce::AudioBuffer<float>& b, int ch)
        {
            float p = 0.0f;
            for (int c = 0; c < juce::jmin (ch, b.getNumChannels()); ++c) p = juce::jmax (p, b.getMagnitude (c, 0, b.getNumSamples()));
            return std::isfinite (p) ? p : 0.0f;
        }
        std::vector<std::string> text;
        std::vector<sk::ParamInfo> table;
        std::vector<std::atomic<float>*> raw;
        std::vector<int16_t> pick;
        std::vector<int> place;
        std::vector<float> host, moved;
        std::unique_ptr<sk::link::LinkSide> side;
        bool on = false;
        float levelIn = 0.0f, shownIn = 0.0f, shownOut = 0.0f;
    };
}
