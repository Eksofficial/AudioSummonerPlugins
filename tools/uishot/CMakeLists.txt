# UI screenshot harness (local/manual only, not part of the plugin build).
#   cmake -S tools/uishot -B build-uishot -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
#   cmake --build build-uishot -j4 --target uishot_Polymorph
#   xvfb-run -a build-uishot/uishot_Polymorph out_dir [preset ...]
# Every target gets identical compile flags and no per-target -I, so ccache shares
# the JUCE module objects between them.
cmake_minimum_required(VERSION 3.22)
project(UiShot)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
include(${ROOT}/Common/common.cmake)

# Every plugin that CMakeLists.txt includes (so retired ones are skipped). The sources come from each
# plugin.cmake (every Source/*.cpp it lists); the processor class from its *Processor.h.
function(uishot_add NAME GROUP)
    set(SRC ${ROOT}/plugins/${GROUP}/${NAME}/Source)
    file(STRINGS ${ROOT}/plugins/${GROUP}/${NAME}/plugin.cmake CMAKE_LINES REGEX "Source/[A-Za-z0-9_]+\\.cpp")
    set(CPPS "")
    foreach(l ${CMAKE_LINES})
        if(l MATCHES "Source/([A-Za-z0-9_]+\\.cpp)")
            list(APPEND CPPS ${SRC}/${CMAKE_MATCH_1})
        endif()
    endforeach()
    list(REMOVE_DUPLICATES CPPS)
    file(GLOB PROC_HS ${SRC}/*Processor.h)
    list(GET PROC_HS 0 PROC_H)
    file(READ ${PROC_H} HTXT)
    if(HTXT MATCHES "using ([A-Za-z0-9_]*Processor[A-Za-z0-9_]*) *= *sk::")
        set(PROC ${CMAKE_MATCH_1})
    elseif(HTXT MATCHES "class ([A-Za-z0-9_]+) *: *public (juce::AudioProcessor|sk::SkProcessor)")
        set(PROC ${CMAKE_MATCH_1})
    else()
        message(WARNING "uishot: no processor class found for ${NAME}")
        return()
    endif()
    set(WRAP ${CMAKE_CURRENT_BINARY_DIR}/main_${NAME}.cpp)
    file(WRITE ${WRAP}
"#define UISHOT_PROC ${PROC}
#define UISHOT_PROC_H \"${PROC_H}\"
#define UISHOT_NAME \"${NAME}\"
#include \"${CMAKE_CURRENT_LIST_DIR}/main.cpp\"
")
    add_executable(uishot_${NAME} ${WRAP} ${CPPS})
    target_compile_definitions(uishot_${NAME} PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(uishot_${NAME} PRIVATE AudioSummonerCommon SummonerKit juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
    target_include_directories(uishot_${NAME} PRIVATE ${ROOT}/Common/Source/SummonerKit)
endfunction()

file(STRINGS ${ROOT}/CMakeLists.txt ROOT_LINES REGEX "^include.*plugins/[a-z0-9]+/[A-Za-z0-9]+/plugin\\.cmake")
foreach(l ${ROOT_LINES})
    if(l MATCHES "plugins/([a-z0-9]+)/([A-Za-z0-9]+)/plugin\\.cmake")
        uishot_add(${CMAKE_MATCH_2} ${CMAKE_MATCH_1})
    endif()
endforeach()

# A sheet of the stone and bronze controls, no plugin involved: uishot_StoneSheet <out_dir>
add_executable(uishot_StoneSheet stonesheet.cpp)
target_compile_definitions(uishot_StoneSheet PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
target_include_directories(uishot_StoneSheet PRIVATE ${ROOT}/Common/Source/SummonerKit)
target_link_libraries(uishot_StoneSheet PRIVATE AudioSummonerCommon juce::juce_audio_utils juce::juce_recommended_config_flags)
