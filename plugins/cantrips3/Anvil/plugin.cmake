# Anvil: a multiband transient shaper with a saturator in every band (paid, VST3)

summoner_add_plugin(Anvil Anvl "Fx|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AnvilParams.h
)
