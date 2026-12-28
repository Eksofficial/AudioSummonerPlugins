# Anvil: a multiband transient shaper with a saturator in every band (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB ANVIL_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(AnvilAssets HEADER_NAME AnvilAssets.h NAMESPACE AnvilAssets SOURCES ${ANVIL_ASSETS})

summoner_add_plugin(Anvil Anvl "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilParams.h
)
target_link_libraries(Anvil PRIVATE AnvilAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Anvil)
