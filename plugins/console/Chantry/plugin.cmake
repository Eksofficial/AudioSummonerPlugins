# Chantry: chorus, flanger, comb filter, choir and reverb on one Density axis, with lines you can tune to a scale (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB CHANTRY_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(ChantryAssets HEADER_NAME ChantryAssets.h NAMESPACE ChantryAssets SOURCES ${CHANTRY_ASSETS})

summoner_add_plugin(Chantry Chnt "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryParams.h
)
target_link_libraries(Chantry PRIVATE ChantryAssets)
