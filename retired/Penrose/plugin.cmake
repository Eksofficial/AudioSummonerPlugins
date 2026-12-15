# Penrose: make any sound rise (or fall) forever, like a Shepard tone (Cantrip II, VST3)

summoner_add_plugin(Penrose Pnrs "Pitch Shift|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PenroseProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PenroseProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PenroseEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PenroseEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PenroseDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PenroseParams.h
)
