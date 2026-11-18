# Ring-song: a hidden whispering choir grown from your own voice, in a tongue nobody speaks (Cantrip III, VST3)

summoner_add_plugin(RingSong Rnsg "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RingSongArt.h
)
