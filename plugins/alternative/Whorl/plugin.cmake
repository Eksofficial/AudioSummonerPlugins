# Whorl: a stereo multi-effect with a lot of built-in modulation (delay, reverb, pitch, mod, texture, colour, Freeze, a modulation matrix) (wide Hand, VST3)

summoner_add_plugin(Whorl Whrl "Delay|Reverb|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlParams.h
)
