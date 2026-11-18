# Behemoth: weight for any sound, made from its own pitch (Cantrip, VST3)

summoner_add_plugin(Behemoth Bhmt "Distortion|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BehemothProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BehemothProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BehemothEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BehemothEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BehemothDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BehemothParams.h
)
