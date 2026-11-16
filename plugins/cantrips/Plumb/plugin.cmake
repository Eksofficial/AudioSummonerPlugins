# Plumb: a look-ahead loudness leveler for voices (Cantrip, VST3)

summoner_add_plugin(Plumb Plmb "Dynamics|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlumbProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlumbProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlumbEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlumbEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlumbDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PlumbParams.h
)
