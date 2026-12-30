# Cabal: eight layers, eleven engines, and ties that let one layer drive another from the inside. Kit instrument (SkInstrument.h). VST3.
# Doc: docs/CABAL.md.
file(GLOB _cabal_src CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Source/*.h ${CMAKE_CURRENT_LIST_DIR}/Source/*.cpp)
summoner_add_instrument(Cabal Cbal "Instrument|Synth" ${_cabal_src})
target_include_directories(Cabal PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Ashes/Source ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Gurdy/Source ${CMAKE_CURRENT_LIST_DIR}/../Forged/Source
    # the Delay's Stones characters are Hailstone's patterns (FxTime.h)
    ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Hailstone/Source
    # Impact plays these instruments' engines (ImpactEngine.h)
    ${CMAKE_CURRENT_LIST_DIR}/../Testudo/Source ${CMAKE_CURRENT_LIST_DIR}/../Caltrop/Source ${CMAKE_CURRENT_LIST_DIR}/../Palisade/Source ${CMAKE_CURRENT_LIST_DIR}/../Springald/Source ${CMAKE_CURRENT_LIST_DIR}/../Deadfall/Source
    # Dust's Horde speaks with Gnomicide's voice (GnomicideVoice.h)
    ${CMAKE_CURRENT_LIST_DIR}/../../cantrips/Gnomicide/Source
    # Whoosh is Reaver's engine
    ${CMAKE_CURRENT_LIST_DIR}/../../cantrips3/Reaver/Source)
# IBM Plex Sans Condensed for words, IBM Plex Mono for numbers (SIL OFL, Common/Fonts/OFL-IBMPlex.txt), for this window only. The name <Plugin>Assets is what tools/screenshots links.
juce_add_binary_data(CabalAssets HEADER_NAME CabalFonts.h NAMESPACE CabalFonts
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Regular.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-SemiBold.ttf
            ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexMono-Medium.ttf
            # the dark theme's lettering: Cormorant Garamond (SIL OFL, art/fonts/OFL.txt)
            ${CMAKE_CURRENT_LIST_DIR}/art/fonts/CormorantGaramond-SemiBold.ttf ${CMAKE_CURRENT_LIST_DIR}/art/fonts/CormorantGaramond-MediumItalic.ttf
            # the living machines on the front's cards (art/impact_machines.py)
            ${CMAKE_CURRENT_LIST_DIR}/art/impact_testudo.png ${CMAKE_CURRENT_LIST_DIR}/art/impact_caltrop.png ${CMAKE_CURRENT_LIST_DIR}/art/impact_palisade.png
            ${CMAKE_CURRENT_LIST_DIR}/art/impact_stones.png ${CMAKE_CURRENT_LIST_DIR}/art/impact_springald.png ${CMAKE_CURRENT_LIST_DIR}/art/impact_deadfall.png)
target_link_libraries(Cabal PRIVATE CabalAssets)
