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

include(${CMAKE_CURRENT_SOURCE_DIR}/QuickSolo71/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Upmix71/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Matterize/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Warband/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Beastiary/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Siegecraft/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Haunt/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Incant/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Hearth/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Weathercaller/plugin.cmake)
# Batch II
include(${CMAKE_CURRENT_SOURCE_DIR}/Gauntlet/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Castbound/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Leviathan/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Loot/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Lich/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Portal/plugin.cmake)

# Batch III
include(${CMAKE_CURRENT_SOURCE_DIR}/Descent/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Legion/plugin.cmake)

# Cantrips (the small ones)
include(${CMAKE_CURRENT_SOURCE_DIR}/Gnomicide/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Mimic/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Bonecrawl/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/ItsComing/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/GoblinGate/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Bramble/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Polymorph/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/SirLongbody/plugin.cmake)

# Cantrips II (Rites: the ritual-circle frame, SkRite.h)
include(${CMAKE_CURRENT_SOURCE_DIR}/Corruption/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Congregation/plugin.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/Ono/plugin.cmake)
