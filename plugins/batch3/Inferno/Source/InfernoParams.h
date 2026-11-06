#pragma once

// Inferno parameter table, presets, help and the Italian text table.
// Nine circles of processing. DESCENT: the circles stack, each one on top of the last, and Depth
// is how far down you have gone. ABYSS: all nine run side by side and Depth tilts the blend from
// the shallow circles to the deep ones.
//
// Language: the Grimoire style is English; the Classic style is Italian. Names in this file are
// English; italian() gives the Classic text for any of them (the kit asks for it when it paints).

#include "SkParams.h"
#include <cstring>

namespace inf
{
    constexpr int kCircles = 9;
    constexpr int kModSlots = 8;

    enum ParamIndex
    {
        pMode, pDepth, pFall, pTorment, pMix, pOutput, pCeiling, pSync,
        pLfo1, pLfo2,                      // the two LFO rates
        pWireOut,                          // Spell: which nodes feed the output (bit 0 = the input, bit n = circle n)
        pWireIn0,                          // Spell: which nodes feed circle i (pWireIn0 .. + 8), same bits
        pModSrc0 = pWireIn0 + kCircles,    // eight modulation slots: source, target, amount
        pModDst0 = pModSrc0 + kModSlots,
        pModAmt0 = pModDst0 + kModSlots,
        pOn0     = pModAmt0 + kModSlots,   // nine on/off toggles  (pOn0 .. pOn0 + 8)
        pLvl0    = pOn0 + kCircles,        // nine levels          (pLvl0 .. pLvl0 + 8)
        kNumParams = pLvl0 + kCircles
    };

    constexpr int pOn      (int i) { return pOn0 + i; }
    constexpr int pLvl     (int i) { return pLvl0 + i; }
    constexpr int pWireIn  (int i) { return pWireIn0 + i; }
    constexpr int pModSrc  (int k) { return pModSrc0 + k; }
    constexpr int pModDst  (int k) { return pModDst0 + k; }
    constexpr int pModAmt  (int k) { return pModAmt0 + k; }

    enum Circle { cLimbo = 0, cLust, cGluttony, cGreed, cWrath, cHeresy, cViolence, cFraud, cTreachery };

    inline const char* const kModes[] = { "Descent", "Abyss", "Spell" };
    // Modulation: six sources (Off first) and five targets. An amount of 100 % moves a target by half its range.
    inline const char* const kModSources[] = { "Off", "LFO 1", "LFO 2", "Env", "Rand", "Beat", "Hit" };
    inline const char* const kModDests[]   = { "Depth", "Torment", "Mix", "Output", "Levels" };
    constexpr int kModSrcCount = 6, kModDstCount = 5;
    // Tempo Sync: Greed's gate, Violence's stutter and Fraud's glitches lock to the host tempo.
    // Free = their own random timing. The value is the length of one cycle (beats).
    inline const char* const kSyncs[] = { "Free", "1/2", "1/4", "1/8", "1/16" };
    inline constexpr double kSyncBeats[] = { 0.0, 2.0, 1.0, 0.5, 0.25 };
    inline const char* const kCircleNames[kCircles] = { "Limbo", "Lust", "Gluttony", "Greed", "Wrath", "Heresy", "Violence", "Fraud", "Treachery" };

