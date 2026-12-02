# Rift: a stereo width tool on a drawn curve (width per frequency), with a mono-safety Ward, a Conjure mode that makes width from a mono sound, an Anchor that keeps the middle still, and a phase scope (Cantrip III, VST3)

summoner_add_plugin(Rift Rift "Fx|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/RiftProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/RiftProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RiftEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/RiftEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RiftDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/RiftParams.h
)
