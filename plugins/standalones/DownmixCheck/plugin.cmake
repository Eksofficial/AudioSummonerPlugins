# DownmixCheck: 8-in / 8-out 7.1 downmix checker with an LFE guard (free)

summoner_version(DownmixCheck DownmixCheck_VERSION)

juce_add_plugin(DownmixCheck
    VERSION "${DownmixCheck_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE DmxC
    FORMATS VST3
    PRODUCT_NAME "Downmix Check"
    PLUGIN_NAME "${SUMMONER_NAME_DownmixCheck}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer Up-Downmix Surround
    DESCRIPTION "${SUMMONER_DESC_DownmixCheck}"
)

target_sources(DownmixCheck PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/DownmixProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DownmixProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DownmixEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DownmixEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DownmixDsp.h
)

target_compile_definitions(DownmixCheck PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(DownmixCheck
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(DownmixCheck PRIVATE "SK_PLUGIN_VERSION=\"${DownmixCheck_VERSION}\"")
target_compile_definitions(DownmixCheck PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the parchment in Light; Dark keeps its colours
summoner_grimoire_stand(DownmixCheck)
