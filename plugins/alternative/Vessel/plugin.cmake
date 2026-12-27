# Vessel: an EQ, a compressor and a transient shaper that share one vessel of liquid (Cantrip II, VST3)

summoner_add_plugin(Vessel Vssl "EQ|Dynamics|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VesselProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VesselProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VesselEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VesselEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VesselDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VesselParams.h
)

# Light mode in warm parchment (SkLight.h, docs/design-system/light-skin.md)
target_compile_definitions(Vessel PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_hand(Vessel)
