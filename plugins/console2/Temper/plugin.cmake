# Temper: a spectral splitter (after Bitwig's Spectral Suite): Transient, Freq, Loud and Harmonic Split, per-stream gain, pan, mute and solo, each stream exported as a file (Grand Hand, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page (MAIN for each mode), in Assets/ (tools/console3d)

file(GLOB TEMPER_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(TemperAssets HEADER_NAME TemperAssets.h NAMESPACE TemperAssets SOURCES ${TEMPER_ASSETS})

summoner_add_plugin(Temper Tmpr "Fx|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperParams.h
)
target_link_libraries(Temper PRIVATE TemperAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Temper)
