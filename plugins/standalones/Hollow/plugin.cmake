# Hollow: geometry-driven late-reverb tail, the companion of Masonry (2-in / 8-out, free)

summoner_version(Hollow Hollow_VERSION)

juce_add_plugin(Hollow
    VERSION "${Hollow_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Hllw
    FORMATS VST3
    PRODUCT_NAME "Hollow"
    PLUGIN_NAME "${SUMMONER_NAME_Hollow}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Spatial
    DESCRIPTION "${SUMMONER_DESC_Hollow}"
)

target_sources(Hollow PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/HollowProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HollowProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HollowEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HollowEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HollowDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RoomFiles.h
    ${CMAKE_CURRENT_LIST_DIR}/../Upmix71/Source/FabUI.h
)

# HollowDsp.h includes "SkRoom.h" directly, so the kit folder itself must be on the include path
# (AudioSummonerCommon only exposes Common/Source, where kit headers are "SummonerKit/...").
target_include_directories(Hollow PRIVATE ${CMAKE_SOURCE_DIR}/Common/Source/SummonerKit)

target_compile_definitions(Hollow PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Hollow
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Hollow PRIVATE "SK_PLUGIN_VERSION=\"${Hollow_VERSION}\"")

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Hollow PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the grimoire parchment in Light
summoner_grimoire_window(Hollow)
