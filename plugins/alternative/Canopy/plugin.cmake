# Canopy: a live stereo or quad to 5.1 / 7.1 upmixer for film and games: centre, ambience behind you, a room and the LFE (Rite, VST3)

juce_add_binary_data(CanopyFonts
    HEADER_NAME CanopyFonts.h
    NAMESPACE CanopyFonts
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/SpaceGrotesk-Medium.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/ShareTechMono-Regular.ttf
)

summoner_add_plugin(Canopy Cnpy "Spatial|Surround"
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/CanopyArt.h
)

target_link_libraries(Canopy PRIVATE CanopyFonts)   # Space Grotesk and Share Tech Mono for the 1.9 window (OFL, see Fonts/)
