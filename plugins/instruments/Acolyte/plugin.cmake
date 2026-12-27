# Acolyte: a phrase player that sends MIDI to Cabal, one style for each of its preset types (free, VST3)

set(SUMMONER_MIDI_OUT_Acolyte TRUE)
summoner_add_plugin(Acolyte Acly "Tools|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AcolyteMelodies.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Acolyte)
