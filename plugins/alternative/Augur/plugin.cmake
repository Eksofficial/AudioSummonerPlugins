# Augur: a room-tone filler: it learns a room's quiet sound and tops the floor back up in the gaps dialogue edits leave (Rite, VST3)

summoner_add_plugin(Augur Augr "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AugurParams.h
)
