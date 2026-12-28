# Scribe: UCS file renamer and exporter (free). Renames copies of WAV files to UCS names; records what passes through it.

summoner_version(Scribe Scribe_VERSION)

juce_add_plugin(Scribe
    VERSION "${Scribe_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Scrb
    FORMATS VST3
    PRODUCT_NAME "Scribe"
    PLUGIN_NAME "${SUMMONER_NAME_Scribe}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools
    DESCRIPTION "${SUMMONER_DESC_Scribe}"
)

target_sources(Scribe PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScribeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScribeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScribeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScribeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScribeName.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScribeWav.h
)

target_compile_definitions(Scribe PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Scribe
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Scribe PRIVATE "SK_PLUGIN_VERSION=\"${Scribe_VERSION}\"")

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Scribe PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the grimoire parchment in Light
summoner_grimoire_window(Scribe)
