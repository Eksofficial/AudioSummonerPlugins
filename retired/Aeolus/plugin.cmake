# Aeolus: a ten-band frequency shaper with two curves, Calm and Gale: the EQ morphs between them with how loud the sound is (Cantrip III, VST3)

summoner_add_plugin(Aeolus Aeol "Fx|EQ|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AeolusArt.h
)
