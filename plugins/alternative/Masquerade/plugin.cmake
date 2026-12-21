# Masquerade: NPC variants from one voice actor (formant-preserving pitch, formant, rate, breath, tone; seeded takes, live insert) (VST3)

summoner_add_plugin(Masquerade Mumr "Pitch Shift|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MasqueradeParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Masquerade PUBLIC SK_LIGHT_PARCHMENT=1)
