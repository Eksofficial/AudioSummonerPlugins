# Blinkstep: a playback buffer that fails (skips, tape drags, dropped data, corruption) from one Damage dial, every jump thrown round the listener, with game takes (Cantrip III, VST3, free)

set(SUMMONER_MIDI_IN_Blinkstep TRUE)   # a held note glitches (an effect that also takes MIDI, see docs/KIT.md)
summoner_add_plugin(Blinkstep Blnk "Modulation|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BlinkstepParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Blinkstep PUBLIC SK_LIGHT_PARCHMENT=1)
