# Scour: extreme restoration and removal: Denoise, De-reverb, De-click, De-ess, Crackle & Hum on one STFT engine, each with Remove past 100 %, Delta and Ghost (free, VST3)

summoner_add_plugin(Scour Scou "Restoration|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourSpectral.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourTime.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ScourParams.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Scour)
