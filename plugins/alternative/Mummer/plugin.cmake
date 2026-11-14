# Mummer: NPC variants from one voice actor (formant-preserving pitch, formant, rate, breath, tone; seeded takes, live insert) (VST3)

summoner_add_plugin(Mummer Mumr "Pitch Shift|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MummerParams.h
)
