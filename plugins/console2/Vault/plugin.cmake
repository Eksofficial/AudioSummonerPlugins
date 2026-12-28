# Vault: a 16-line reverb with a four-band decay, Bloom, Cut, Freeze and Shimmer (paid, VST3)
# the 3D look (a test, off by default): plates rendered in Blender for every page, in Assets/ (tools/console3d)

file(GLOB VAULT_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/Assets/*.png ${CMAKE_CURRENT_LIST_DIR}/Assets/*.jpg)
juce_add_binary_data(VaultAssets HEADER_NAME VaultAssets.h NAMESPACE VaultAssets SOURCES ${VAULT_ASSETS})

summoner_add_plugin(Vault Vaul "Fx|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultParams.h
)
target_link_libraries(Vault PRIVATE VaultAssets)

# The grimoire lettering and the diamond on the dials; the window stays 3D (docs/design-system/grimoire-skin.md)
summoner_grimoire_lettering(Vault)
