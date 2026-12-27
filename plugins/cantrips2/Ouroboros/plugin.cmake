# Ouroboros: turn any sound into a seamless loop, with the join hunted down and hidden (Cantrip II, VST3)

summoner_add_plugin(Ouroboros Ourb "Tools|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/OuroborosProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/OuroborosProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OuroborosEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/OuroborosEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OuroborosDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OuroborosParams.h
)

# Light mode in warm parchment (SkLight.h), like Warband's Light skin
target_compile_definitions(Ouroboros PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoire.h): cut corners, fine lines, Cormorant Garamond; Dark keeps the plugin's own colours
summoner_grimoire_keep(Ouroboros)
