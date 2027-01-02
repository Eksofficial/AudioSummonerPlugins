# Conflagration: a patch rack: draw fuses between sources, modulators, sequencers and effects (paid, VST3)

summoner_add_plugin(Conflagration Cflg "Fx|Modulation"
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationParams.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationGraph.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationModules.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationControl.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationTime.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationAudio.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationEngines.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationRack.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationCuts.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationChain.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationLines.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationMotion.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationLayer.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationDice.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationSkin.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationViews.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationStarters.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationFire.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationBurns.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationBurns2.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationTransitions.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationLevel.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationTrims.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationMatch.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationMatchUI.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/ConflagrationFlame.h
)
summoner_grimoire_keep(Conflagration)

# the skull behind the fire (made by tools/engravings/ram.py) and the sans the window is lettered in
juce_add_binary_data(ConflagrationAssets HEADER_NAME ConflagrationAssets.h NAMESPACE cflart SOURCES ${CMAKE_CURRENT_LIST_DIR}/Art/ram.png ${CMAKE_CURRENT_LIST_DIR}/Art/ram_ember.png
    ${CMAKE_SOURCE_DIR}/Common/Fonts/IBMPlexSansCondensed-Medium.ttf ${CMAKE_SOURCE_DIR}/Common/Fonts/IBMPlexSansCondensed-Regular.ttf)
set_target_properties(ConflagrationAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
target_link_libraries(Conflagration PRIVATE ConflagrationAssets)
target_compile_definitions(Conflagration PUBLIC SK_GRIMOIRE_SLEEK=1)      # the matte, quiet skin
