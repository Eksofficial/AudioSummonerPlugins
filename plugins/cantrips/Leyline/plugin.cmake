# Leyline: a look-ahead loudness leveler for voices (Cantrip, VST3)

summoner_add_plugin(Leyline Lyln "Dynamics|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeylineProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeylineProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeylineEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeylineEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeylineDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LeylineParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Leyline PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkCantrip.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cantrip(Leyline)
