# Gauntlet 2.0: a rhythm run on your own track (VST3)

summoner_add_plugin(Gauntlet Gntl "Modulation|Delay|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletChart.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletLanes.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletRun.h
)
