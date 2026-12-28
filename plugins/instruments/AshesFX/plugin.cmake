# Ashes FX: Afterimage as an effect for a track, from the same source as the instrument Ashes (plugins/instruments/Ashes/Source, built here with
# ASHES_FX=1). It takes snapshots of the sound, plays each back as up to 33 tones, smears one into the next and sends them round an echo whose
# repeats keep fewer tones each time. MIDI (optional) tunes the tones to held notes or plays a held snapshot. A change to Ashes/Source changes
# both: bump both VERSION files. VST3.

set(SUMMONER_MIDI_IN_AshesFX TRUE)   # an effect that also takes MIDI (docs/KIT.md)
set(_ashes_source ${CMAKE_CURRENT_LIST_DIR}/../Ashes/Source)
summoner_add_plugin(AshesFX AshX "Delay|Spatial|Pitch Shift"
    ${_ashes_source}/AshesProcessor.cpp
    ${_ashes_source}/AshesProcessor.h
    ${_ashes_source}/AshesEditor.cpp
    ${_ashes_source}/AshesEditor.h
    ${_ashes_source}/AshesDsp.h
    ${_ashes_source}/AshesImage.h
    ${_ashes_source}/AshesEngine.h
    ${_ashes_source}/AshesAnalysis.h
    ${_ashes_source}/AshesParams.h
)

target_compile_definitions(AshesFX PUBLIC ASHES_FX=1 SK_LIGHT_PARCHMENT=1)   # the effect; light mode (docs/design-system/light-skin.md)

# The grimoire look (SkGrimoireHand.h): cut corners, fine lines, Cormorant Garamond; dark keeps its own colours
summoner_grimoire_cards(AshesFX)
