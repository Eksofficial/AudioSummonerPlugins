# Sieve: an automatic many-band cleaner for mud and harshness (Cantrip, VST3)

summoner_add_plugin(Sieve Siev "EQ|Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SieveProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SieveProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SieveEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SieveEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SieveDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SieveParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Sieve PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkCantrip.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cantrip(Sieve)
