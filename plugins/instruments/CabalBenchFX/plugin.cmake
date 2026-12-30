# Cabal Bench FX: the bench as a track effect. Cabal's filters and effects one at a time on the track's audio, with 2 envelopes and 2 LFOs.
# A test tool, not for sale. Built from Cabal's own files (../Cabal/Source, CABAL_BENCH=1 CABAL_FX=1). VST3.
set(SUMMONER_NAME_CabalBenchFX "Cabal Bench FX - Test")
file(GLOB _bench_src CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../Cabal/Source/*.h ${CMAKE_CURRENT_LIST_DIR}/../Cabal/Source/*.cpp)
set(SUMMONER_MIDI_IN_CabalBenchFX TRUE)   # an effect that also takes MIDI
summoner_add_plugin(CabalBenchFX CbBx "Filter" ${_bench_src})
target_compile_definitions(CabalBenchFX PUBLIC CABAL_BENCH=1 CABAL_FX=1 CNC_IMPACT_AT_START=0)
target_include_directories(CabalBenchFX PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../Cabal/Source)
target_include_directories(CabalBenchFX PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Ashes/Source ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Gurdy/Source ${CMAKE_CURRENT_LIST_DIR}/../Forged/Source
    # the Delay's Stones characters are Hailstone's patterns (FxTime.h)
    ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Hailstone/Source
    # Impact plays these instruments' engines (ImpactEngine.h)
    ${CMAKE_CURRENT_LIST_DIR}/../Testudo/Source ${CMAKE_CURRENT_LIST_DIR}/../Caltrop/Source ${CMAKE_CURRENT_LIST_DIR}/../Palisade/Source ${CMAKE_CURRENT_LIST_DIR}/../Springald/Source ${CMAKE_CURRENT_LIST_DIR}/../Deadfall/Source
    # Dust's Horde speaks with Gnomicide's voice (GnomicideVoice.h)
    ${CMAKE_CURRENT_LIST_DIR}/../../cantrips/Gnomicide/Source
    # Whoosh is Reaver's engine
    ${CMAKE_CURRENT_LIST_DIR}/../../cantrips3/Reaver/Source)
juce_add_binary_data(CabalBenchFXAssets HEADER_NAME CabalFonts.h NAMESPACE CabalFonts
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Regular.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexSansCondensed-SemiBold.ttf
            ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Fonts/IBMPlexMono-Medium.ttf
            # the dark theme's lettering: Cormorant Garamond (SIL OFL, art/fonts/OFL.txt)
            ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/fonts/CormorantGaramond-SemiBold.ttf ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/fonts/CormorantGaramond-MediumItalic.ttf
            # the living machines on the front's cards (art/impact_machines.py)
            ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/impact_testudo.png ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/impact_caltrop.png ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/impact_palisade.png
            ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/impact_stones.png ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/impact_springald.png ${CMAKE_CURRENT_LIST_DIR}/../Cabal/art/impact_deadfall.png)
target_link_libraries(CabalBenchFX PRIVATE CabalBenchFXAssets)
