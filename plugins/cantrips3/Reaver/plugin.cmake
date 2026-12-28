# Reaver: your own sound swung past you (Swing), or cast as a spell (Spell, Castbound until 2.5.0) (VST3)

summoner_add_plugin(Reaver Reav "Spatial|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpellEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpellEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverLook.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverModes.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpellDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpellParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Reaver PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Reaver)
