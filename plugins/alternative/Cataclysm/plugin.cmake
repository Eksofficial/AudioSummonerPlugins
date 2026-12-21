# Cataclysm: an FX that adds low end and weight to any sound, made from the sound's own lows (an octave divider, harmonics of the lows, body, punch, a tight low bus, an optional drop); wide Hand, VST3

summoner_add_plugin(Cataclysm Ctcl "Fx|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CataclysmParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Cataclysm PUBLIC SK_LIGHT_PARCHMENT=1)
