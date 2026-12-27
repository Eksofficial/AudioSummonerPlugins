# Loot: any short sound becomes loot (VST3)

summoner_add_plugin(Loot Loot "Generator|Pitch Shift"
    ${CMAKE_CURRENT_LIST_DIR}/Source/LootProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LootProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LootEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LootEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LootDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LootParams.h
)

target_compile_definitions(Loot PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_keep(Loot)
