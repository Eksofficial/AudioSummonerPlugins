# Coven: SFX layer-stack coordinator (carving, low-end ownership, alignment, polarity, weight) across the layers of one sound effect (VST3)

summoner_add_plugin(Coven Covn "Mastering|EQ|Analyzer"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenLink.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CovenParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Coven PUBLIC SK_LIGHT_PARCHMENT=1)
