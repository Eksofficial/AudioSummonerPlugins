# Conflux: a modular FX plugin of nine Invocations on a radial ring, with Omens, Bindings and Sigils (VST3)

summoner_add_plugin(Conflux Cnfx "Fx|Modulation|Delay|Reverb|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxParams.h
)
