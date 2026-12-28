# Conflux: a modular ritual of nineteen Invocations on a radial ring, with Omens, Bindings, Sigils, a clock and a master row (VST3)

summoner_add_plugin(Conflux Cnfx "Fx|Modulation|Delay|Reverb|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxPanels.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxPanels.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxFx.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxLook.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxCommon.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxClock.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxView.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxDivine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/InvCore.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/InvTime.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/InvMore.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxParamTable.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConfluxParams.h
)
