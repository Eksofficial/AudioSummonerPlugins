# Upmix71: 2-in / 8-out stereo to 7.1 upmixer

summoner_version(Upmix71 Upmix71_VERSION)

juce_add_plugin(Upmix71
    VERSION "${Upmix71_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Up71
    FORMATS VST3
    PRODUCT_NAME "Upmix71"
    PLUGIN_NAME "${SUMMONER_NAME_Upmix71}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Up-Downmix Surround Spatial
    DESCRIPTION "${SUMMONER_DESC_Upmix71}"
)

target_sources(Upmix71 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/UpmixProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/UpmixProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/UpmixEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/UpmixEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FabUI.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BedDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/UpmixLaw.h
)

target_compile_definitions(Upmix71 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Upmix71
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# Canopy mode shares the retired Canopy plugin's engine (plain C++, kept in retired/Canopy) and the kit headers it includes
target_include_directories(Upmix71 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../../retired/Canopy/Source
    ${CMAKE_CURRENT_LIST_DIR}/../../../Common/Source/SummonerKit)

# the version shown in the editor (Brand.h)
target_compile_definitions(Upmix71 PRIVATE "SK_PLUGIN_VERSION=\"${Upmix71_VERSION}\"")
target_compile_definitions(Upmix71 PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the parchment in Light; Dark keeps its colours
summoner_grimoire_stand(Upmix71)
