# Beastiary: one growl becomes a pack of creatures (VST3)

summoner_add_plugin(Beastiary Bsty "Pitch Shift|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BeastiaryProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BeastiaryProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BeastiaryEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BeastiaryEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BeastiaryDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BeastiaryParams.h
)

# Light mode in warm parchment (SkLight.h), like Warband's Light skin
target_compile_definitions(Beastiary PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps the moss and wine
summoner_grimoire_hand(Beastiary)
