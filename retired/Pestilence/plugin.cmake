# Pestilence: swarms for games and film. Up to four hundred small creatures (rats, flies, locusts, beetles, spiders, bats, maggots,
# moths) moving round the listener in 3D, every sound synthesized; the nearest 32 are full voices, the rest a shaped mass. Stereo,
# binaural, 5.1 / 7.1; a seamless loop, an Agitation ladder and one-shot actions exported for games. Kit instrument (SkInstrument.h). VST3.

summoner_add_instrument(Pestilence Pstl "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceKinds.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceCore.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PestilenceRender.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Pestilence PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Pestilence)
