# Prism: sixteen echoes you draw, throw (a falling stone) or cast (a recording's rhythm), with feedback, shatter and surfaces; Pillars console, VST3
# the 3D look: plates rendered in Blender (tools/console3d), in Assets/

file(GLOB PRISM_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(PrismAssets HEADER_NAME PrismAssets.h NAMESPACE PrismAssets SOURCES ${PRISM_ASSETS})

summoner_add_plugin(Prism Prsm "Fx|Delay"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismParams.h
)
target_link_libraries(Prism PRIVATE PrismAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Prism)
