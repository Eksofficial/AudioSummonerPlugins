# Tank: a spring reverb you can kick, stretch, overheat and break: dispersive springs in a pan, with game exports (Cantrip III, VST3, free)

set(SUMMONER_MIDI_IN_Tank TRUE)   # a MIDI note kicks the tank (an effect that also takes MIDI, see docs/KIT.md)
summoner_add_plugin(Tank Tank "Fx|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TankParams.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Tank)
