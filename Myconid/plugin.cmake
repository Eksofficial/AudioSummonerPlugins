# Myconid: the fungal spore network (VST3)

summoner_add_plugin(Myconid Myconid Fx
    ${CMAKE_CURRENT_LIST_DIR}/Source/MyconidProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MyconidProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MyconidEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MyconidEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MyconidDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MyconidParams.h
)
