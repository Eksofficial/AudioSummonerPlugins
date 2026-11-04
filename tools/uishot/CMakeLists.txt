# UI screenshot harness (local/manual only, not part of the plugin build).
#   cmake -S tools/uishot -B build-uishot && cmake --build build-uishot -j4
#   xvfb-run -a build-uishot/uishot_DownmixCheck out_dir
cmake_minimum_required(VERSION 3.22)
project(UiShot)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
include(${ROOT}/Common/common.cmake)

# uishot_add(<Name> <group> <ProcessorClass> <EditorClass> <Processor.cpp> <Editor.cpp> <ProcessorHeader> <EditorHeader>)
function(uishot_add NAME GROUP PROC EDITOR PROC_CPP EDITOR_CPP PROC_H EDITOR_H)
    set(SRC ${ROOT}/plugins/${GROUP}/${NAME}/Source)
    add_executable(uishot_${NAME} main.cpp ${SRC}/${PROC_CPP} ${SRC}/${EDITOR_CPP})
    target_include_directories(uishot_${NAME} PRIVATE ${SRC})
    target_compile_definitions(uishot_${NAME} PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1
        UISHOT_PROC=${PROC} UISHOT_EDITOR=${EDITOR}
        UISHOT_PROC_H="${PROC_H}" UISHOT_EDITOR_H="${EDITOR_H}" UISHOT_NAME="${NAME}")
    target_link_libraries(uishot_${NAME} PRIVATE AudioSummonerCommon SummonerKit juce::juce_audio_utils juce::juce_recommended_config_flags)
endfunction()

uishot_add(DownmixCheck standalones DownmixCheckAudioProcessor DownmixCheckAudioProcessorEditor
    DownmixProcessor.cpp DownmixEditor.cpp DownmixProcessor.h DownmixEditor.h)

uishot_add(Polymorph cantrips PolymorphProcessor PolymorphEditor
    PolymorphProcessor.cpp PolymorphEditor.cpp PolymorphProcessor.h PolymorphEditor.h)
