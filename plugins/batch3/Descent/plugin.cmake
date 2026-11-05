# Descent: a roguelite where the chain you build on the way down is the effect on your track (Batch III, VST3)

summoner_add_plugin(Descent Dscn "Modulation|Delay|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentGame.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DescentParams.h
)
