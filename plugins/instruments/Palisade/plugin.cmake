# Palisade: eight stakes in one rail, tuned hand percussion of six materials (hide, wood, iron, bamboo, tongues and circuits), and stones that
# jump along them. Kit instrument (SkInstrument.h) in a Rite window (SkRite.h) with the kit's step sequencer (SkSteps.h); the machine is
# modelled in Blender (art/) and drawn from sprite sheets (Assets/). VST3.

file(GLOB PALISADE_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png)
juce_add_binary_data(PalisadeAssets HEADER_NAME PalisadeAssets.h NAMESPACE PalisadeAssets SOURCES ${PALISADE_ASSETS})

summoner_add_instrument(Palisade Plsd "Instrument|Drum|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeStake.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeRow.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeStones.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeYard.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PalisadeSprites.h
)
target_link_libraries(Palisade PRIVATE PalisadeAssets)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Palisade)
