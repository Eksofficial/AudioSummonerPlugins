# Temper: a three-band transient shaper on a differential envelope (no threshold): Attack and Sustain per band, Delta listen, stem export (Cantrip III, VST3)

summoner_add_plugin(Temper Tmpr "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperArt.h
)
