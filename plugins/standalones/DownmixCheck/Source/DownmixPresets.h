#pragma once
// Downmix Check presets: names and values, plain C++ so tests/preset_test.cpp can read them.
// Order never changes (saved sessions store the index); new presets are only added at the end.
namespace dmxpresets
{
    constexpr int count = 19;
    constexpr int nIds = 15;
    // listenMode, coefSet, customCentreDb, customSideDb, customRearDb, foldLfe, lfeFoldDb,
    // normalise, bassMode, xoverHz, lfeCeilingDb, lfeLowpass, lfePolarity, lfeMute, outputTrimDb
    inline const char* const ids[nIds] = { "listenMode", "coefSet", "customCentreDb", "customSideDb", "customRearDb", "foldLfe", "lfeFoldDb",
                                           "normalise", "bassMode", "xoverHz", "lfeCeilingDb", "lfeLowpass", "lfePolarity", "lfeMute", "outputTrimDb" };
    inline const char* const names[count] =
    {
        "Flat 7.1", "Check stereo", "Check mono", "Console 5.1", "Small speakers (bass managed)",
        "LFE safe", "Stereo, loud surrounds", "Stereo with LFE (normalised)",
        // 1.13.0: the other fold-downs, bass managers, sub checks and a trim
        "Check quad (L R Ls Rs)", "Stereo, Dolby style", "Stereo, Lt/Rt matrix", "Stereo, dialogue first (custom)",
        "Mono, Dolby style", "Bass managed, 120 Hz", "Large speakers, 60 Hz", "No sub (LFE muted)",
        "Sub polarity check", "Cinema LFE guard", "Stereo, 6 dB headroom"
    };
    inline const float values[count][nIds] =
    {
        { 0, 0, -3, -3, -3, 0,   0, 0, 0,  80,  0, 0, 0, 0, 0 },   // Flat 7.1: everything neutral
        { 2, 0, -3, -3, -3, 0,   0, 0, 0,  80, -3, 1, 0, 0, 0 },   // Check stereo (ITU), LFE low-passed
        { 3, 0, -3, -3, -3, 0,   0, 1, 0,  80, -3, 0, 0, 0, 0 },   // Check mono (ITU), normalised so the fold cannot clip
        { 1, 0, -3, -3, -3, 0,   0, 0, 0,  80, -3, 1, 0, 0, 0 },   // Console 5.1 (ITU), LFE low-passed
        { 1, 0, -3, -3, -3, 0,   0, 0, 1, 100, -3, 1, 0, 0, 0 },   // Small speakers: lows go to the LFE (crossover 100 Hz)
        { 0, 0, -3, -3, -3, 0,   0, 0, 0,  80, -6, 1, 0, 0, 0 },   // LFE safe: the 7.1 as it is, the LFE low-passed with a -6 dB ceiling (1.13.0: was heard as stereo, which hid the LFE)
        { 2, 1, -3, -1.5f, -1.5f, 0,   0, 0, 0,  80, -3, 0, 0, 0, 0 },   // Stereo, loud surrounds (the Custom values match them)
        { 2, 0, -3, -3, -3, 1, -10, 1, 0,  80, -3, 1, 0, 0, 0 },   // Stereo with the LFE folded in, peak-safe
        { 4, 0, -3, -3, -3, 0,   0, 0, 0,  80, -3, 1, 0, 0, 0 },   // Check quad: the surrounds folded into L R Ls Rs
        { 2, 2, -3, -3, -3, 0,   0, 0, 0,  80, -3, 1, 0, 0, 0 },   // Stereo, Dolby style (surrounds at -6 dB)
        { 2, 4, -3, -3, -3, 0,   0, 0, 0,  80, -3, 1, 0, 0, 0 },   // Stereo, Lt/Rt matrix (Dolby Surround)
        { 2, 3, -1.5f, -4.5f, -6, 0,   0, 0, 0,  80, -3, 1, 0, 0, 0 },   // Dialogue first: the centre higher, the surrounds lower (Custom)
        { 3, 2, -3, -3, -3, 0,   0, 1, 0,  80, -3, 0, 0, 0, 0 },   // Mono, Dolby style, normalised
        { 0, 0, -3, -3, -3, 0,   0, 0, 1, 120, -3, 1, 0, 0, 0 },   // Bass managed at 120 Hz (small satellites), heard as the 7.1
        { 0, 0, -3, -3, -3, 0,   0, 0, 1,  60,  -3, 0, 0, 0, 0 },  // Large speakers: only the deepest lows go to the LFE (60 Hz)
        { 1, 0, -3, -3, -3, 0,   0, 0, 0,  80, -3, 0, 0, 1, 0 },   // No sub: what a system without a subwoofer plays
        { 0, 0, -3, -3, -3, 0,   0, 0, 0,  80, -3, 0, 1, 0, 0 },   // Sub polarity flipped: does the LFE fight the mains?
        { 0, 0, -3, -3, -3, 0,   0, 0, 0,  80, -10, 1, 0, 0, 0 },  // Cinema guard: LFE low-passed, ceiling 10 dB down
        { 2, 0, -3, -3, -3, 0,   0, 0, 0,  80, -3, 1, 0, 0, -6 },  // Stereo fold 6 dB down, for a clean level comparison
    };
}
