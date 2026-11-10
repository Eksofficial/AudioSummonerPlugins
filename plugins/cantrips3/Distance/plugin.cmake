# Distance: how a sound behaves far away, on the move and behind a barrier (Cantrip III, VST3)

summoner_add_plugin(Distance Dstn "Fx|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/DistanceProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DistanceProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DistanceEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/DistanceEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DistanceDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/DistanceParams.h
)
