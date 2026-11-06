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

    enum ParamIndex
    {
        pMode, pDepth, pFall, pTorment, pMix, pOutput, pCeiling, pSync,
        pOn0,                              // nine on/off toggles  (pOn0 .. pOn0 + 8)
        pLvl0 = pOn0 + kCircles,           // nine levels          (pLvl0 .. pLvl0 + 8)
        kNumParams = pLvl0 + kCircles
    };

    constexpr int pOn  (int i) { return pOn0 + i; }
    constexpr int pLvl (int i) { return pLvl0 + i; }

    enum Circle { cLimbo = 0, cLust, cGluttony, cGreed, cWrath, cHeresy, cViolence, cFraud, cTreachery };

    inline const char* const kModes[] = { "Descent", "Abyss" };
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
        if (p >= pOn0 && p < pOn0 + kCircles)
        {
            return italian ? kCircleHelpIt[p - pOn0] : kCircleHelp[p - pOn0];
        }
        if (p >= pLvl0 && p < pLvl0 + kCircles)
            return italian ? "Quanto di questo cerchio si sente: nella Discesa è l'intensità dello stadio, nell'Abisso è il suo volume."
                           : "How much of this circle you hear: in Descent the strength of the stage, in Abyss its volume.";
        switch (p)
        {
            case pMode:    return italian ? "Discesa: i nove cerchi si sommano uno sull'altro, e la Profondità dice fin dove sei sceso. Abisso: tutti e nove suonano in parallelo, e la Profondità sposta il bilanciamento dai cerchi alti a quelli bassi."
                                          : "Descent: the nine circles stack, one on top of the last, and Depth is how far down you are. Abyss: all nine run side by side and Depth tilts the blend from the upper circles to the lower ones.";
            case pDepth:   return italian ? "Quanto sei sceso, da 0 (superficie) a 9 (Cocito). Automatizzala. Trascina la mappa per muoverla."
                                          : "How far down you are, from 0 (the surface) to 9 (Cocytus). Automate it. Drag the map to move it.";
            case pFall:    return italian ? "Quanto ci mette la Profondità a raggiungere un nuovo valore: la caduta è senza scatti."
                                          : "How long Depth takes to reach a new value, so the fall is click-free.";
            case pTorment: return italian ? "Quanto i cerchi si agitano: modulazione, casualità e cattiveria in ogni stadio."
                                          : "How restless the circles are: modulation, randomness and spite in every stage.";
            case pSync:    return italian ? "Aggancia al tempo del host il gate di Avarizia, il balbettio di Violenza e i glitch di Frode. Libero: tempi casuali propri. Il valore è la lunghezza di un ciclo."
                                          : "Locks Greed's gate, Violence's stutter and Fraud's glitches to the host tempo. Free: their own random timing. The value is the length of one cycle.";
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
        // presets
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
