# Canopy: a live stereo or quad to 5.1 / 7.1 upmixer for film and games: centre, ambience behind you, a room and the LFE (Rite, VST3)

summoner_add_plugin(Canopy Cnpy "Spatial|Surround"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyArt.h
)
