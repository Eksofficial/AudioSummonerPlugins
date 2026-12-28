# Atlas: a scene of rooms, doors and sound sources, with a listener who walks a timed path: the way a game engine places and hears sound (VST3)

summoner_add_plugin(Atlas Atls "Spatial|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasGeo.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasAir.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AtlasParams.h
    ${CMAKE_CURRENT_LIST_DIR}/../../standalones/Hollow/Source/HollowDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/../../standalones/Upmix71/Source/FabUI.h
)

# light mode (docs/design-system/light-skin.md): the standalones' Dark | Light switch
target_compile_definitions(Atlas PUBLIC GRIMOIRE_LIGHT=1 GRIMOIRE_SWITCH=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the grimoire parchment in Light
summoner_grimoire_window(Atlas)
