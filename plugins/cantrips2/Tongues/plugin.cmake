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
