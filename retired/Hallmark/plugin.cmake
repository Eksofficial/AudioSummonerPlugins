# RETIRED: not in CMakeLists.txt, never built.
# Hallmark: the export guard for the master bus (Cantrip, VST3)

summoner_add_plugin(Hallmark Hlmk "Dynamics|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HallmarkProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HallmarkProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HallmarkEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HallmarkEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HallmarkDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HallmarkParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Hallmark PUBLIC SK_LIGHT_PARCHMENT=1)
