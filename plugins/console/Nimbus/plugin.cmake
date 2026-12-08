# Nimbus: a real-time granular processor with a built-in reverb, after Clouds and Beads (paid, VST3)

summoner_add_plugin(Nimbus Nmbs "Fx|Delay"
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/NimbusParams.h
)
