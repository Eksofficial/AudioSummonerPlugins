# Carrion: creature bodies in motion, every sound a physical model (wing strokes pushing air through membrane and
# feather, claws and chitin in contact with stone, wood, bone, metal and earth, scales sliding on the ground, bone that
# cracks and creaks, wet flesh), with fly-bys and orbits around the listener, a short Hall, and stereo / 5.1 / 7.1
# output. Sixteen pads of up to four layers, loops while held, and an export card that renders variations, seamless
# loops and Size or Effort ladders. Kit instrument (SkInstrument.h). VST3.

summoner_add_instrument(Carrion Crrn "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionModels.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionWings.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionBank.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionCore.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CarrionRender.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Carrion PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Carrion)
