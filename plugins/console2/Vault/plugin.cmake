# Vault: a 16-line reverb with a four-band decay, Bloom, Cut, Freeze and Shimmer (paid, VST3)

summoner_add_plugin(Vault Vaul "Fx|Reverb"
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/VaultParams.h
)
