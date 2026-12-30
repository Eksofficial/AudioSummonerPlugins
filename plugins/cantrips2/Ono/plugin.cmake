# ONO: creature roars, grunts and breath for games: pick the creature and the sound, get a set of takes (Cantrip II, VST3)

summoner_add_plugin(Ono OnoV "Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoVoice.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoThroat.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoTake.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoTalk.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OnoTongues.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Ono PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look: cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_rite(Ono)
