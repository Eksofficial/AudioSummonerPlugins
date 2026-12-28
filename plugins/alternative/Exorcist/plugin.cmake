# Exorcist: recorded-voice cleanup (hum, hiss, clicks, breaths, harsh S, pops, room, level) for game and film voice-over (VST3)

summoner_add_plugin(Exorcist Exrc "Restoration|Dynamics|EQ"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ExorcistParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Exorcist PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Exorcist)
