# Vane: a surround filter: Conflagration's Filter (OTA, Ladder, Comb, Formant) on every channel, a cutoff for each speaker, Orbit (paid, VST3)

summoner_add_plugin(Vane Vane "Fx|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaneParams.h
)
