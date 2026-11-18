# Puppeteer: modulates the other kit plugins over the Summoner Link (macros, LFOs, steps, follower, hits, randoms, chaos, math, listen) (Grand Hand, VST3)

summoner_add_plugin(Puppeteer Pupt "Fx|Tools"
    ${CMAKE_CURRENT_LIST_DIR}/Source/PuppeteerProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PuppeteerProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PuppeteerEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/PuppeteerEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PuppeteerDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/PuppeteerParams.h
)
