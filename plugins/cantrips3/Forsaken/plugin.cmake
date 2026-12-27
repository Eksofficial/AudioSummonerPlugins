# Forsaken: cuts a sound at any moment and gives it a deliberate ending made from its own last instant (a cancelled spell, reload, charge or engine), live or as files that line up with the source (Cantrip III, VST3, free)

set(SUMMONER_MIDI_IN_Forsaken TRUE)   # a MIDI note cancels (an effect that also takes MIDI, see docs/KIT.md)
summoner_add_plugin(Forsaken Fsak "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenVoice.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForsakenParams.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Forsaken)
