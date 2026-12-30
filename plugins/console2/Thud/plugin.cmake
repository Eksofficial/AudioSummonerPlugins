# Thud: a low-end designer. A tuned thump (sine, triangle, square, pulse, super saw) under every hit, or a swell under a whoosh (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB THUD_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(ThudAssets HEADER_NAME ThudAssets.h NAMESPACE ThudAssets SOURCES ${THUD_ASSETS})

summoner_add_plugin(Thud Thud "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudPicture.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudGraph.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudSize.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudParams.h
)
target_link_libraries(Thud PRIVATE ThudAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Thud)
