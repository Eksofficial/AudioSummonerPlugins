# Crema: a three-band upward and downward compressor with a Pull (free Cantrip, VST3)

summoner_add_plugin(Crema Crem "Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaParams.h
)
