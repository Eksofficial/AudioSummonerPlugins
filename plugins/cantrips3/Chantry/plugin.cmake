# Chantry: chorus, flanger, comb filter, choir and reverb on one Density axis, with lines you can tune to a scale (paid, VST3)

summoner_add_plugin(Chantry Chnt "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChantryParams.h
)
