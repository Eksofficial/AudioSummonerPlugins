cmake_minimum_required(VERSION 3.22)

# Statically link the MSVC runtime so the plugins don't need the
# Visual C++ Redistributable installed on the target machine.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(QuickSolo71 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Plugin 1: QuickSolo71 (8-in / 8-out channel solo utility)
# ---------------------------------------------------------------------------
juce_add_plugin(QuickSolo71
    COMPANY_NAME "Personal"
    PLUGIN_MANUFACTURER_CODE Pers
    PLUGIN_CODE Qs71
    FORMATS VST3
    PRODUCT_NAME "QuickSolo71"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools
)

target_sources(QuickSolo71 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

target_compile_definitions(QuickSolo71 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(QuickSolo71
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)

# ---------------------------------------------------------------------------
# Plugin 2: Upmix71 (2-in / 8-out stereo to 7.1 upmixer)
# ---------------------------------------------------------------------------
juce_add_plugin(Upmix71
    COMPANY_NAME "Personal"
    PLUGIN_MANUFACTURER_CODE Pers
    PLUGIN_CODE Up71
    FORMATS VST3
    PRODUCT_NAME "Upmix71"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Spatial
)

target_sources(Upmix71 PRIVATE
    Upmix/UpmixProcessor.cpp
    Upmix/UpmixProcessor.h
    Upmix/UpmixEditor.cpp
    Upmix/UpmixEditor.h
    Upmix/FabUI.h
)

target_compile_definitions(Upmix71 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Upmix71
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
)
