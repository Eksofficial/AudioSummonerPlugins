# Sanctum: a mixing rack, eight 500-series bays in a lunchbox (paid later, licence product 65; VST3). 0.4: 22 cards, any card in any bay,
# each on a rendered faceplate of its own (art/, Assets/)

file(GLOB SANCTUM_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(SanctumAssets HEADER_NAME SanctumAssets.h NAMESPACE SanctumAssets SOURCES ${SANCTUM_ASSETS})

summoner_add_plugin(Sanctum Sanc "Fx|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumArt.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumModules.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumModules2.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/SanctumParams.h
)
target_link_libraries(Sanctum PRIVATE SanctumAssets)

# The grimoire look for the frame round the rack (the header, the keys, the footer); the rendered cards stay as they are, and there is no Light mode
summoner_grimoire_rite(Sanctum)
target_compile_definitions(Sanctum PUBLIC SK_NO_LIGHT=1)
