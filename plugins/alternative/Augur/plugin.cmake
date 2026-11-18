# Augur: one recording of an ambience becomes an ambience that never loops: it finds the one-off events in it and places them by rules (Rite, VST3)

summoner_add_plugin(Augur Augr "Fx|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurParams.h
)
