# QuickSolo71: 8-in / 8-out channel solo utility

summoner_version(QuickSolo71 QuickSolo71_VERSION)

juce_add_plugin(QuickSolo71
    VERSION "${QuickSolo71_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Qs71
    FORMATS VST3
    PRODUCT_NAME "QuickSolo71"
    PLUGIN_NAME "${SUMMONER_NAME_QuickSolo71}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools Surround
    DESCRIPTION "${SUMMONER_DESC_QuickSolo71}"
)

target_sources(QuickSolo71 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PluginEditor.h
)

target_compile_definitions(QuickSolo71 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(QuickSolo71
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(QuickSolo71 PRIVATE "SK_PLUGIN_VERSION=\"${QuickSolo71_VERSION}\"")
target_compile_definitions(QuickSolo71 PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the parchment in Light; Dark keeps its colours
summoner_grimoire_stand(QuickSolo71)
