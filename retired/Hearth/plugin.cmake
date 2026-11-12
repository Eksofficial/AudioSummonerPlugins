# Hearth: an ambience bed and crowd maker that sits under your sound (VST3)

summoner_add_plugin(Hearth Hrth "Fx|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HearthParams.h
)
