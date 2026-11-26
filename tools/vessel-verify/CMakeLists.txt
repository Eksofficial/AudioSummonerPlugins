# Vessel alone, as a VST3 (and the host test), for verification: configures only Common + Vessel, not all 70 plugins.
# build.sh makes a work folder with symlinks to the repo's plugins/ and Common/ and configures this file there (summoner_version looks
# for plugins/*/<Name>/VERSION under CMAKE_SOURCE_DIR). Not part of the plugin build or the workflows.
cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(VesselVerify VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

include(${CMAKE_SOURCE_DIR}/Common/common.cmake)
include(${CMAKE_SOURCE_DIR}/plugins/alternative/Vessel/plugin.cmake)

# warnings on Vessel's own files (kit headers produce their own; they are counted separately by build.sh)
target_compile_options(Vessel PRIVATE -Wall -Wextra -Wshadow)

# the plugin-level host test (host_test.cpp): the real processor, in process
juce_add_console_app(VesselHostTest PRODUCT_NAME "VesselHostTest")
target_sources(VesselHostTest PRIVATE ${CMAKE_SOURCE_DIR}/tools/vessel-verify/host_test.cpp)
target_compile_definitions(VesselHostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_include_directories(VesselHostTest PRIVATE ${CMAKE_SOURCE_DIR}/Common/Source ${CMAKE_SOURCE_DIR}/Common/Source/SummonerKit)
target_link_libraries(VesselHostTest PRIVATE Vessel juce::juce_audio_utils juce::juce_recommended_config_flags)

# kit-wide checks on a dummy plugin (tools/kit-verify/kit_test.cpp): the opt-in flags and the output strip, no real plugin involved
juce_add_console_app(KitVerifyTest PRODUCT_NAME "KitVerifyTest")
target_sources(KitVerifyTest PRIVATE ${CMAKE_SOURCE_DIR}/tools/kit-verify/kit_test.cpp)
target_compile_definitions(KitVerifyTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(KitVerifyTest PRIVATE SummonerKit juce::juce_audio_utils juce::juce_recommended_config_flags)
