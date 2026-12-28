# Aether: a live pitch and formant shifter with the fewest artifacts we can get (Rite, alternative group, VST3)

summoner_add_plugin(Aether Aeth "Pitch Shift|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherChord.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherListen.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherParams.h
)

# Light mode in warm parchment (SkLight.h, docs/design-system/light-skin.md)
target_compile_definitions(Aether PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoire.h): cut corners, fine lines, Cormorant Garamond; Dark keeps the plugin's own colours
summoner_grimoire_keep(Aether)
