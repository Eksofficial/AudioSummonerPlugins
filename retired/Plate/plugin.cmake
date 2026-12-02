# Plate: armour, cloth and gear foley made from small events, for games and film (Cantrip III, VST3)

summoner_add_plugin(Plate Plat "Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlateProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlateProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlateEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlateEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlateDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlateParams.h
)
