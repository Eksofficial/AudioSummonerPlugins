# RETIRED 2026-12-26 (not built; to bring it back, fix the paths below: they assume plugins/instruments/CabalFX).
# Cabal FX: Cabal as an effect for a track, from the same source as the instrument (plugins/instruments/Cabal/Source, built here with
# CABAL_FX=1). The track is a ninth layer, "Input": it can drive the ties and be driven by them, strike notes, and be recorded into a layer. MIDI is
# optional. Projects and presets are shared with Cabal. A change to Cabal/Source changes both: bump both VERSION files. VST3.
# Doc: docs/CABAL.md.
set(SUMMONER_MIDI_IN_CabalFX TRUE)   # an effect that also takes MIDI (docs/KIT.md)
set(_cabal_dir ${CMAKE_CURRENT_LIST_DIR}/../Cabal)
file(GLOB _cabalfx_src CONFIGURE_DEPENDS ${_cabal_dir}/Source/*.h ${_cabal_dir}/Source/*.cpp)
summoner_add_plugin(CabalFX CblX "Modulation|Filter|Spatial" ${_cabalfx_src})
target_compile_definitions(CabalFX PUBLIC CABAL_FX=1)
target_include_directories(CabalFX PRIVATE ${_cabal_dir}/Source ${_cabal_dir}/../../../retired/Ashes/Source ${_cabal_dir}/../../../retired/Gurdy/Source ${_cabal_dir}/../Forged/Source)
# IBM Plex Sans Condensed for words, IBM Plex Mono for numbers (SIL OFL, Common/Fonts/OFL-IBMPlex.txt), for this window only. The name <Plugin>Assets is what tools/screenshots links.
juce_add_binary_data(CabalFXAssets HEADER_NAME CabalFonts.h NAMESPACE CabalFonts
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Regular.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-SemiBold.ttf
            ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexMono-Medium.ttf)
target_link_libraries(CabalFX PRIVATE CabalFXAssets)
