# Colosseum: an action maker for game sound. Choose an action (a hero's light attack, a charged spell, a roll), drop your own
# files into its containers (Foley, voice, whoosh, impact, reaction, tail...) and it performs the whole sequence on the frame
# you name, new every time; it exports variations as files. Kit instrument (SkInstrument.h). VST3.

summoner_add_instrument(Colosseum Clsm "Instrument|Sampler"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumPlan.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumBank.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumStandins.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ColosseumRender.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Colosseum PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Colosseum)
