# Tumbler: a mechanism made of your own recordings that remembers how it was operated: pins, wheels, stages, seals and gears set one at a time, slips, jams, wear and an overwind, an automatic sequencer, and the whole sequence exported (Cantrip III, VST3)

summoner_add_plugin(Tumbler Tmbl "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TumblerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TumblerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TumblerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TumblerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TumblerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TumblerParams.h
)
