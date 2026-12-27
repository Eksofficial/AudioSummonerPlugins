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

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Blinkstep)
