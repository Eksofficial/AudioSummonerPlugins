# Gradient: two to five sounds in order of intensity (engine idle to redline, small to big fire) become a set of loops of one exact length, phase-locked and levelled, that crossfade in Wwise or FMOD without beating or dips; makes the missing steps between them (Cantrip III, VST3)

summoner_add_plugin(Gradient Grdn "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientBuild.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientNotes.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GradientParams.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Gradient)
