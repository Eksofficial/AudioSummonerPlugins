# Reach: a voice reaches for a machine: one dial runs from your plain voice to a machine, either Pixel (it hears you as pixels and speaks them on its own pitch) or The Core (a cold voice from Liturgy that holds you on a note), with a spark where the gap is smallest; exports the voice at several settings and a sweep from voice to machine (Cantrip III, VST3)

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

# The Core is Liturgy's engine (batch4/Liturgy/Source/LiturgyDsp.h): a change to its sound bumps Reach too
target_include_directories(Reach PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../../batch4/Liturgy/Source)
