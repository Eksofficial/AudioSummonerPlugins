cmake_minimum_required(VERSION 3.22)

# Statically link the MSVC runtime so the plugins don't need the
# Visual C++ Redistributable installed on the target machine.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(AudioPlugins VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# One line per plugin. To add a new plugin, create its folder with a
# plugin.cmake file and add a matching line here.
# ---------------------------------------------------------------------------
# Shared Grimoire UI style (must come before the plugins)
include(${CMAKE_CURRENT_SOURCE_DIR}/Common/common.cmake)

include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/QuickSolo71/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Upmix71/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Matterize/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Warband/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/DownmixCheck/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Masonry/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Pan71/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Hollow/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Apothecary/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/standalones/Scribe/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/batch1/Beastiary/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/batch1/Siegecraft/plugin.cmake)
# Batch II
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/batch2/Castbound/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/batch2/Loot/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/batch2/Lich/plugin.cmake)

# Batch III

# Batch IV
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/batch4/Liturgy/plugin.cmake)

# Cantrips (the small ones)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Gnomicide/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Mimic/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Bonecrawl/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/GoblinGate/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Bramble/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/SirLongbody/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Sieve/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Leyline/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips/Crema/plugin.cmake)

# Cantrips II (Rites: the ritual-circle frame, SkRite.h)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Corruption/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Congregation/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Ono/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Grindstone/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Tongues/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Ouroboros/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Farcall/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Changeling/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips2/Wayfarer/plugin.cmake)

# Cantrips III (game-audio design rites)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/BellOfSilence/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console2/Temper/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Reaver/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Starchaser/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Horizon/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Reach/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console/Prism/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console/Vane/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console/Chantry/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console/Chisel/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console/Nimbus/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console/Anvil/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console2/Warden/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console2/Fray/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console2/Thud/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/console2/Vault/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Throng/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Blinkstep/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Trim/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Scour/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Effigy/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Gradient/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Tank/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/cantrips3/Forsaken/plugin.cmake)

# Rack (Sanctum: the mixing rack)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/rack/Sanctum/plugin.cmake)

# Alternative (Conflux, Vessel, Exorcist, Herald, Masquerade, Coven, Aether, Revenant, Slumber, Atlas, Cataclysm, Orbit, Gallows, Conflagration, Puppeteer)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Conflux/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Vessel/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Exorcist/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Herald/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Masquerade/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Coven/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Aether/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Revenant/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Slumber/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Atlas/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Cataclysm/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Orbit/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Conflagration/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Biome/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Colosseum/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Hailstone/plugin.cmake)

include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/alternative/Puppeteer/plugin.cmake)

# Instruments (kit instrument layer, SkInstrument.h)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Gurdy/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Forged/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Pestilence/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Carrion/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Ashes/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/AshesFX/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Deadfall/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Caltrop/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Springald/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Testudo/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Palisade/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Cabal/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Acolyte/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/plugins/instruments/Deathwatch/plugin.cmake)
