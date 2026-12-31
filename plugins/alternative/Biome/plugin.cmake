# Biome: an ambience made only of your own sounds, placed in 3D round you (VST3)

# the island is a web page (web/) in a web view, packed into the plugin
set(SUMMONER_WEB_UI_Biome TRUE)

summoner_add_plugin(Biome Biom "Generator|Spatial|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeRoom.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomePrep.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeLoad.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/BiomeModels.h
)

# light mode (docs/design-system/light-skin.md)
target_compile_definitions(Biome PUBLIC SK_LIGHT_PARCHMENT=1 SK_CACHE_CHROME=1)
summoner_grimoire_rite(Biome)

set(_web ${CMAKE_CURRENT_LIST_DIR}/web)
juce_add_binary_data(BiomeWeb HEADER_NAME BiomeWeb.h NAMESPACE BiomeWeb SOURCES
    ${_web}/index.html ${_web}/style.css ${_web}/app.js ${_web}/three.module.min.js ${_web}/cormorant.ttf
    ${_web}/yours.js ${_web}/yoursui.js ${_web}/picture.js ${_web}/pieces.js ${_web}/reader.js
    ${_web}/ort.wasm.min.mjs ${_web}/ort-wasm-simd-threaded.mjs ${_web}/ort.LICENSE.txt ${_web}/three.LICENSE.txt)
set_target_properties(BiomeWeb PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
target_link_libraries(Biome PRIVATE BiomeWeb juce::juce_cryptography)
