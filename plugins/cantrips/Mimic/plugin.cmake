# Mimic: open chests, and every item is an effect on your track (Cantrip, VST3)

summoner_add_plugin(Mimic Mimc "Modulation|Distortion"
    ${CMAKE_CURRENT_LIST_DIR}/Source/MimicProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MimicProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MimicEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/MimicEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MimicDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/MimicParams.h
)
target_compile_definitions(Mimic PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look round the pixel scene (SkCantrip.h)
summoner_grimoire_cantrip(Mimic)
