# Conjure: a one-shot sound-effects instrument for game sound design (Instrument, VST3)

summoner_add_instrument(Conjure Cnjr "Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureRtpc.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureMod.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureRack.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureRune.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureEvolve.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureHum.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConjureRender.h
)
