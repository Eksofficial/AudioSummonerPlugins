# Deathwatch: four beetles bore patterns into old wood and tap them out, from very small sounds: built-in knocks and ticks, a
# drawn sigil or your own recording. Kit instrument (SkInstrument.h) in a wide Rite window (SkRiteWide.h), grimoire look. VST3.

summoner_add_instrument(Deathwatch Dwch "Instrument|Drum|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DeathwatchRender.h
)
summoner_grimoire(Deathwatch)
