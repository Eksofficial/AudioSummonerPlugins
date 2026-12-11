# Sanctum: a mixing rack, eight 500-series bays in a lunchbox (paid later, licence product 65; VST3). 0.2: a physical console window; Veil, Litany, Binding and Undertow make sound, the rest pass through

summoner_add_plugin(Sanctum Sanc "Fx|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumModules.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumParams.h
)
