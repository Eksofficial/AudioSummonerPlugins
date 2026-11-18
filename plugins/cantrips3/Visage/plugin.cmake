# Visage: your voice spoken through a worn object: helmet, mask, cage, statue, pipe, barrel or skull (Cantrip III, VST3)

summoner_add_plugin(Visage Vsge "Fx|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VisageArt.h
)
