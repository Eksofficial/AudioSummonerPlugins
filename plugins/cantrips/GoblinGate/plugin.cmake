# Goblin Gate: capture a sound, crank the gate, drag it back out tape-pitched (Cantrip, VST3)

summoner_add_plugin(GoblinGate Gbgt "Pitch Shift"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GoblinGateProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GoblinGateProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GoblinGateEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GoblinGateEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GoblinGateDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GoblinGateParams.h
)

target_compile_definitions(GoblinGate PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_cantrip(GoblinGate)
