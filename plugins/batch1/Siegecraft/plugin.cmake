# Siegecraft: a few impacts become an endless battle bed (VST3)

summoner_add_plugin(Siegecraft Sgcr "Spatial|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftFolder.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftCut.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftLoad.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SiegecraftRender.h
)

target_compile_definitions(Siegecraft PUBLIC SK_LIGHT_PARCHMENT=1 SK_CACHE_CHROME=1 SK_ART_STILL=1)
summoner_grimoire_hand(Siegecraft)
