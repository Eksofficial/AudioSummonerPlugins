# Slumber: a sleeping beast dreams your sound back; the presets do the work and it has accidents of its own (Cantrip, VST3)

summoner_add_plugin(Slumber Slmb "Delay|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberDream.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SlumberArt.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WhorlParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Slumber PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look round the pixel scene (SkCantrip.h)
summoner_grimoire_cantrip(Slumber)
