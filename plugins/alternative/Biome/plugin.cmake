# Biome: an ambience made only of your own sounds, placed in 3D round you (VST3)

summoner_add_plugin(Biome Biom "Generator|Spatial|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeRoom.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomePrep.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeLoad.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Biome PUBLIC SK_LIGHT_PARCHMENT=1 SK_CACHE_CHROME=1)
summoner_grimoire_rite(Biome)
