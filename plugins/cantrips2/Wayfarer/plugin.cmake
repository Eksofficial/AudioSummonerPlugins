# Wayfarer: a footstep generator for games and film (Cantrip II, VST3)

summoner_add_plugin(Wayfarer Wayf "Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WayfarerParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Wayfarer PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look: cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_rite(Wayfarer)
