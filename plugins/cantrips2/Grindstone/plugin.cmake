# Grindstone: scrub through any sound and a tiny slice of it keeps playing; moths turn the slice into a drone (Cantrip II, VST3)

summoner_add_plugin(Grindstone Grnd "Pitch Shift|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneParams.h
)
