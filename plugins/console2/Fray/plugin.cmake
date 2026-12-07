# Fray: distortion, saturation and tremolo in one chain, 24 drive modes and 13 tremolo modes (paid, VST3)

summoner_add_plugin(Fray Fray "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FrayParams.h
)
