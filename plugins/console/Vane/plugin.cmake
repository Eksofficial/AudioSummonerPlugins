# Vane: a surround filter: Conflagration's Filter (OTA, Ladder, Comb, Formant) on every channel, a cutoff for each speaker, Orbit (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB VANE_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(VaneAssets HEADER_NAME VaneAssets.h NAMESPACE VaneAssets SOURCES ${VANE_ASSETS})

summoner_add_plugin(Vane Vane "Fx|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneParams.h
)
target_link_libraries(Vane PRIVATE VaneAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Vane)
