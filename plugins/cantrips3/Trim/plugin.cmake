# Trim: gain and trim, polarity per channel with a nudge, mid/side tools, metering and a Mono / Lt/Rt / Lo/Ro check; no latency (free, VST3)

summoner_add_plugin(Trim Trim "Tools|Analyzer"
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimProcessor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimEditor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimEditor.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimDsp.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimBalance.h
    ${CMAKE_CURRENT_LIST_DIR}/Source/TrimParams.h
)

# the grimoire look, dark and parchment (SkGrimoire.h; docs/design-system/grimoire-skin.md)
summoner_grimoire(Trim)
