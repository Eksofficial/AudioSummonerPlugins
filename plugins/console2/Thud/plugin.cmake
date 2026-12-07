# Thud: a low-end designer. A tuned thump (sine, triangle, square, pulse, super saw) under every hit, or a swell under a whoosh (paid, VST3)

summoner_add_plugin(Thud Thud "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ThudParams.h
)
