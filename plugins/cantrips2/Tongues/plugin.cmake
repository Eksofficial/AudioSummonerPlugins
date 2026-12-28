# Tongues: your voice re-spoken in an invented language, for NPC chatter in games (Cantrip II, VST3)

summoner_add_plugin(Tongues Tngs "Pitch Shift|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TonguesVoice.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Tongues PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look: cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_rite(Tongues)
