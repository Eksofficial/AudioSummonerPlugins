# Changeling: a live repetition killer for game audio; every hit of a repeated one-shot comes out a little different (Cantrip II, VST3)

summoner_add_plugin(Changeling Chng "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChangelingProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChangelingProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChangelingEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChangelingEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChangelingDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ChangelingParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Changeling PUBLIC SK_LIGHT_PARCHMENT=1)
