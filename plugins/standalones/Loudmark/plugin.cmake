# Loudmark: loudness meter and auto-matcher (BS.1770-4 / EBU R128), mono to 7.1 (free)

summoner_version(Loudmark Loudmark_VERSION)

juce_add_plugin(Loudmark
    VERSION "${Loudmark_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Lmrk
    FORMATS VST3
    PRODUCT_NAME "Loudmark"
    PLUGIN_NAME "${SUMMONER_NAME_Loudmark}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer Mastering Dynamics
    DESCRIPTION "${SUMMONER_DESC_Loudmark}"
)

target_sources(Loudmark PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoudmarkProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoudmarkProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoudmarkEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoudmarkEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoudmarkDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/../Upmix71/Source/FabUI.h
)

target_compile_definitions(Loudmark PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Loudmark
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Loudmark PRIVATE "SK_PLUGIN_VERSION=\"${Loudmark_VERSION}\"")
