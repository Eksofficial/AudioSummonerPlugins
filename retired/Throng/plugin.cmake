# Throng: any voice becomes a choir, a chant or a crowd: every person in the group gets a small timing of their own, a drifting detune, a voice size, a breath and a place in the room; de-esser and plosive softener before the copies, the group's level follows the voice, harmony by fixed intervals, a room, 5.1 / 7.1 placement (Cantrip III, VST3)

summoner_add_plugin(Throng Thro "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThrongProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThrongProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThrongEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThrongEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThrongDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThrongParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Throng PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look: cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_rite(Throng)
