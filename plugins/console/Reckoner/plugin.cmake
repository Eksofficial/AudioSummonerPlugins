# Reckoner: an EQ and a compressor with Carve (duck the bands another instance is using) and Learn (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB RECKONER_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(ReckonerAssets HEADER_NAME ReckonerAssets.h NAMESPACE ReckonerAssets SOURCES ${RECKONER_ASSETS})

summoner_add_plugin(Reckoner Rcnr "Fx|EQ"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerLink.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerLearn.h
)
target_link_libraries(Reckoner PRIVATE ReckonerAssets)
