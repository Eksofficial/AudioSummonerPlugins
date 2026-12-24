# Conclave: eight layers, eleven engines, and ties that let one layer drive another from the inside. Kit instrument (SkInstrument.h). VST3.
# In development: not yet listed in the root CMakeLists.txt or the workflows. Doc: docs/CONCLAVE.md.
file(GLOB _conclave_src CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Source/*.h ${CMAKE_CURRENT_LIST_DIR}/Source/*.cpp)
summoner_add_instrument(Conclave Cncv "Instrument|Synth" ${_conclave_src})
target_include_directories(Conclave PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../Ashes/Source ${CMAKE_CURRENT_LIST_DIR}/../Gurdy/Source ${CMAKE_CURRENT_LIST_DIR}/../Forged/Source)
# IBM Plex Sans Condensed for words, IBM Plex Mono for numbers (SIL OFL, Common/Fonts/OFL-IBMPlex.txt), for this window only. The name <Plugin>Assets is what tools/screenshots links.
juce_add_binary_data(ConclaveAssets HEADER_NAME ConclaveFonts.h NAMESPACE ConclaveFonts
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Regular.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-SemiBold.ttf
            ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexMono-Medium.ttf)
target_link_libraries(Conclave PRIVATE ConclaveAssets)
