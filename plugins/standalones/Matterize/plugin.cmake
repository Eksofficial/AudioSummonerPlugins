# Matterize: stereo punch / crunch / sub designer (VST3)

summoner_version(Matterize Matterize_VERSION)

juce_add_plugin(Matterize
    VERSION "${Matterize_VERSION}"
    COMPANY_NAME "Audio Summoner"
    PLUGIN_MANUFACTURER_CODE Asmn
    PLUGIN_CODE Mtrz
    FORMATS VST3
    PRODUCT_NAME "Matterize"
    PLUGIN_NAME "${SUMMONER_NAME_Matterize}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion Dynamics
    DESCRIPTION "${SUMMONER_DESC_Matterize}"
)

target_sources(Matterize PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeUI.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MatterizeParams.h
)

target_compile_definitions(Matterize PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Matterize
    PRIVATE
        AudioSummonerCommon
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# the version shown in the editor (Brand.h)
target_compile_definitions(Matterize PRIVATE "SK_PLUGIN_VERSION=\"${Matterize_VERSION}\"")
target_compile_definitions(Matterize PUBLIC GRIMOIRE_LIGHT=1)

# The grimoire look (Grimoire.h): cut corners, Cormorant Garamond, the parchment in Light; Dark keeps its colours
summoner_grimoire_stand(Matterize)
