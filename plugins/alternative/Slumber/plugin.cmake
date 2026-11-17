# Slumber: an ambience bed from any sound: a drone, a 5 s looper, a filter and resonator, a Tape / BBD / Digital echo, Freeze and Fog (Rite, VST3)

summoner_add_plugin(Slumber Slmb "Delay|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberArt.h
)
