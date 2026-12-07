# Temper: a spectral splitter (after Bitwig's Spectral Suite): Transient, Freq, Loud and Harmonic Split, per-stream gain, pan, mute and solo, each stream exported as a file (Grand Hand, VST3)

summoner_add_plugin(Temper Tmpr "Fx|Filter"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TemperParams.h
)
