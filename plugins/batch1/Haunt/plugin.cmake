# Haunt: one sound placed inside an eerie, living space (VST3)

summoner_add_plugin(Haunt Hnt1 "Reverb|Delay"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HauntProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HauntProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HauntEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HauntEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HauntDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HauntParams.h
)
