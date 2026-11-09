# Harbinger: rise-and-impact designer for trailers, games and film. Build, pre-hit gap, hit and tail, composed for 7.1 / 5.1 / stereo, with an editable speaker map (Batch IV, VST3)

summoner_add_plugin(Harbinger Hrbg "Generator|Spatial"
    ${CMAKE_CURRENT_LIST_DIR}/Source/HarbingerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HarbingerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HarbingerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/HarbingerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HarbingerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/HarbingerParams.h
)
