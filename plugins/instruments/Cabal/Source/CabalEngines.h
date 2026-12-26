#pragma once

// Cabal: one engine object by its type.
#include "CabalSpirit.h"
#include "SpiritRelic.h"
#include "SpiritCodex.h"
#include "SpiritDust.h"
#include "SpiritIron.h"
#include "SpiritStrings.h"
#include "SpiritBreath.h"
#include "SpiritChoir.h"
#include "SpiritFlame.h"
#include "SpiritIdol.h"
#include "SpiritWitness.h"
#include "SpiritLegion.h"
#include "SpiritGeiger.h"
#include "SpiritNoise.h"

namespace cnc
{
    inline std::unique_ptr<Spirit> makeSpirit (int engine)
    {
        switch (engine)
        {
            case eRelic:   return std::make_unique<SpiritRelic>();
            case eCodex:   return std::make_unique<SpiritCodex>();
            case eDust:    return std::make_unique<SpiritDust>();
            case eIron:    return std::make_unique<SpiritIron>();
            case eStrings: return std::make_unique<SpiritStrings>();
            case eBreath:  return std::make_unique<SpiritBreath>();
            case eChoir:   return std::make_unique<SpiritChoir>();
            case eFlame:   return std::make_unique<SpiritFlame>();
            case eIdol:    return std::make_unique<SpiritIdol>();
            case eWitness: return std::make_unique<SpiritWitness>();
            case eLegion: return std::make_unique<SpiritLegion>();
            case eGeiger:  return std::make_unique<SpiritGeiger>();
            case eNoise:   return std::make_unique<SpiritNoise>();
            default:       return nullptr;
        }
    }
}
