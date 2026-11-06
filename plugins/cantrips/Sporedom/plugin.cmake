# Sporedom: a mushroom village that grows while audio plays; its buildings are the effect chain (Cantrip, VST3)

summoner_add_plugin(Sporedom Spdm "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomSim.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomArt.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SporedomParams.h
)
