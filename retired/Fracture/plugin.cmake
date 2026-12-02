# Fracture: an impact sound that remembers every hit: a grid of damage that each hit adds to, holes, a sour detuned copy, brittleness, rattle and fragments, and a collapse; exports the same hit from whole to shattered (Cantrip III, VST3)

summoner_add_plugin(Fracture Frct "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/FractureProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FractureProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FractureEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/FractureEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FractureDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FractureParams.h
)
