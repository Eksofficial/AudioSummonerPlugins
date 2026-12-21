# Farcall: put any sound at a distance, behind a wall, around a corner or under water, and render the set for your game (Cantrip II, VST3)

summoner_add_plugin(Farcall Frcl "Spatial|Filter|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/FarcallProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FarcallProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FarcallEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FarcallEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FarcallDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FarcallParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Farcall PUBLIC SK_LIGHT_PARCHMENT=1)
