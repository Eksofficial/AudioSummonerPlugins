# Warden: a gate / expander, a de-esser and a true-peak limiter in one chain (paid, VST3)

summoner_add_plugin(Warden Wrdn "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WardenParams.h
)
