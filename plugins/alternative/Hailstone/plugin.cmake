# Hailstone: a delay of 16 separate echoes you draw, or let a falling stone make (terrain, shatter, cast); wide Hand, VST3

summoner_add_plugin(Hailstone Hail "Fx|Delay"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstonePattern.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneTerrain.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneCast.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstonePresets.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HailstoneRender.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Hailstone PUBLIC SK_LIGHT_PARCHMENT=1)
