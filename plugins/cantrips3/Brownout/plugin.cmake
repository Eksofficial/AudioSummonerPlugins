# Brownout: a signal or a machine losing power: a radio that loses its signal or a machine that wears out, on a health you set or a course it runs; noise, dropouts, grit, a sagging pitch, a scar that stays and a flatline; exports the same sound from clean to dead and the whole course (Cantrip III, VST3)

summoner_add_plugin(Brownout Brwn "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrownoutProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrownoutProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrownoutEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrownoutEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrownoutDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BrownoutParams.h
)
