# Screenshot harness (not part of the plugin build). run.sh makes a work folder with symlinks to the repo's plugins/ and Common/ and a
# copy of the root CMakeLists.txt (as repo_CMakeLists.txt, to read its plugin list), then configures this file there.
#
# One small program per plugin (shot_<Name>): it creates the plugin's real editor, draws it to a PNG and walks the component tree for
# children that stick out of their parent or partly overlap a sibling. JUCE's own code is compiled once, not once per plugin.
cmake_minimum_required(VERSION 3.22)
project(ShotHarness C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS_RELEASE "-O1 -DNDEBUG")
set(CMAKE_C_FLAGS_RELEASE "-O1 -DNDEBUG")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set_target_properties(juce_recommended_lto_flags PROPERTIES INTERFACE_COMPILE_OPTIONS "" INTERFACE_LINK_OPTIONS "")   # no LTO: fast links

# JUCE module code compiled ONCE (juce_obj): take the modules' sources off the modules so the plugins do not each compile them
set(MODS juce_core juce_events juce_graphics juce_data_structures juce_gui_basics juce_gui_extra juce_audio_basics
         juce_audio_devices juce_audio_formats juce_audio_processors juce_audio_utils juce_dsp)
set(MOD_SRC "")
foreach(m ${MODS})
  get_target_property(s ${m} INTERFACE_SOURCES)
  if(s)
    list(APPEND MOD_SRC ${s})
    set_property(TARGET ${m} PROPERTY INTERFACE_SOURCES "")
  endif()
endforeach()
list(REMOVE_DUPLICATES MOD_SRC)
add_library(juce_obj OBJECT ${MOD_SRC})
target_link_libraries(juce_obj PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
target_compile_definitions(juce_obj PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0 JUCE_MODAL_LOOPS_PERMITTED=1)

# The repo's own macros, with juce_add_plugin replaced by an object library per plugin. Every plugin's createPluginFilter gets the same
# name (createPluginFilter_plugin) because each plugin ends up in a program of its own.
function(juce_add_plugin NAME)
  add_library(${NAME} OBJECT)
  target_compile_definitions(${NAME} PRIVATE createPluginFilter=createPluginFilter_plugin)
  # kitstyle.cpp is compiled with the plugin's own definitions (a kit plugin gets GRIMOIRE_NO_CLASSIC from SummonerKit): main.cpp asks it,
  # so a kit plugin is drawn in Grimoire (its shipping look) without the shared main.cpp object having to know
  target_sources(${NAME} PRIVATE ${CMAKE_SOURCE_DIR}/kitstyle.cpp)
  set_property(GLOBAL APPEND PROPERTY SHOT_PLUGINS ${NAME})
endfunction()
include(Common/common.cmake)

# the plugin list is the root CMakeLists.txt's own
file(READ ${CMAKE_SOURCE_DIR}/repo_CMakeLists.txt ROOT_CMAKE)
string(REGEX MATCHALL "include\\(\\$\\{CMAKE_CURRENT_SOURCE_DIR\\}/plugins/[A-Za-z0-9_/]+/plugin\\.cmake\\)" PLUGIN_INCLUDES "${ROOT_CMAKE}")
foreach(inc ${PLUGIN_INCLUDES})
  string(REGEX REPLACE "include\\(\\$\\{CMAKE_CURRENT_SOURCE_DIR\\}/(.*)\\)" "\\1" rel "${inc}")
  include(${CMAKE_SOURCE_DIR}/${rel})
endforeach()

# one small program per plugin
add_library(main_obj OBJECT ${CMAKE_SOURCE_DIR}/main.cpp)
target_link_libraries(main_obj PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
target_compile_definitions(main_obj PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0 JUCE_MODAL_LOOPS_PERMITTED=1)
get_property(PLUGS GLOBAL PROPERTY SHOT_PLUGINS)
set(ALL_SHOTS "")
foreach(p ${PLUGS})
  add_executable(shot_${p} $<TARGET_OBJECTS:main_obj> $<TARGET_OBJECTS:juce_obj> $<TARGET_OBJECTS:${p}>)
  target_compile_definitions(shot_${p} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(shot_${p} PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags AudioSummonerFonts SummonerKitFonts WarbandData)
  if(TARGET ${p}Assets)   # a plugin's own images (juce_add_binary_data named <Plugin>Assets, as Sanctum's faceplates)
    target_link_libraries(shot_${p} PRIVATE ${p}Assets)
  endif()
  list(APPEND ALL_SHOTS shot_${p})
endforeach()
add_custom_target(all_shots DEPENDS ${ALL_SHOTS})

# screenshots only: the files with the preset text take half an hour with the optimiser
set_source_files_properties(${CMAKE_SOURCE_DIR}/plugins/instruments/Cabal/Source/CabalRender.cpp PROPERTIES COMPILE_OPTIONS "-O0")
set_source_files_properties(${CMAKE_SOURCE_DIR}/plugins/instruments/Cabal/Source/CabalProcessor.cpp PROPERTIES COMPILE_OPTIONS "-O2")      # the front renders its sounds inside this file
