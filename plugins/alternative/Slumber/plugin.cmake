# Slumber: an ambience bed from any sound: a drone, a 5 s looper, a filter and resonator, a Tape / BBD / Digital echo, Freeze and Fog, then Whorl as a second stage (wide Hand, VST3)

summoner_add_plugin(Slumber Slmb "Delay|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberArt.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Slumber PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Slumber)
