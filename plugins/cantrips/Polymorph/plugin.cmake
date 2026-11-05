# Polymorph: a magical zoo where your track gets turned into animals (Cantrip, VST3)

summoner_add_plugin(Polymorph Poly "Filter|Pitch Shift"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PolymorphProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PolymorphProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PolymorphEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PolymorphEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PolymorphDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PolymorphParams.h
)
