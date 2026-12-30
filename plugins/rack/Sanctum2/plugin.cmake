# Sanctum 2: six results, one dial each, with a swappable card behind every dial (paid later, licence product 65; VST3).
# Its own plugin id, so projects made with the first Sanctum keep it. The window is flat and drawn in code; Assets/ holds only the cards'
# emblems (art/emblems.py, docs/SANCTUM2.md).

file(GLOB SANCTUM2_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png)
set(SANCTUM2_FONTS ${CMAKE_SOURCE_DIR}/Common/Fonts)
juce_add_binary_data(Sanctum2Assets HEADER_NAME Sanctum2Assets.h NAMESPACE Sanctum2Assets SOURCES ${SANCTUM2_ASSETS}
    ${SANCTUM2_FONTS}/CinzelBold.ttf ${SANCTUM2_FONTS}/IBMPlexSansCondensed-Medium.ttf ${SANCTUM2_FONTS}/IBMPlexSansCondensed-SemiBold.ttf)

summoner_add_plugin(Sanctum2 Snc2 "Fx|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Processor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Processor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Editor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Editor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Look.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Look.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Panel.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Panel.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Movement.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Movement.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Layout.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Dsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Laws.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Levels.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Moves.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Listen.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Params.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/Sanctum2Presets.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumModules.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumModules2.h
)
target_link_libraries(Sanctum2 PRIVATE Sanctum2Assets)

summoner_grimoire_rite(Sanctum2)
target_compile_definitions(Sanctum2 PUBLIC SK_NO_LIGHT=1)
