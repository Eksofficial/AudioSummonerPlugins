# Bonecrawl: a little dungeon crawl where your gear is the effect (Cantrip, VST3)

summoner_add_plugin(Bonecrawl Bncr "Distortion|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlGame.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BonecrawlArt.h
)

target_compile_definitions(Bonecrawl PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look round the pixel scene (SkCantrip.h)
summoner_grimoire_cantrip(Bonecrawl)
