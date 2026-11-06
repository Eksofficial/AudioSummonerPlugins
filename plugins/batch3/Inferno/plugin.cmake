# Inferno: nine circles of processing, one descent (Batch III, VST3)

summoner_add_plugin(Inferno Infr "Distortion|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/InfernoProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/InfernoProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/InfernoEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/InfernoEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/InfernoDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/InfernoParams.h
)
