# Any kit plugins, as VST3 plus a host test each, for verification: configures only Common and the named plugins, not all 70. build.sh makes a work
# folder with symlinks to the repo's plugins/, Common/ and tools/ (summoner_version looks for plugins/*/<Name>/VERSION under CMAKE_SOURCE_DIR) and
# configures this file there with -DPLUGINS="Beastiary;Farcall". LTO is off (verification builds only; the workflows build the shipping ones).
cmake_minimum_required(VERSION 3.22)
project(PluginVerify VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set_target_properties(juce_recommended_lto_flags PROPERTIES INTERFACE_COMPILE_OPTIONS "" INTERFACE_LINK_OPTIONS "")
include(${CMAKE_SOURCE_DIR}/Common/common.cmake)
foreach(P ${PLUGINS})
    file(GLOB _pf "${CMAKE_SOURCE_DIR}/plugins/*/${P}/plugin.cmake")
    list(GET _pf 0 _pcm)
    include(${_pcm})
    target_compile_options(${P} PRIVATE -Wall -Wextra)
    # the host test (state restore of every parameter, --shot draws the real editor): the same source for every plugin
    juce_add_console_app(HostTest_${P} PRODUCT_NAME "HostTest_${P}")
    target_sources(HostTest_${P} PRIVATE ${CMAKE_SOURCE_DIR}/tools/vessel-verify/host_test.cpp)
    target_compile_definitions(HostTest_${P} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_include_directories(HostTest_${P} PRIVATE ${CMAKE_SOURCE_DIR}/Common/Source ${CMAKE_SOURCE_DIR}/Common/Source/SummonerKit)   # host_test.cpp sends commands (SHOT_COMMAND)
    target_link_libraries(HostTest_${P} PRIVATE ${P} juce::juce_audio_utils juce::juce_recommended_config_flags)
endforeach()
