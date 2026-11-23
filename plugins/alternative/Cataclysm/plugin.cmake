# Cataclysm: a bass and sub generator that follows the amplitude and pitch of what goes in (a low-passed pitch tracker, ten voices, filter, six distortions, width, a dark Cavern, Slam; wide Hand, VST3)

summoner_add_plugin(Cataclysm Ctcl "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmParams.h
)
