# Reckoner: an EQ and a compressor with Carve (duck the bands another instance is using) and a House Curve for batch exports (free, VST3)

summoner_add_plugin(Reckoner Rcnr "Fx|EQ"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerLink.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ReckonerConform.h
)
