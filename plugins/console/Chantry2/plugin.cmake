# Chantry 2: four effects in a row, ten to choose from (reverb, shimmer, echo, stutter, grains, dirt, strings, choir, sweep, filter); Pillars, VST3.
# Its own plugin id, so projects made with the first Chantry keep it.
# the 3D look: plates rendered in Blender (tools/console3d), in Assets/

file(GLOB CHANTRY2_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
if(CHANTRY2_ASSETS)
    juce_add_binary_data(Chantry2Assets HEADER_NAME Chantry2Assets.h NAMESPACE Chantry2Assets SOURCES ${CHANTRY2_ASSETS})
endif()

summoner_add_plugin(Chantry2 Chn2 "Fx|Modulation|Delay|Reverb|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryFx.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryDice.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryPresets.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryUse.h
)
if(CHANTRY2_ASSETS)
    target_link_libraries(Chantry2 PRIVATE Chantry2Assets)
    target_compile_definitions(Chantry2 PRIVATE CHANTRY2_PLATES=1)
endif()

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Chantry2)
