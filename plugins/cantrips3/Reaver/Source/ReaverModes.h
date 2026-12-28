#pragma once

// Reaver's two modes as one plugin (2.5.0): SWING is Reaver as it was (ReaverParams.h, ReaverDsp.h: Cabal runs those too, so
// they stay as they are) and SPELL is Castbound (SpellParams.h, SpellDsp.h). This file joins the two parameter tables, preset
// lists and help texts, and holds the engine that runs the one that is on. Plain C++.
//
// Parameters: Swing's 34 first, in their old order, then Mode, then Spell's 20, with ids "sp..." and names "Spell ...".
// Never insert in front of these: sessions, automation and Puppeteer's routes count on the order.

#include "ReaverDsp.h"
#include "SpellDsp.h"
#include <array>
#include <cstring>

namespace rvm
{
    enum Mode { mSwing = 0, mSpell = 1 };

    inline constexpr int pMode = rvr::kNumParams, kFirstSpell = pMode + 1, kNumParams = kFirstSpell + spl::kNumParams;

    // Spell's parameters where they stand in the plugin (the names Castbound's window uses)
    namespace sp
    {
        enum ParamIndex
        {
            pElement = kFirstSpell, pPitch, pPower,
            pCharge, pChargeTime, pCast, pFlight, pFlightTime, pImpact, pImpactSize, pAura, pAuraTime,
            pDirection, pDistance, pAngle, pCurve,
            pTrigger, pDry, pOutput, pCeiling,
            kEnd
        };
        static_assert (kEnd == kNumParams, "Spell's table and its place in the plugin differ");
    }

    // commands (from the window): Swing's one, then Spell's
    enum Command { cmdFire = 0, cmdCast, cmdStop, cmdArm };

    inline const char* const kModes[2] = { "Swing", "Spell" };

    // Spell's id and name in the plugin, in the order of its own table (three of its ids are Swing's too: trigger, output, ceiling)
    struct SpellName { const char *id, *name; };
    inline constexpr SpellName kSpellNames[spl::kNumParams] =
    {
        { "spElement", "Spell Element" }, { "spPitch", "Spell Pitch" }, { "spPower", "Spell Power" },
        { "spCharge", "Spell Charge" }, { "spChargeTime", "Spell Charge Time" }, { "spCast", "Spell Cast" },
        { "spFlight", "Spell Projectile" }, { "spFlightTime", "Spell Flight Time" }, { "spImpact", "Spell Impact" }, { "spImpactSize", "Spell Impact Size" },
        { "spAura", "Spell Aura" }, { "spAuraTime", "Spell Aura Time" }, { "spDirection", "Spell Direction" },
        { "spDistance", "Spell Target Distance" }, { "spAngle", "Spell Target Angle" }, { "spCurve", "Spell Curve" },
        { "spTrigger", "Spell Trigger" }, { "spDry", "Spell Dry Input" }, { "spOutput", "Spell Level" }, { "spCeiling", "Spell Ceiling" },
    };

    inline const sk::ParamInfo* params()
    {
        static const auto table = []
        {
            std::array<sk::ParamInfo, (size_t) kNumParams> t {};
            for (int i = 0; i < rvr::kNumParams; ++i) t[(size_t) i] = rvr::kParams[i];
            t[(size_t) pMode] = sk::choice ("mode", "Mode", kModes, 0);
            t[(size_t) pMode].automatable = false;   // saved and set by presets, not offered to the host: a lane that swaps the whole plugin is an accident
            for (int i = 0; i < spl::kNumParams; ++i)
            {
                auto& p = t[(size_t) (kFirstSpell + i)] = spl::kParams[i];
                p.id = kSpellNames[i].id; p.name = kSpellNames[i].name;
            }
            return t;
        }();
        return table.data();
    }

    inline int paramSide (int i) { return i < pMode ? mSwing : (i == pMode ? -1 : mSpell); }

    // What a parameter of Castbound is called here (null: nothing), for its user presets
    inline const char* castboundId (const char* id)
    {
        for (int i = 0; i < spl::kNumParams; ++i) if (std::strcmp (spl::kParams[i].id, id) == 0) return kSpellNames[i].id;
        return nullptr;
    }

    // Swing's presets keep their numbers; Spell's follow
    inline const std::vector<sk::Preset>& presets()
    {
        static const auto all = []
        {
            auto v = rvr::presets();
            for (auto p : spl::presets())
            {
                for (auto& kv : p.values) kv.first += kFirstSpell;
                p.values.push_back ({ pMode, 1.0f });
                if (std::strcmp (p.name, "Init") == 0) p.name = "Init Spell";
                v.push_back (std::move (p));
            }
            return v;
        }();
        return all;
    }
    inline int presetSide (int i) { return i < (int) rvr::presets().size() ? mSwing : mSpell; }

    inline const char* help (int i)
    {
        if (i == pMode) return "Swing: throws your track past you, live. Spell: builds a five-stage spell from one sound you load or record, to cast and drag out. Each mode keeps its own settings.";
        return i < pMode ? rvr::help (i) : spl::help (i - kFirstSpell);
    }

