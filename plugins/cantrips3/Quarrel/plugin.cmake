# Quarrel: a projectile flyby and impact designer for games and film (Cantrip III, VST3)

summoner_add_plugin(Quarrel Qrrl "Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/QuarrelProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/QuarrelProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/QuarrelEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/QuarrelEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/QuarrelDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/QuarrelParams.h
)
