# Castbound: one sound becomes a whole spell (VST3)

summoner_add_plugin(Castbound Cstb "Generator|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CastboundProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CastboundProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CastboundEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CastboundEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CastboundDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CastboundParams.h
)
