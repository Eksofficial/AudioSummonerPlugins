# Warband: one vocal becomes an army (VST3)

juce_add_binary_data(WarbandData SOURCES
    ${CMAKE_CURRENT_LIST_DIR}/Resources/Cinzel-Bold.ttf
)

summoner_version(Warband Warband_VERSION)

juce_add_plugin(Warband
    VERSION "${Warband_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Wrbd
    FORMATS VST3
    PRODUCT_NAME "Warband"
    PLUGIN_NAME "${SUMMONER_NAME_Warband}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx "Pitch Shift" Spatial
    DESCRIPTION "${SUMMONER_DESC_Warband}"
)

target_sources(Warband PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandUI.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WarbandParams.h
)

target_compile_definitions(Warband PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    GRIMOIRE_LIGHT=1
)

target_link_libraries(Warband
    PRIVATE
        WarbandData
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Warband PRIVATE "SK_PLUGIN_VERSION=\"${Warband_VERSION}\"")

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the parchment in Light; Dark keeps its colours
summoner_grimoire_stand(Warband)
