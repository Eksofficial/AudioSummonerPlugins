# Hearth: a tavern, village or camp ambience from a few seed sounds (VST3)

summoner_add_plugin(Hearth Hrth "Generator|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthParams.h
)
