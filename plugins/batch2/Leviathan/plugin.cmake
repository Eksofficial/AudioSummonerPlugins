# Leviathan: one sound below the surface, in a living sea (VST3)

summoner_add_plugin(Leviathan Lvth "Filter|Reverb|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeviathanProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeviathanProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeviathanEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeviathanEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeviathanDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeviathanParams.h
)
