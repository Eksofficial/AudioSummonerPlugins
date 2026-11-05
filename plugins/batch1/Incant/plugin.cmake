# Incant: a spoken voice becomes a sorcerer's voice (VST3)

summoner_add_plugin(Incant Inct "Pitch Shift|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/IncantProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/IncantProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/IncantEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/IncantEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/IncantDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/IncantParams.h
)
