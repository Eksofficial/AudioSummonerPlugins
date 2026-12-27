# Grindstone: scrub through any sound and a tiny slice of it keeps playing; moths turn the slice into a drone (Cantrip II, VST3)

summoner_add_plugin(Grindstone Grnd "Pitch Shift|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GrindstoneParams.h
)

# Light mode in warm parchment (SkLight.h, docs/design-system/light-skin.md)
target_compile_definitions(Grindstone PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoire.h): cut corners, fine lines, Cormorant Garamond; Dark keeps the plugin's own colours
summoner_grimoire_keep(Grindstone)
