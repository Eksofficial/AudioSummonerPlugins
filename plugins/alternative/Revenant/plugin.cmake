# Revenant: a reversed-reverb swell before every phrase, with a look-ahead that works in playback and a file render (Rite, VST3)

summoner_add_plugin(Revenant Rvnt "Reverb|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/RevenantProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/RevenantProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RevenantEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/RevenantEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RevenantDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RevenantParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Revenant PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look: cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_rite(Revenant)
