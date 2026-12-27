# Caltrop: something struck, loose things lying on it and a lid on a press above them: snares, hi-hats, rolls and shakers, every one
# worked out from the motion of the machine. Kit instrument (SkInstrument.h) in a Rite window (SkRite.h) with the kit's step sequencer
# (SkSteps.h); the machine is modelled in Blender (art/) and drawn from sprite sheets (Assets/). VST3.

file(GLOB CALTROP_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png)
juce_add_binary_data(CaltropAssets HEADER_NAME CaltropAssets.h NAMESPACE CaltropAssets SOURCES ${CALTROP_ASSETS})

summoner_add_instrument(Caltrop Clrp "Instrument|Drum|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropMachine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropVolts.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CaltropSprites.h
)
target_link_libraries(Caltrop PRIVATE CaltropAssets)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Caltrop)
