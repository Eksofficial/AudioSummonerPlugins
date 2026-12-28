# Effigy: perform a sound with your mouth and hear it in steel, stone, flesh, fire or your own samples: plosives strike, breath moves, the voice grinds; exports variations of the take (Cantrip III, VST3)

summoner_add_plugin(Effigy Efgy "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/EffigyProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/EffigyProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/EffigyEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/EffigyEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/EffigyDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/EffigyParams.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Effigy)