    //==========================================================================
    // Runs the mode that is on; the other one rests and costs nothing. When the mode changes, the one that comes in starts from
    // nothing, runs unheard until its delays are full (the limiter's look-ahead, which is the same in both, and a swing's distance), and the two cross in 20 ms.
    class Dsp
    {
    public:
        struct View { int mode = mSwing; rvr::Dsp::View swing; spl::Dsp::View spell; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            swing.prepare (sr); spell.prepare (sr);
            fadeN = std::max (1, (int) (0.020 * sr));
            mode = mSwing; from = -1; primed = false; late = 0; quietLeft = 0;
        }
        void reset() { swing.reset(); spell.reset(); from = -1; late = 0; quietLeft = 0; }
        void regenerate (unsigned int seed) { swing.regenerate (seed); spell.regenerate (seed); }

        void setOutput (sk::OutMode m, double lfe) { swing.setOutput (m, lfe); spell.setOutput (m, lfe); }
        int getLatencySamples() const { return swing.getLatencySamples(); }

        void setTransport (double bpm, double ppq, bool playing)
        {
            tBpm = bpm; tPpq = ppq; tPlaying = playing;
            swing.setTransport (bpm, ppq, playing);
        }

        // For the mode that is on. One meant for the other waits for the setParams() of the same block (the window may have just changed the mode).
        void command (int c)
        {
            const int m = c == cmdFire ? mSwing : mSpell;
            if (m != mode || ! primed) { late |= 1 << c; return; }
            run (c);
        }

        void setParams (const float* v)
        {
            const int m = v[pMode] > 0.5f ? mSpell : mSwing;
            if (! primed) { mode = m; primed = true; }
            else if (m != mode && from < 0) turnTo (m, v);          // (a change in the middle of a crossing waits for its end)

            if (mode == mSwing || from == mSwing) giveSwing (v);
            if (mode == mSpell || from == mSpell) spell.setParams (v + kFirstSpell);

            if (late != 0)
            {
                for (int c = cmdFire; c <= cmdArm; ++c)
                    if ((late & (1 << c)) != 0 && (c == cmdFire ? mSwing : mSpell) == mode) run (c);
                late = 0;
            }
        }

        inline void process (double inL, double inR, double* out)
        {
            if (quietLeft > 0) --quietLeft;
            if (from < 0)
            {
                if (mode == mSwing) swing.process (inL, inR, out); else spell.process (inL, inR, out);
                return;
            }
            double a[8] = {}, b[8] = {};
            swing.process (inL, inR, a); spell.process (inL, inR, b);
            const double* now = mode == mSwing ? a : b;
            const double* old = mode == mSwing ? b : a;
            ++crossed;
            const int wait = getLatencySamples() + (mode == mSwing ? (int) (0.020 * sr) : 0);   // (a swing starts up to 5.7 m away: its track takes 17 ms to arrive, and would start with a step)
            const double u = crossed <= wait ? 0.0 : (double) (crossed - wait) / (double) fadeN;
            for (int k = 0; k < 8; ++k) out[k] = now[k] * u + old[k] * (1.0 - u);
            if (crossed >= wait + fadeN) from = -1;
        }

        void fillView (View& v) const
        {
            v.mode = mode;
            if (mode == mSwing) swing.fillView (v.swing); else spell.fillView (v.spell);
        }

        // ---- the sound of the spell (saved with the session, whichever mode is on) ----
        int memSlots() const { return spell.memSlots(); }
        int memSlotCap() const { return spell.memSlotCap(); }
        std::vector<float>& memAudio() { return spell.memAudio(); }
        std::vector<float>& memMeta() { return spell.memMeta(); }
        void setCaptureAllowed (bool b) { spell.setCaptureAllowed (b && mode == mSpell); }
        void memorySwapped() { spell.memorySwapped(); }

    private:
        static constexpr double kSettle = 0.25;   // seconds after a change of mode in which the track cannot start a swing or a cast

        void run (int c)
        {
            if (c != cmdFire) { spell.command (c - cmdCast); return; }
            if (quietLeft > 0) { quietLeft = 0; swing.setParams (real.data()); }   // SWING NOW counts at once
            swing.command (rvr::cmdFire);
        }

        // Swing's settings. Just after a change of mode On Hit is held back as Manual: its detector starts from nothing in the middle of a sound, and
        // that would count as a hit.
        void giveSwing (const float* v)
        {
            std::copy (v, v + rvr::kNumParams, real.begin());
            if (quietLeft > 0 && std::lround (v[rvr::pTrigger]) == rvr::tFire)
            {
                auto held = real; held[rvr::pTrigger] = (float) rvr::tManual;
                swing.setParams (held.data());
            }
            else swing.setParams (v);
        }

        void turnTo (int m, const float* v)
        {
            from = mode; mode = m; crossed = 0; quietLeft = 0;
            if (m == mSwing)
            {
                quietLeft = (int) (kSettle * sr);
                giveSwing (v); swing.reset();
                swing.setTransport (tBpm, tPpq, tPlaying);          // a synced Loop comes in where the song is
            }
            else { spell.setParams (v + kFirstSpell); spell.reset(); spell.holdTriggers (kSettle); }
        }

        rvr::Dsp swing;
        spl::Dsp spell;
        double sr = 48000.0, tBpm = 120.0, tPpq = 0.0;
        bool tPlaying = false, primed = false;
        int mode = mSwing, from = -1, crossed = 0, fadeN = 960, late = 0, quietLeft = 0;
        std::array<float, (size_t) rvr::kNumParams> real {};
    };
}
