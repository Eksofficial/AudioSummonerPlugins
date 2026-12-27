# Sir Longbody: capture a sound, stretch it without changing its pitch, drag it back out (Cantrip, VST3)

summoner_add_plugin(SirLongbody Slgb "Pitch Shift|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyStretch.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyArt.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SirLongbodyParams.h
)

target_compile_definitions(SirLongbody PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_cantrip(SirLongbody)
