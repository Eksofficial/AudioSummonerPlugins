# Forge-fire: a three-band, three-layer (attack, pump, sustain) splitter with an effect on each of the six parts, starting with a modal metal bank (Cantrip III, VST3)

summoner_add_plugin(ForgeFire Ffir "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgeFireArt.h
)
