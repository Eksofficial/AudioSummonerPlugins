# Reach: a voice reaches for a machine: one dial runs from your plain voice to a machine that hears it as pixels (bands, held frames, a few colours) and speaks them on its own pitch, with a spark where the gap is smallest; exports the voice at several settings and a sweep from voice to machine (Cantrip III, VST3)

summoner_add_plugin(Reach Rech "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReachProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReachProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReachEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReachEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReachDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReachParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Reach PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_keep(Reach)
