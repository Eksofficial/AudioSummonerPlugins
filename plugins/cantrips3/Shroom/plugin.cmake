# Shroom: an EQ, compressor and transient shaper woven into one grid: eight bands by the three phases of a hit (Cantrip III, VST3)

summoner_add_plugin(Shroom Shrm "Fx|EQ|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShroomArt.h
)
