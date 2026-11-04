# It's Coming: your track deep in a labyrinth, and something hunting you (Cantrip, VST3)
# (shown as "IT'S COMING"; the files and plugin are named ItsComing, without the apostrophe)

summoner_add_plugin(ItsComing Itcm "Reverb|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ItsComingProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ItsComingProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ItsComingEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ItsComingEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ItsComingDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ItsComingParams.h
)
