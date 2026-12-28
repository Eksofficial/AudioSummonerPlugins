# Chisel: an EQ and a compressor with Carve (duck the bands another instance is using) and Learn (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB CHISEL_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(ChiselAssets HEADER_NAME ChiselAssets.h NAMESPACE ChiselAssets SOURCES ${CHISEL_ASSETS})

summoner_add_plugin(Chisel Rcnr "Fx|EQ"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselLink.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselRoom.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChiselLearn.h
)
target_link_libraries(Chisel PRIVATE ChiselAssets)
