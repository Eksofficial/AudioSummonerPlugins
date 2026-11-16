# Aether: a live pitch and formant shifter with the fewest artifacts we can get (Rite, alternative group, VST3)

summoner_add_plugin(Aether Aeth "Pitch Shift|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherEngine.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/AetherParams.h
)
