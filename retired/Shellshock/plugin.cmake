# Shellshock: what the world sounds like when the listener is hurt: a concussion, going under water, drunk, panic or dying; it muffles, ducks and sways the sound and adds a ring in the ears, a heartbeat, breath, bubbles and a thump that it makes itself; started by hand, by a loud hit on the track or by the song starting (Cantrip III, VST3)

summoner_add_plugin(Shellshock Shks "Fx"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShellshockProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShellshockProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShellshockEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShellshockEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShellshockDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ShellshockParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FailingDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/FailingParams.h
)
