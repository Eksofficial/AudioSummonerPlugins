# Prism: a delay that can also be a crystallizer: reversed grains and a pitch that steps with every repeat, tempo sync, ping-pong, duck and freeze (wide Hand, VST3)
# 2.25: the 3D look (a test, off by default): plates rendered in Blender for the MAIN page, in Assets/ (made by prism_scene.py --plate)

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
