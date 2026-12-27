# Springald: a bolt thrower with four strings that shoots notes at a target. Bass lines, chord stabs and plucks: six kinds of string,
# ten chords, and a note that lasts as long as its bolt is in the air. The target is the pattern of the step sequencer (SkSteps.h, a note
# for each step). Kit instrument (SkInstrument.h) in a Rite window (SkRite.h); modelled in Blender (art/) and drawn from sprite sheets. VST3.

file(GLOB SPRINGALD_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png)
juce_add_binary_data(SpringaldAssets HEADER_NAME SpringaldAssets.h NAMESPACE SpringaldAssets SOURCES ${SPRINGALD_ASSETS})

summoner_add_instrument(Springald Sprg "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldMachine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldWaves.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SpringaldSprites.h
)
target_link_libraries(Springald PRIVATE SpringaldAssets)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Springald)
