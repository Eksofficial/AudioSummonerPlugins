# MasonryB: early reflections from room geometry, plus a Slapback mode (2-in / 8-out, free)

summoner_version(MasonryB MasonryB_VERSION)

juce_add_plugin(MasonryB
    VERSION "${MasonryB_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE MasB
    FORMATS VST3
    PRODUCT_NAME "MasonryB"
    PLUGIN_NAME "${SUMMONER_NAME_MasonryB}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Delay Spatial
    DESCRIPTION "${SUMMONER_DESC_MasonryB}"
)

target_sources(MasonryB PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/../HollowB/Source/RoomFiles.h
    ${CMAKE_CURRENT_LIST_DIR}/../../standalones/Upmix71/Source/FabUI.h
)

target_compile_definitions(MasonryB PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(MasonryB
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(MasonryB PRIVATE "SK_PLUGIN_VERSION=\"${MasonryB_VERSION}\"")
