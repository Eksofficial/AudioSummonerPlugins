# Delve: eight places for a D&D table, each a synthesized bed with terrain textures, events and a creature, danger that builds, a battle in rounds (initiative, bloodied, victory), a rest, travel between places and cues; exports seamless loops (Rite on the wide Hand, VST3)

summoner_add_plugin(Delve Dlve "Fx|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveVoice.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveRender.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DelveParams.h
)
