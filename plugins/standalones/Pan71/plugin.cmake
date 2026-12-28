# Pan71: angle-based 7.1 panner with motion (mono or stereo in / 8-out, free)

summoner_version(Pan71 Pan71_VERSION)

juce_add_plugin(Pan71
    VERSION "${Pan71_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Pn71
    FORMATS VST3
    PRODUCT_NAME "Pan71"
    PLUGIN_NAME "${SUMMONER_NAME_Pan71}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Spatial Surround
    DESCRIPTION "${SUMMONER_DESC_Pan71}"
)

target_sources(Pan71 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/PanProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PanProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PanEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PanEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PanDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PanFlyby.h
    ${CMAKE_CURRENT_LIST_DIR}/../Upmix71/Source/FabUI.h
)

target_compile_definitions(Pan71 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Pan71
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Pan71 PRIVATE "SK_PLUGIN_VERSION=\"${Pan71_VERSION}\"")

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Pan71 PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the grimoire parchment in Light
summoner_grimoire_window(Pan71)
