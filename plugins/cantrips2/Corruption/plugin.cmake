# Corruption: take any sound from clean to cursed in five stages, and render the stages for your game (Cantrip II, VST3)

summoner_add_plugin(Corruption Crpt "Distortion|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CorruptionProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CorruptionProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CorruptionEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CorruptionEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CorruptionDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CorruptionParams.h
)

# Light mode in warm parchment (SkLight.h, docs/design-system/light-skin.md)
target_compile_definitions(Corruption PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoire.h): cut corners, fine lines, Cormorant Garamond; Dark keeps the plugin's own colours
summoner_grimoire_keep(Corruption)
