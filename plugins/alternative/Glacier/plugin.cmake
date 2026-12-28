# Glacier: your sound rings inside another (convolution), with a frozen moment, a frequency shifter and a feedback loop; wide Hand, VST3

summoner_add_plugin(Glacier Glac "Fx|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierConv.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierIce.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierPresets.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GlacierRender.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Glacier PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(Glacier)
