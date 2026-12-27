# Orbit: first-order ambisonics (AmbiX, W Y Z X) for the tracks of a game or film mix: encode the speakers of a quad, 5.1 or 7.1 track, place one sound as an object (azimuth, elevation, distance, size), turn the whole scene (yaw, pitch, roll, a spin), and decode to speakers, headphones or a stereo pair (Wide Hand, VST3)

summoner_add_plugin(Orbit Orbt "Fx|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/OrbitProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/OrbitProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OrbitEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/OrbitEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OrbitDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/OrbitParams.h
)

target_compile_definitions(Orbit PUBLIC SK_LIGHT_PARCHMENT=1)
summoner_grimoire_hand(Orbit)
