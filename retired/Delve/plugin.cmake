# Delve: eight places to explore, each a synthesized bed with events and an enemy, tension that builds, combat, travel between places and one-shots; exports seamless loops (Rite on the wide Hand, VST3)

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
