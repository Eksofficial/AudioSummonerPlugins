# Shade: always listening; GRAB keeps the last few seconds and reads them as notes, chords, drums or movement (SFX), for keys to
# play and for MIDI, audio or a replay to drag out. Kit effect with MIDI in and out, wide Rite window, grimoire look. VST3.

set(SUMMONER_MIDI_IN_Shade TRUE)
set(SUMMONER_MIDI_OUT_Shade TRUE)
summoner_add_plugin(Shade Shde "Tools|Sampler"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeScore.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeRead.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeAnalyze.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeNet.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShadeNetData.h
)
summoner_grimoire(Shade)
