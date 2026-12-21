# Bramble: bush foley made of thousands of tiny leaf contacts (Cantrip, VST3)

summoner_add_plugin(Bramble Brmb "Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrambleParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Bramble PUBLIC SK_LIGHT_PARCHMENT=1)
