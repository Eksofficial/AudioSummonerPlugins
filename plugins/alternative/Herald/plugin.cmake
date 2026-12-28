# Herald: a dialogue rider for game and film voice-over (line by line, speech-only loudness, keeps the performance) (VST3)

summoner_add_plugin(Herald Hrld "Dynamics|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldAnalysis.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HeraldParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Herald PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Herald)
