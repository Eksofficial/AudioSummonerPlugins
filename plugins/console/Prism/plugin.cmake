# Prism: a delay that can also be a crystallizer: reversed grains and a pitch that steps with every repeat, tempo sync, ping-pong, duck and freeze (wide Hand, VST3)

summoner_add_plugin(Prism Prsm "Fx|Delay"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PrismParams.h
)
