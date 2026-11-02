# Lich: become the undead (VST3)

summoner_add_plugin(Lich Lich Fx
    ${CMAKE_CURRENT_LIST_DIR}/Source/LichProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LichProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LichEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/LichEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LichDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/LichParams.h
)
