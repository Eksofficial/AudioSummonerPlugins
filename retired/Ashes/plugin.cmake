# Ashes: a Harmor-style resynth instrument. Drop up to two sounds (pages A and B, 30 s each); Ashes reads them (partials, a
# 32-band spectrum, the pitch, single-cycle tables) and plays them back from MIDI by one of four methods: Gilded (additive,
# 96 partials and band noise; speech stays clear), Tapestry (resonators at the note's harmonics), Voice (a carrier through
# the sound's bands, a vocoder) and Pages (wavetables cut from the sound). Blend morphs A into B; paint on the pages to cut
# or raise parts of the sound. 16 voices or mono with glide. Afterimage (0.6.0) turns what it plays into snapshots of up to 33 tones that
# smear and echo; the same source is the effect Ashes FX (../AshesFX). Kit instrument (SkInstrument.h). VST3.

summoner_add_instrument(Ashes Ashe "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesImage.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AshesParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Ashes PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Ashes)
