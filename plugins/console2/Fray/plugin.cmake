# Fray: distortion, saturation and tremolo in one chain, 24 drive modes and 13 tremolo modes (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB FRAY_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(FrayAssets HEADER_NAME FrayAssets.h NAMESPACE FrayAssets SOURCES ${FRAY_ASSETS})

summoner_add_plugin(Fray Fray "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayParams.h
)
target_link_libraries(Fray PRIVATE FrayAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Fray)
