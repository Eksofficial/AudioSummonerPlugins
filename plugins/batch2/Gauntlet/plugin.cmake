# Gauntlet: a chain of four effects, each a small ritual you play (VST3)

summoner_add_plugin(Gauntlet Gntl "Modulation|Delay|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletGameKit.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletGames.h
)
