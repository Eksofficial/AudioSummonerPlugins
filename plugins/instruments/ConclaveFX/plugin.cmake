# Conclave FX: Conclave as an effect for a track, from the same source as the instrument (plugins/instruments/Conclave/Source, built here with
# CONCLAVE_FX=1). The track is a ninth layer, "Input": it can drive the ties and be driven by them, strike notes, and be recorded into a layer. MIDI is
# optional. Projects and presets are shared with Conclave. A change to Conclave/Source changes both: bump both VERSION files. VST3.
# In development: not yet listed in the root CMakeLists.txt or the workflows. Doc: docs/CONCLAVE.md.
set(SUMMONER_MIDI_IN_ConclaveFX TRUE)   # an effect that also takes MIDI (docs/KIT.md)
set(_conclave_dir ${CMAKE_CURRENT_LIST_DIR}/../Conclave)
file(GLOB _conclavefx_src CONFIGURE_DEPENDS ${_conclave_dir}/Source/*.h ${_conclave_dir}/Source/*.cpp)
summoner_add_plugin(ConclaveFX CncX "Modulation|Filter|Spatial" ${_conclavefx_src})
target_compile_definitions(ConclaveFX PUBLIC CONCLAVE_FX=1)
target_include_directories(ConclaveFX PRIVATE ${_conclave_dir}/Source ${_conclave_dir}/../Ashes/Source ${_conclave_dir}/../Gurdy/Source ${_conclave_dir}/../Forged/Source)
# IBM Plex Sans Condensed for words, IBM Plex Mono for numbers (SIL OFL, Common/Fonts/OFL-IBMPlex.txt), for this window only. The name <Plugin>Assets is what tools/screenshots links.
juce_add_binary_data(ConclaveFXAssets HEADER_NAME ConclaveFonts.h NAMESPACE ConclaveFonts
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Regular.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-SemiBold.ttf
            ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexMono-Medium.ttf)
target_link_libraries(ConclaveFX PRIVATE ConclaveFXAssets)
