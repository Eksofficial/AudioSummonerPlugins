# Crema: a three-band upward and downward compressor with a Pull (free Cantrip, VST3)

summoner_add_plugin(Crema Crem "Dynamics"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaBands.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CremaParams.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Crema PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoire.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_rite(Crema)
