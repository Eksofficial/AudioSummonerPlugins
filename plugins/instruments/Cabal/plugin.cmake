# Cabal: eight layers, eleven engines, and ties that let one layer drive another from the inside. Kit instrument (SkInstrument.h). VST3.
# Doc: docs/CABAL.md.
file(GLOB _cabal_src CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Source/*.h ${CMAKE_CURRENT_LIST_DIR}/Source/*.cpp)
summoner_add_instrument(Cabal Cbal "Instrument|Synth" ${_cabal_src})
target_include_directories(Cabal PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../Ashes/Source ${CMAKE_CURRENT_LIST_DIR}/../Gurdy/Source ${CMAKE_CURRENT_LIST_DIR}/../Forged/Source
    # Impact plays these instruments' engines (ImpactEngine.h)
    ${CMAKE_CURRENT_LIST_DIR}/../Testudo/Source ${CMAKE_CURRENT_LIST_DIR}/../Caltrop/Source ${CMAKE_CURRENT_LIST_DIR}/../Palisade/Source ${CMAKE_CURRENT_LIST_DIR}/../Springald/Source ${CMAKE_CURRENT_LIST_DIR}/../Deadfall/Source)
# IBM Plex Sans Condensed for words, IBM Plex Mono for numbers (SIL OFL, Common/Fonts/OFL-IBMPlex.txt), for this window only. The name <Plugin>Assets is what tools/screenshots links.
juce_add_binary_data(CabalAssets HEADER_NAME CabalFonts.h NAMESPACE CabalFonts
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Regular.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-SemiBold.ttf
            ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexMono-Medium.ttf)
target_link_libraries(Cabal PRIVATE CabalAssets)
