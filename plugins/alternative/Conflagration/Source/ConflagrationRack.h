#pragma once

// Every Conflagration module, and the factory that makes one from its type name.

#include "ConflagrationModules.h"
#include "ConflagrationControl.h"
#include "ConflagrationTime.h"
#include "ConflagrationAudio.h"
#include "ConflagrationEngines.h"
#include "ConflagrationUtility.h"
#include "ConflagrationDynamics.h"
#include "ConflagrationSpace.h"
#include "ConflagrationSurround.h"
#include "ConflagrationCuts.h"
#include "ConflagrationLayer.h"

namespace cfl
{
    inline std::unique_ptr<Module> makeModule (const std::string& type)
    {
        if (type == "input") return std::make_unique<InputModule>();
        if (type == "noise") return std::make_unique<NoiseModule>();
        if (type == "tone") return std::make_unique<ToneModule>();
        if (type == "gutter") return std::make_unique<GutterModule>();
        if (type == "seize") return std::make_unique<SeizeModule>();
        if (type == "out") return std::make_unique<OutModule>();
        if (type == "return") return std::make_unique<ReturnModule>();
        if (type == "filter") return std::make_unique<FilterModule>();
        if (type == "drive") return std::make_unique<DriveModule>();
        if (type == "tide") return std::make_unique<TideModule>();
        if (type == "hound") return std::make_unique<HoundModule>();
        if (type == "bones") return std::make_unique<BonesModule>();
        if (type == "relics") return std::make_unique<RelicsModule>();
        if (type == "candle") return std::make_unique<CandleModule>();
        if (type == "morse") return std::make_unique<MorseModule>();
        if (type == "beads") return std::make_unique<BeadsModule>();
        if (type == "vigil") return std::make_unique<VigilModule>();
        if (type == "offering") return std::make_unique<OfferingModule>();
        if (type == "static") return std::make_unique<StaticModule>();
        if (type == "stair") return std::make_unique<StairModule>();
        if (type == "echo") return std::make_unique<EchoModule>();
        if (type == "reverb") return std::make_unique<ReverbModule>();
        if (type == "pitch") return std::make_unique<PitchModule>();
        if (type == "siren") return std::make_unique<SirenModule>();
        if (type == "ember") return std::make_unique<EmberModule>();
        if (type == "shroud") return std::make_unique<ShroudModule>();
        if (type == "gathering") return std::make_unique<GatheringModule>();
        if (type == "bell") return std::make_unique<BellModule>();
        if (type == "runes") return std::make_unique<RunesModule>();
        if (type == "sigil") return std::make_unique<SigilModule>();
        if (type == "altar") return std::make_unique<AltarModule>();
        if (type == "scythe") return std::make_unique<ScytheModule>();
        if (type == "scorch") return std::make_unique<ScorchModule>();
        if (type == "labyrinth") return std::make_unique<LabyrinthModule>();
        if (type == "mimic") return std::make_unique<MimicModule>();
        if (type == "canticle") return std::make_unique<CanticleModule>();
        if (type == "crypt") return std::make_unique<CryptModule>();
        if (type == "atten") return std::make_unique<AttenModule>();
        if (type == "invert") return std::make_unique<InvertModule>();
        if (type == "sunder") return std::make_unique<SunderModule>();
        if (type == "nave") return std::make_unique<NaveModule>();
        return nullptr;
    }
    inline std::vector<std::string> moduleTypes()
    {
        return { "input", "out", "return", "filter", "drive", "tide", "hound", "bones", "relics", "candle", "morse", "beads", "vigil", "offering", "static", "stair", "echo", "reverb", "pitch", "siren", "ember", "shroud", "gathering", "bell", "runes", "sigil", "altar", "scythe", "scorch", "labyrinth", "mimic", "canticle", "crypt", "gutter", "seize", "noise", "tone", "sunder", "atten", "invert", "nave" };
    }
}
