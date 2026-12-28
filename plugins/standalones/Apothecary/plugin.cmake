# Apothecary: mix doctor, surround bus chain, spec master and four macros, mono to 7.1 (free)

summoner_version(Apothecary Apothecary_VERSION)

juce_add_plugin(Apothecary
    VERSION "${Apothecary_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Apth
    FORMATS VST3
    PRODUCT_NAME "Apothecary"
    PLUGIN_NAME "${SUMMONER_NAME_Apothecary}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Mastering Dynamics Analyzer
    DESCRIPTION "${SUMMONER_DESC_Apothecary}"
)

target_sources(Apothecary PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryWindow.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryWindow.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ApothecaryVerdict.h
    ${CMAKE_CURRENT_LIST_DIR}/../Upmix71/Source/FabUI.h
)

target_compile_definitions(Apothecary PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Apothecary
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Apothecary PRIVATE "SK_PLUGIN_VERSION=\"${Apothecary_VERSION}\"")

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Apothecary PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the grimoire parchment in Light
summoner_grimoire_window(Apothecary)
