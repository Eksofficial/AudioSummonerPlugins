# Forged: cinematic hits, swings, braams and risers, every one a physical model (strikers and bodies solved per sample,
# vortex shedding in air, lip-driven brass bores), with a drive-into-texture delay pair after the Lyra-8 FX, a Hall,
# and stereo / 5.1 / 7.1 output. Sixteen pads of up to four layers. Kit instrument (SkInstrument.h). VST3.

summoner_add_instrument(Forged Frgd "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedModels.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedBank.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedCore.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ForgedRender.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Forged PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Forged)
