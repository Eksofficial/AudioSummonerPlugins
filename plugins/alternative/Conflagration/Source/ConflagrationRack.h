#pragma once

// Every Conflagration module, and the factory that makes one from its type name.

#include "ConflagrationModules.h"
#include "ConflagrationControl.h"
#include "ConflagrationTime.h"
#include "ConflagrationAudio.h"

namespace cfl
{
    inline std::unique_ptr<Module> makeModule (const std::string& type)
    {
        if (type == "input") return std::make_unique<InputModule>();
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
        return nullptr;
    }
    inline std::vector<std::string> moduleTypes()
    {
        return { "input", "out", "return", "filter", "drive", "tide", "hound", "bones", "relics", "candle", "morse", "beads", "vigil", "offering", "static" };
    }
}
