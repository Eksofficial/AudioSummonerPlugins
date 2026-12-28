# Masonry: early reflections from room geometry, plus a Slapback mode (2-in / 8-out, free)

summoner_version(Masonry Masonry_VERSION)

juce_add_plugin(Masonry
    VERSION "${Masonry_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Msnr
    FORMATS VST3
    PRODUCT_NAME "Masonry"
    PLUGIN_NAME "${SUMMONER_NAME_Masonry}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb Delay Spatial
    DESCRIPTION "${SUMMONER_DESC_Masonry}"
)

target_sources(Masonry PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasonryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/../Hollow/Source/RoomFiles.h
    ${CMAKE_CURRENT_LIST_DIR}/../Upmix71/Source/FabUI.h
)

target_compile_definitions(Masonry PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Masonry
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Masonry PRIVATE "SK_PLUGIN_VERSION=\"${Masonry_VERSION}\"")

# MasonryDsp.h includes "SkRoom.h" directly (as Hollow's does), so the kit folder must be on the include path.
target_include_directories(Masonry PRIVATE ${CMAKE_SOURCE_DIR}/Common/Source/SummonerKit)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Masonry PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the grimoire parchment in Light
summoner_grimoire_window(Masonry)
