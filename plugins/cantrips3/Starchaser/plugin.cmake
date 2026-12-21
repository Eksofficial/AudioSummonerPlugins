# Starchaser: an ambience bed from your own one-shots, scattered over a day: eight sounds with a habit (dawn, dusk, night...) and a rate, a sky you can place stars on, flurries, distance and a room; the bed loops without a seam and is exported as files (Cantrip III, VST3)

summoner_add_plugin(Starchaser Stch "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/StarchaserProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/StarchaserProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/StarchaserEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/StarchaserEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/StarchaserDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/StarchaserParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Starchaser PUBLIC SK_LIGHT_PARCHMENT=1)