    // Param names must be string literals that live for ever; these do.
    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",         kModes, 0),
        sk::cont   ("depth",    "Depth",        0.0f, 9.0f, 0.01f, 3.0f, 2, "circles"),
        sk::cont   ("fall",     "Fall Time",    0.02f, 20.0f, 0.01f, 0.5f, 2, "s", 1.0f),
        sk::cont   ("torment",  "Torment",      0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("sync",     "Tempo Sync",   kSyncs, 0),
        sk::cont   ("lfo1",     "LFO 1 Rate",   0.02f, 20.0f, 0.01f, 0.25f, 2, "Hz", 1.0f),
        sk::cont   ("lfo2",     "LFO 2 Rate",   0.02f, 20.0f, 0.01f, 0.7f, 2, "Hz", 1.0f),
        sk::cont   ("wireout",  "Wire Out",     0.0f, 1023.0f, 1.0f, 512.0f, 0, ""),
        sk::cont   ("wire1", "Wire Limbo", 0.0f, 1023.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("wire2", "Wire Lust", 0.0f, 1023.0f, 1.0f, 2.0f, 0, ""),
        sk::cont   ("wire3", "Wire Gluttony", 0.0f, 1023.0f, 1.0f, 4.0f, 0, ""),
        sk::cont   ("wire4", "Wire Greed", 0.0f, 1023.0f, 1.0f, 8.0f, 0, ""),
        sk::cont   ("wire5", "Wire Wrath", 0.0f, 1023.0f, 1.0f, 16.0f, 0, ""),
        sk::cont   ("wire6", "Wire Heresy", 0.0f, 1023.0f, 1.0f, 32.0f, 0, ""),
        sk::cont   ("wire7", "Wire Violence", 0.0f, 1023.0f, 1.0f, 64.0f, 0, ""),
        sk::cont   ("wire8", "Wire Fraud", 0.0f, 1023.0f, 1.0f, 128.0f, 0, ""),
        sk::cont   ("wire9", "Wire Treachery", 0.0f, 1023.0f, 1.0f, 256.0f, 0, ""),
        sk::choice ("msrc1", "Mod 1 Source", kModSources, 0),
        sk::choice ("msrc2", "Mod 2 Source", kModSources, 0),
        sk::choice ("msrc3", "Mod 3 Source", kModSources, 0),
        sk::choice ("msrc4", "Mod 4 Source", kModSources, 0),
        sk::choice ("msrc5", "Mod 5 Source", kModSources, 0),
        sk::choice ("msrc6", "Mod 6 Source", kModSources, 0),
        sk::choice ("msrc7", "Mod 7 Source", kModSources, 0),
        sk::choice ("msrc8", "Mod 8 Source", kModSources, 0),
        sk::choice ("mdst1", "Mod 1 Target", kModDests, 0),
        sk::choice ("mdst2", "Mod 2 Target", kModDests, 0),
        sk::choice ("mdst3", "Mod 3 Target", kModDests, 0),
        sk::choice ("mdst4", "Mod 4 Target", kModDests, 0),
        sk::choice ("mdst5", "Mod 5 Target", kModDests, 0),
        sk::choice ("mdst6", "Mod 6 Target", kModDests, 0),
        sk::choice ("mdst7", "Mod 7 Target", kModDests, 0),
        sk::choice ("mdst8", "Mod 8 Target", kModDests, 0),
        sk::cont   ("mamt1", "Mod 1 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt2", "Mod 2 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt3", "Mod 3 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt4", "Mod 4 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt5", "Mod 5 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt6", "Mod 6 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt7", "Mod 7 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("mamt8", "Mod 8 Amount", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("on1", "Limbo",     true), sk::toggle ("on2", "Lust",     true), sk::toggle ("on3", "Gluttony",  true),
        sk::toggle ("on4", "Greed",     true), sk::toggle ("on5", "Wrath",    true), sk::toggle ("on6", "Heresy",    true),
        sk::toggle ("on7", "Violence",  true), sk::toggle ("on8", "Fraud",    true), sk::toggle ("on9", "Treachery", true),

        sk::cont ("lvl1", "Limbo Level",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("lvl2", "Lust Level",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("lvl3", "Gluttony Level",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("lvl4", "Greed Level",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("lvl5", "Wrath Level",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("lvl6", "Heresy Level",    0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("lvl7", "Violence Level",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"), sk::cont ("lvl8", "Fraud Level",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("lvl9", "Treachery Level", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };

    //==========================================================================
    // Presets: only what they change. Helpers keep the circle lists short.
    namespace pre
    {
        using V = std::vector<std::pair<int, float>>;
        // only the circles in the mask stay on (bit i = circle i)
        inline V only (unsigned mask) { V v; for (int i = 0; i < kCircles; ++i) if (! (mask & (1u << i))) v.push_back ({ pOn (i), 0.0f }); return v; }
        inline V join (V a, const V& b) { a.insert (a.end(), b.begin(), b.end()); return a; }
        // Spell: the lines between nodes (0 = the input, 1..9 = the circles from Limbo to Treachery, 10 = the output)
        inline V wiring (std::initializer_list<std::pair<int, int>> edges)
        {
            int in[kCircles] = {}, out = 0;
            for (auto e : edges)
            {
                if (e.second == 10) out |= 1 << e.first;
                else if (e.second >= 1 && e.second <= kCircles) in[e.second - 1] |= 1 << e.first;
            }
            V v { { pMode, 2.0f }, { pWireOut, (float) out } };
            for (int i = 0; i < kCircles; ++i) v.push_back ({ pWireIn (i), (float) in[i] });
            return v;
        }
        // a modulation slot: source 1..6 (LFO 1, LFO 2, Env, Rand, Beat, Hit), target 0..4 (Depth, Torment, Mix, Output, Levels), amount in %
        inline V mod (int slot, int src, int dst, float amount)
        {
            return { { pModSrc (slot), (float) src }, { pModDst (slot), (float) dst }, { pModAmt (slot), amount } };
        }
    }

    inline const std::vector<sk::Preset>& presets()
    {
        using namespace pre;
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Vestibule",          { { pDepth, 1.2f }, { pTorment, 20 } } },
            { "Limbo",              join (only (1u << cLimbo), { { pDepth, 1.0f }, { pTorment, 30 } }) },
            { "Carnal Winds",       join (only (1u << cLust), { { pDepth, 2.0f }, { pTorment, 55 } }) },
            { "Glutton's Feast",    join (only (1u << cGluttony), { { pDepth, 3.0f }, { pTorment, 40 } }) },
            { "The Hoard",          join (only (1u << cGreed), { { pDepth, 4.0f }, { pTorment, 60 } }) },
            { "Wrath Bus",          join (only (1u << cWrath), { { pDepth, 5.0f }, { pTorment, 70 } }) },
            { "Heretic Tomb",       join (only (1u << cHeresy), { { pDepth, 6.0f }, { pTorment, 45 } }) },
            { "Violent Rings",      join (only (1u << cViolence), { { pDepth, 7.0f }, { pTorment, 65 } }) },
            { "Malebolge",          join (only (1u << cFraud), { { pDepth, 8.0f }, { pTorment, 75 }, { pMix, 80 } }) },
            { "Cocytus",            join (only (1u << cTreachery), { { pDepth, 9.0f }, { pTorment, 30 }, { pMix, 85 } }) },
            { "Gentle Fall",        { { pDepth, 3.5f }, { pFall, 4.0f }, { pTorment, 25 }, { pMix, 70 } } },
            { "Full Fall",          { { pDepth, 9.0f }, { pFall, 2.0f }, { pTorment, 60 }, { pMix, 75 } } },
            { "Pit of Sinners",     { { pDepth, 7.0f }, { pTorment, 90 }, { pMix, 65 }, { pOutput, -2 } } },
            { "Dante's Walk",       { { pDepth, 9.0f }, { pFall, 20.0f }, { pTorment, 45 }, { pMix, 80 } } },
            // abyss: nine rooms side by side
            { "Nine Rooms",         { { pMode, 1 }, { pDepth, 4.5f }, { pTorment, 40 }, { pMix, 60 } } },
            { "Upper Rooms",        { { pMode, 1 }, { pDepth, 1.0f }, { pTorment, 30 }, { pMix, 60 } } },
            { "Lower Rooms",        { { pMode, 1 }, { pDepth, 8.0f }, { pTorment, 50 }, { pMix, 60 } } },
            { "Abyss Choir",        join (only ((1u << cLimbo) | (1u << cLust) | (1u << cHeresy) | (1u << cTreachery)), { { pMode, 1 }, { pDepth, 5.0f }, { pTorment, 35 }, { pMix, 70 } }) },
            { "Dirty Rooms",        join (only ((1u << cGluttony) | (1u << cWrath) | (1u << cViolence) | (1u << cFraud)), { { pMode, 1 }, { pDepth, 6.0f }, { pTorment, 70 }, { pMix, 55 } }) },
            // spell: draw the route yourself (every circle open at Depth 9)
            { "Fireball",           join (wiring ({ { 0, 5 }, { 5, 7 }, { 7, 3 }, { 3, 10 }, { 5, 6 }, { 6, 10 } }), { { pDepth, 9.0f }, { pTorment, 60 }, { pMix, 80 } }) },
            { "Hex of Hoarding",    join (wiring ({ { 0, 4 }, { 4, 8 }, { 8, 10 }, { 4, 9 }, { 9, 10 } }), { { pDepth, 9.0f }, { pTorment, 55 }, { pMix, 85 } }) },
            { "Siren's Call",       join (wiring ({ { 0, 2 }, { 2, 6 }, { 6, 1 }, { 1, 9 }, { 9, 10 }, { 2, 10 } }), { { pDepth, 9.0f }, { pTorment, 40 }, { pMix, 75 } }) },
            { "Echo Loop",          join (wiring ({ { 0, 8 }, { 8, 2 }, { 2, 8 }, { 2, 10 } }), { { pDepth, 9.0f }, { pTorment, 35 }, { pMix, 70 } }) },
            { "Twin Pits",          join (wiring ({ { 0, 5 }, { 5, 10 }, { 0, 9 }, { 9, 10 } }), { { pDepth, 9.0f }, { pTorment, 50 }, { pMix, 80 } }) },
            { "Full Coven",         join (wiring ({ { 0, 1 }, { 0, 2 }, { 0, 3 }, { 0, 4 }, { 0, 5 }, { 0, 6 }, { 0, 7 }, { 0, 8 }, { 0, 9 },
                                                    { 1, 10 }, { 2, 10 }, { 3, 10 }, { 4, 10 }, { 5, 10 }, { 6, 10 }, { 7, 10 }, { 8, 10 }, { 9, 10 } }),
                                         { { pDepth, 9.0f }, { pTorment, 60 }, { pMix, 60 } }) },
            // modulation
            { "Slow Descent",       join (mod (0, 1, 0, 60), { { pLfo1, 0.08f }, { pDepth, 4.5f }, { pFall, 1.5f }, { pMix, 80 } }) },
            { "Restless Pit",       join (join (mod (0, 4, 1, 80), mod (1, 2, 0, 40)), { { pDepth, 5.0f }, { pLfo2, 0.4f }, { pMix, 85 } }) },
            { "Plunge on the Beat", join (join (mod (0, 5, 0, 70), mod (1, 6, 2, -35)), { { pDepth, 5.0f }, { pFall, 0.05f }, { pMix, 85 } }) },
            { "Wrath Answers",      join (join (mod (0, 3, 0, 60), mod (1, 6, 1, 70)), { { pDepth, 3.0f }, { pTorment, 30 }, { pMix, 90 } }) },
        };
        return p;
    }

    //==========================================================================
    // Help: one line per parameter, Grimoire (English) and Classic (Italian).
    inline const char* const kCircleHelp[kCircles] =
    {
        "Limbo: the sound goes dull and distant, in a pale reverb. Nothing happens; it just sounds far away.",
        "Lust: lush chorus, a slow tremolo and warm saturation.",
        "Gluttony: heavy compression and growing gain until the sound is bloated.",
        "Greed: a gate that hoards the sound, then dumps it in bursts.",
        "Wrath: fuzz and bit-crush, with extra spikes on every hit.",
        "Heresy: a burning-tomb comb filter, a detuned and an octave-down double, split across the stereo field.",
        "Violence: three rings: a ring modulator, a hard clipper and a stuttering gate.",
        "Fraud: ten tiny delays panned at random and glitches that repeat the last moment, so nothing is what it seems.",
        "Treachery: a frozen, ever-longer reverb under a low-pass that slowly closes. Ice."
    };
    inline const char* const kCircleHelpIt[kCircles] =
    {
        "Limbo: il suono diventa opaco e lontano, in un pallido riverbero. Non succede nulla: suona solo lontano.",
        "Lussuria: chorus morbido, un tremolo lento e saturazione calda.",
        "Gola: compressione pesante e guadagno crescente finché il suono si gonfia.",
        "Avarizia: un gate che accumula il suono e poi lo scarica a raffiche.",
        "Ira: fuzz e bit-crush, con picchi in più a ogni colpo.",
        "Eresia: un filtro a pettine da tomba infuocata, un raddoppio scordato e uno un'ottava sotto, divisi nello stereo.",
        "Violenza: tre anelli: un modulatore ad anello, un clipper duro e un gate balbettante.",
        "Frode: dieci piccoli ritardi con pan casuale e glitch che ripetono l'ultimo istante: niente è come sembra.",
        "Tradimento: un riverbero congelato e sempre più lungo sotto un passa-basso che si chiude piano. Ghiaccio."
    };

    inline const char* help (int p, bool italian)
    {
        if (p == pWireOut || (p >= pWireIn0 && p < pWireIn0 + kCircles))
            return italian ? "Incanto: quali nodi alimentano questo (si disegna nella vista INCANTO della mappa)."
                           : "Spell: which nodes feed this one (draw them on the map's SPELL view).";
        if (p >= pModSrc0 && p < pModSrc0 + kModSlots)
            return italian ? "Modulazione: la sorgente di questo collegamento (si disegna nella vista MOD della mappa)."
                           : "Modulation: this routing's source (draw it on the map's MOD view).";
        if (p >= pModDst0 && p < pModDst0 + kModSlots)
            return italian ? "Modulazione: il bersaglio di questo collegamento." : "Modulation: this routing's target.";
        if (p >= pModAmt0 && p < pModAmt0 + kModSlots)
            return italian ? "Quanto la sorgente sposta il bersaglio: 100% lo muove di metà della sua escursione, negativo lo inverte."
                           : "How far the source moves the target: 100 % moves it by half its range, negative inverts it.";
        if (p >= pOn0 && p < pOn0 + kCircles)
        {
            return italian ? kCircleHelpIt[p - pOn0] : kCircleHelp[p - pOn0];
        }
        if (p >= pLvl0 && p < pLvl0 + kCircles)
            return italian ? "Quanto di questo cerchio si sente: nella Discesa è l'intensità dello stadio, nell'Abisso è il suo volume."
                           : "How much of this circle you hear: in Descent the strength of the stage, in Abyss its volume.";
        switch (p)
        {
            case pMode:    return italian ? "Discesa: i nove cerchi si sommano uno sull'altro, e la Profondità dice fin dove sei sceso. Abisso: tutti e nove suonano in parallelo, e la Profondità sposta il bilanciamento dai cerchi alti a quelli bassi. Incanto: disegni tu il percorso tra i cerchi (vista INCANTO della mappa), e la Profondità apre i cerchi uno dopo l'altro."
                                          : "Descent: the nine circles stack, one on top of the last, and Depth is how far down you are. Abyss: all nine run side by side and Depth tilts the blend from the upper circles to the lower ones. Spell: you draw the route between the circles (the map's SPELL view) and Depth opens the circles one after another.";
            case pDepth:   return italian ? "Quanto sei sceso, da 0 (superficie) a 9 (Cocito). Automatizzala. Trascina la mappa per muoverla."
                                          : "How far down you are, from 0 (the surface) to 9 (Cocytus). Automate it. Drag the map to move it.";
            case pFall:    return italian ? "Quanto ci mette la Profondità a raggiungere un nuovo valore: la caduta è senza scatti."
                                          : "How long Depth takes to reach a new value, so the fall is click-free.";
            case pTorment: return italian ? "Quanto i cerchi si agitano: modulazione, casualità e cattiveria in ogni stadio."
                                          : "How restless the circles are: modulation, randomness and spite in every stage.";
            case pSync:    return italian ? "Aggancia al tempo del host il gate di Avarizia, il balbettio di Violenza e i glitch di Frode. Libero: tempi casuali propri. Il valore è la lunghezza di un ciclo."
                                          : "Locks Greed's gate, Violence's stutter and Fraud's glitches to the host tempo. Free: their own random timing. The value is the length of one cycle.";
            case pLfo1:    return italian ? "Velocità dell'LFO 1 (sinusoide)." : "LFO 1 rate (a sine).";
            case pLfo2:    return italian ? "Velocità dell'LFO 2 (triangolo)." : "LFO 2 rate (a triangle).";
            case pMix:     return italian ? "Secco e processato." : "Dry against processed.";
            case pOutput:  return italian ? "Livello di uscita." : "Output level.";
            case pCeiling: return italian ? "Livello massimo di uscita (limiter con look-ahead)." : "Maximum output level (look-ahead limiter).";
            default:       return "";
        }
    }

    //==========================================================================
    // Classic style text. English in, Italian out (nullptr when there is none).
    struct Pair { const char* en; const char* it; };

    inline const Pair kItalian[] =
    {
        // controls
        { "Mode", "Modo" }, { "Descent", "Discesa" }, { "Abyss", "Abisso" }, { "Depth", "Profondità" }, { "Fall Time", "Tempo di Caduta" }, { "Tempo Sync", "Sincronia al Tempo" }, { "Free", "Libero" }, { "TEMPO", "TEMPO" },
        { "Torment", "Tormento" }, { "Mix", "Mix" }, { "Output", "Uscita" }, { "Ceiling", "Soffitto" },
        { "circles", "cerchi" },
        // circles
        { "Limbo", "Limbo" }, { "Lust", "Lussuria" }, { "Gluttony", "Gola" }, { "Greed", "Avarizia" }, { "Wrath", "Ira" },
        { "Heresy", "Eresia" }, { "Violence", "Violenza" }, { "Fraud", "Frode" }, { "Treachery", "Tradimento" },
        { "Limbo Level", "Limbo Liv." }, { "Lust Level", "Lussuria Liv." }, { "Gluttony Level", "Gola Liv." }, { "Greed Level", "Avarizia Liv." },
        { "Wrath Level", "Ira Liv." }, { "Heresy Level", "Eresia Liv." }, { "Violence Level", "Violenza Liv." }, { "Fraud Level", "Frode Liv." },
        { "Treachery Level", "Tradim. Liv." },
        // pages, headings, buttons, footer
        { "DESCENT", "DISCESA" }, { "CIRCLES", "CERCHI" }, { "LEVELS", "LIVELLI" }, { "OUTPUT", "USCITA" },
        { "THE FALL", "LA CADUTA" }, { "THE NINE CIRCLES", "I NOVE CERCHI" }, { "HOW MUCH OF EACH", "QUANTO DI OGNUNO" }, { "OUTPUT & RENDERING", "USCITA E RENDER" },
        { "Lock Randomness (repeatable)", "Blocca il Caso (ripetibile)" }, { "RESEED", "NUOVO SEME" },
        { "MODE", "MODO" }, { "DEPTH", "PROFONDITÀ" }, { "CIRCLE", "CERCHIO" }, { "SURFACE", "SUPERFICIE" },
        { "Fall", "Caduta" },
        // spell and modulation
        { "Spell", "Incanto" }, { "PIT", "FOSSA" }, { "SPELL", "INCANTO" }, { "MOD", "MOD" },
        { "EDIT AS SPELL", "MODIFICA COME INCANTO" }, { "CLEAR WIRES", "SCOLLEGA TUTTO" }, { "CLEAR MOD", "SVUOTA MOD" },
        { "MODULATION", "MODULAZIONE" }, { "ROUTINGS", "COLLEGAMENTI" }, { "LFOS", "LFO" },
        { "LFO 1 Rate", "Velocità LFO 1" }, { "LFO 2 Rate", "Velocità LFO 2" },
        { "Off", "Spento" }, { "Env", "Inv" }, { "Rand", "Caso" }, { "Beat", "Batt" }, { "Hit", "Colpo" }, { "Levels", "Livelli" },
        { "empty", "vuoto" }, { "IN", "ENTR" }, { "OUT", "USC" },
        // presets
        { "Fireball", "Palla di Fuoco" }, { "Hex of Hoarding", "Malia dell'Accumulo" }, { "Siren's Call", "Canto della Sirena" },
        { "Echo Loop", "Anello d'Eco" }, { "Twin Pits", "Fosse Gemelle" }, { "Full Coven", "Congrega Completa" },
        { "Slow Descent", "Discesa Lenta" }, { "Restless Pit", "Fossa Inquieta" }, { "Plunge on the Beat", "Tuffo sul Battito" }, { "Wrath Answers", "L'Ira Risponde" },
        { "Init", "Iniziale" }, { "Vestibule", "Vestibolo" }, { "Carnal Winds", "Venti Carnali" }, { "Glutton's Feast", "Banchetto del Goloso" },
        { "The Hoard", "Il Tesoro" }, { "Wrath Bus", "Bus dell'Ira" }, { "Heretic Tomb", "Tomba Eretica" }, { "Violent Rings", "Anelli Violenti" },
        { "Malebolge", "Malebolge" }, { "Cocytus", "Cocito" }, { "Gentle Fall", "Caduta Dolce" }, { "Full Fall", "Caduta Totale" },
        { "Pit of Sinners", "Fossa dei Dannati" }, { "Dante's Walk", "Il Cammino di Dante" }, { "Nine Rooms", "Nove Stanze" },
        { "Upper Rooms", "Stanze Alte" }, { "Lower Rooms", "Stanze Basse" }, { "Abyss Choir", "Coro dell'Abisso" }, { "Dirty Rooms", "Stanze Sporche" },
    };

    inline const char* italian (const char* en)
    {
        for (const auto& p : kItalian)
            if (std::strcmp (p.en, en) == 0) return p.it;
        return nullptr;
    }
}
