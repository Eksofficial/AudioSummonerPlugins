# Portal: a 3D panner with a gate to other realms (VST3)

summoner_add_plugin(Portal Prtl "Spatial|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PortalProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PortalProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PortalEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PortalEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PortalDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PortalParams.h
)
