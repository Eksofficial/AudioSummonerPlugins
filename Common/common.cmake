# Shared code for all Audio Summoner plugins: the Grimoire UI style
# (fonts and drawing helpers). Plugins link AudioSummonerCommon.

juce_add_binary_data(AudioSummonerFonts
    HEADER_NAME GrimoireFonts.h
    NAMESPACE GrimoireFonts
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/IMFellEnglishSC.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/IMFellEnglishItalic.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/SpectralRegular.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/SpectralMedium.ttf
)

add_library(AudioSummonerCommon INTERFACE)
target_include_directories(AudioSummonerCommon INTERFACE ${CMAKE_CURRENT_LIST_DIR}/Source)
target_link_libraries(AudioSummonerCommon INTERFACE AudioSummonerFonts)
