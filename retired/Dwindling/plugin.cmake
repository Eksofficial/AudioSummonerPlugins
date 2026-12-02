# Dwindling: a signal or a machine losing power: a radio that loses its signal or a machine that wears out, on a health you set or a course it runs; noise, dropouts, grit, a sagging pitch, a scar that stays and a flatline; exports the same sound from clean to dead and the whole course (Cantrip III, VST3)

summoner_add_plugin(Dwindling Dwnd "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/DwindlingProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DwindlingProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DwindlingEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DwindlingEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DwindlingDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DwindlingParams.h
)
