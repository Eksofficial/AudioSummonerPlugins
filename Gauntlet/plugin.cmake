# Gauntlet: a chain of four mini-game effects (VST3)

summoner_add_plugin(Gauntlet Gntl Delay
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GauntletParams.h
)
