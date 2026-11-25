# Gallows: tension and release: any sound builds (filter closes, pitch sags, a pulse quickens), holds its breath (Hush), then the blow lands (Rite, VST3)

summoner_add_plugin(Gallows Gals "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GallowsProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GallowsProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GallowsEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GallowsEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GallowsDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GallowsParams.h
)
