# Gurdy: a medieval groovebox, every sound synthesized (lute, hurdy-gurdy, reeds, recorder, horn, chant, bells, battle drums and
# foley, punch-in effects, a 16-step pattern that follows the host). Kit instrument (SkInstrument.h); engine ported from the browser
# prototype (reference/dsp.js) and checked against it (tests/reference.sh). VST3.

summoner_add_instrument(Gurdy Grdy "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyExport.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GurdyParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Gurdy PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Gurdy)
