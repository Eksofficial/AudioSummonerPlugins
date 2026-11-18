# Loom: an EQ, compressor and transient shaper woven into one grid: eight bands by the three phases of a hit (Cantrip III, VST3)

summoner_add_plugin(Loom Loom "Fx|EQ|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LoomArt.h
)
