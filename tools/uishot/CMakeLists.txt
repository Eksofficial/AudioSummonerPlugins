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

# uishot_add(<Name> <group> <ProcessorClass> <ProcessorHeader> <Processor.cpp> <Editor.cpp>)
function(uishot_add NAME GROUP PROC PROC_H PROC_CPP EDITOR_CPP)
    set(SRC ${ROOT}/plugins/${GROUP}/${NAME}/Source)
    set(WRAP ${CMAKE_CURRENT_BINARY_DIR}/main_${NAME}.cpp)
    file(WRITE ${WRAP}
"#define UISHOT_PROC ${PROC}
#define UISHOT_PROC_H \"${SRC}/${PROC_H}\"
#define UISHOT_NAME \"${NAME}\"
#include \"${CMAKE_CURRENT_LIST_DIR}/main.cpp\"
")
    add_executable(uishot_${NAME} ${WRAP} ${SRC}/${PROC_CPP} ${SRC}/${EDITOR_CPP})
    target_compile_definitions(uishot_${NAME} PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(uishot_${NAME} PRIVATE AudioSummonerCommon SummonerKit juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
    target_include_directories(uishot_${NAME} PRIVATE ${ROOT}/Common/Source/SummonerKit)
endfunction()

# Summoner Kit plugins: <Name>Processor.{h,cpp}, <Name>Editor.cpp, class alias <Name>Processor
foreach(entry
    batch1/Beastiary batch1/Siegecraft batch1/Haunt batch1/Incant batch1/Hearth batch1/Weathercaller
    batch2/Gauntlet batch2/Castbound batch2/Leviathan batch2/Loot batch2/Lich batch2/Portal
    batch3/Descent batch3/Legion batch3/Inferno
    cantrips/Gnomicide cantrips/Mimic cantrips/Bonecrawl cantrips/ItsComing cantrips/GoblinGate
    cantrips/Bramble cantrips/Polymorph cantrips/SirLongbody cantrips/Behemoth cantrips/Sieve cantrips/Sporedom
    cantrips2/Corruption cantrips2/Congregation cantrips2/Ono cantrips2/Grindstone
    cantrips2/Tongues cantrips2/Ouroboros cantrips2/Farcall)
    get_filename_component(N ${entry} NAME)
    get_filename_component(G ${entry} DIRECTORY)
    uishot_add(${N} ${G} ${N}Processor ${N}Processor.h ${N}Processor.cpp ${N}Editor.cpp)
endforeach()

# Standalones (own code)
uishot_add(DownmixCheck standalones DownmixCheckAudioProcessor DownmixProcessor.h DownmixProcessor.cpp DownmixEditor.cpp)
uishot_add(Hollow       standalones HollowAudioProcessor       HollowProcessor.h   HollowProcessor.cpp   HollowEditor.cpp)
uishot_add(Loudmark     standalones LoudmarkAudioProcessor     LoudmarkProcessor.h LoudmarkProcessor.cpp LoudmarkEditor.cpp)
uishot_add(Masonry      standalones MasonryAudioProcessor      MasonryProcessor.h  MasonryProcessor.cpp  MasonryEditor.cpp)
uishot_add(Matterize    standalones MatterizeAudioProcessor    MatterizeProcessor.h MatterizeProcessor.cpp MatterizeEditor.cpp)
uishot_add(Pan71        standalones PanAudioProcessor          PanProcessor.h      PanProcessor.cpp      PanEditor.cpp)
uishot_add(QuickSolo71  standalones QuickSolo71AudioProcessor  PluginProcessor.h   PluginProcessor.cpp   PluginEditor.cpp)
uishot_add(Upmix71      standalones Upmix71AudioProcessor      UpmixProcessor.h    UpmixProcessor.cpp    UpmixEditor.cpp)
uishot_add(Warband      standalones WarbandAudioProcessor      WarbandProcessor.h  WarbandProcessor.cpp  WarbandEditor.cpp)
