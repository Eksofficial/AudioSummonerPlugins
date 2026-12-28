# Liturgy: a cold machine voice, intoned on a root note, for games and film (Cantrip II, VST3)

summoner_add_plugin(Liturgy Ltgy "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/LiturgyProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LiturgyProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LiturgyEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LiturgyEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LiturgyDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LiturgyParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Liturgy PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Liturgy)
