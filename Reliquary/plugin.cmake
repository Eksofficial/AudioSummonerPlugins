# Reliquary: your sound strikes an old relic (VST3)

summoner_add_plugin(Reliquary Rlqy Fx
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReliquaryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReliquaryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReliquaryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReliquaryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReliquaryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReliquaryParams.h
)
