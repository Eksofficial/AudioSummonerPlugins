# Horizon: a sound falls into a black hole: time dilates (the sound slows for ever without quite stopping, its pitch falling or held), the highs close, echoes bend and ring on after the horizon, a disc of grains orbits, the sound erodes; live on the track as it plays (1.7.0), or on a kept sound that renders the full take, the fall only and the last echo only (Cantrip III, VST3, free)

set(SUMMONER_MIDI_IN_Horizon TRUE)   # a MIDI note can start the live fall (an effect that also takes MIDI, see docs/KIT.md)
summoner_add_plugin(Horizon Hrzn "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonLive.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonSettings.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HorizonParams.h
)

target_compile_definitions(Horizon PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_keep(Horizon)
