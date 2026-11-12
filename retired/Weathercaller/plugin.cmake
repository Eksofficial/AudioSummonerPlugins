# Weathercaller: wind, rain and storm, synthesised or sculpted from the input (VST3)

summoner_add_plugin(Weathercaller Wthr "Generator|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/WeathercallerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WeathercallerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WeathercallerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/WeathercallerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WeathercallerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/WeathercallerParams.h
)
