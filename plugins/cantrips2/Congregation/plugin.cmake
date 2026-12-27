# Congregation: a murmuring cult that sings in your key, rendered as seamless loops for your game (Cantrip II, VST3)

summoner_add_plugin(Congregation Cong "Generator|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CongregationProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CongregationProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CongregationEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CongregationEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CongregationDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CongregationParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Congregation PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_keep(Congregation)
