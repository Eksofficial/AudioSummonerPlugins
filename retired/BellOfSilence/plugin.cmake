# Bell of Silence: swallows the wearer's own sounds (footsteps, cloth, steel) in a hush that a muffled bell closes and opens (Cantrip III, VST3)

summoner_add_plugin(BellOfSilence Bosl "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BellOfSilenceProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BellOfSilenceProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BellOfSilenceEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BellOfSilenceEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BellOfSilenceDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BellOfSilenceParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(BellOfSilence PUBLIC SK_LIGHT_PARCHMENT=1)
