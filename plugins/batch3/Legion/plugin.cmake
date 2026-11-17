# Legion: one sound becomes a spatial army of up to 32 copies (VST3)

summoner_add_plugin(Legion Lgon "Spatial|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LegionFolder.h
)
