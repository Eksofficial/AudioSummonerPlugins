# Crone: a one-voice semi-modular synth: two oscillators, a ladder filter, one envelope, an LFO and a latching arpeggiator.
# Kit instrument (SkInstrument.h) with a window of its own, grimoire look. VST3.

summoner_add_instrument(Crone Crne "Instrument|Synth"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneKit.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CroneParams.h
)
summoner_grimoire(Crone)
