# Cataclysm: one dial that makes any sound heavier: it hears what the sound lacks and adds a low thump from its hits, an octave under its note or more of its own lows, for the same loudness; sessions made with 2.x play on the 2.x engine; VST3

summoner_add_plugin(Cataclysm Ctcl "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmHeavy.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmClassic.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmClassicDsp.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Cataclysm)
