# Deadfall: a weight on a spring, struck by a hammer, braked and shoved by magnets, over a floor it can land on: tuned kicks,
# 808 lines, bells and big impacts, every one worked out from the motion of the machine. Kit instrument (SkInstrument.h) in a Rite
# window (SkRite.h); the machine is modelled in Blender (art/) and drawn from sprite sheets (Assets/). VST3.

file(GLOB DEADFALL_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png)
juce_add_binary_data(DeadfallAssets HEADER_NAME DeadfallAssets.h NAMESPACE DeadfallAssets SOURCES ${DEADFALL_ASSETS})

summoner_add_instrument(Deadfall Dfal "Instrument|Drum|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallMachine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeadfallSprites.h
)
target_link_libraries(Deadfall PRIVATE DeadfallAssets)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Deadfall)
