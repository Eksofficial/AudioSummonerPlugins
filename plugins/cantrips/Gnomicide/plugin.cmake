# Gnomicide: a horde of tiny gnomes made of your sound (Cantrip, VST3)

summoner_add_plugin(Gnomicide Gnmc "Pitch Shift|Generator"
    ${CMAKE_CURRENT_LIST_DIR}/Source/GnomicideProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GnomicideProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GnomicideEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/GnomicideEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GnomicideDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/GnomicideParams.h
)
target_compile_definitions(Gnomicide PUBLIC SK_LIGHT_PARCHMENT=1)

# The grimoire look round the pixel scene (SkCantrip.h)
summoner_grimoire_cantrip(Gnomicide)
