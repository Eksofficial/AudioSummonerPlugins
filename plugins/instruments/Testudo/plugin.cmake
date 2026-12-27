# Testudo: five shields in a wall, one to twelve hands that strike them together, as a crowd or in order, and a roof that falls shut:
# claps, toms and cymbals. Kit instrument (SkInstrument.h) in a Rite window (SkRite.h) with the kit's step sequencer (SkSteps.h);
# the machine is modelled in Blender (art/) and drawn from sprite sheets (Assets/). VST3.

file(GLOB TESTUDO_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png)
juce_add_binary_data(TestudoAssets HEADER_NAME TestudoAssets.h NAMESPACE TestudoAssets SOURCES ${TESTUDO_ASSETS})

summoner_add_instrument(Testudo Tstd "Instrument|Drum|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoMachine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TestudoSprites.h
)
target_link_libraries(Testudo PRIVATE TestudoAssets)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Testudo)
