# Nimbus: a real-time granular processor with a built-in reverb, after Clouds and Beads (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB NIMBUS_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(NimbusAssets HEADER_NAME NimbusAssets.h NAMESPACE NimbusAssets SOURCES ${NIMBUS_ASSETS})

summoner_add_plugin(Nimbus Nmbs "Fx|Delay"
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusParams.h
)
target_link_libraries(Nimbus PRIVATE NimbusAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Nimbus)
