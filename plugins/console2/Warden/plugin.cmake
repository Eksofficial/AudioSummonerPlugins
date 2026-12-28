# Warden: a gate / expander, a de-esser and a true-peak limiter in one chain (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB WARDEN_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(WardenAssets HEADER_NAME WardenAssets.h NAMESPACE WardenAssets SOURCES ${WARDEN_ASSETS})

summoner_add_plugin(Warden Wrdn "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenLimiter.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenParams.h
)
target_link_libraries(Warden PRIVATE WardenAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Warden)
