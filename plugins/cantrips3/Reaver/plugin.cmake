# Reaver: your own sound thrown past you, a melee swing designer that is an effect only (Rite, VST3)

summoner_add_plugin(Reaver Reav "Spatial|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReaverParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Reaver PUBLIC SK_LIGHT_PARCHMENT=1)
