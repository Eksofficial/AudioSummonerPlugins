#pragma once

// SkRoomLevel.h - how loud Masonry's Room is, and how a linked Hollow hears of it (2026-12-28). Plain C++, no JUCE.
//
// Masonry 1.28 plays Room 10 dB quieter than before; a session from before it keeps its level (Masonry's "Room Level"). Hollow's After Masonry works
// out the energy of Masonry's reflections, so it has to know which of the two it follows. A linked Masonry says so in the spare word of the shared room
// (SkRoomLink.h), with the second it said it in. Hollow keeps the last answer with its session, so silence never changes a level.

#include <atomic>
#include <cstdint>

namespace sk::room
{
    enum RoomLevel { kLevelFull = 0, kLevelLower = 1 };        // as before 1.28, and 10 dB below it
    constexpr float kLowerGain = 0.31622777f;                  // -10 dB
    inline float roomLevelGain (int level) { return level == kLevelFull ? 1.0f : kLowerGain; }

    // The word: the second (30 bits), then the level. 0 is a file from before it existed.
    inline int32_t levelWord (int64_t nowUs, int level) { return (int32_t) ((((nowUs / 1000000) & 0x3fffffff) << 1) | (level == kLevelFull ? 0 : 1)); }
    // the level somebody is saying now, or -1 (nobody, or one that has gone)
    inline int levelSaid (int32_t word, int64_t nowUs)
    {
        const int64_t age = ((nowUs / 1000000) & 0x3fffffff) - (int64_t) ((uint32_t) word >> 1);
        return word != 0 && age >= 0 && age <= 2 ? (word & 1) : -1;
    }

    // One Masonry's side of it. Its own news (it joined the room, or its level was changed) always goes out; otherwise it leaves another Masonry's
    // different level alone while that one is there, so two of them in one room do not make Hollow's tail go up and down.
    struct LevelTeller
    {
        void left() { toldRoom = 0; }
        void tell (std::atomic<int32_t>& word, int room, int level, int64_t nowUs)
        {
            const int said = levelSaid (word.load(), nowUs);
            if (room == toldRoom && level == toldLevel && said >= 0 && said != level) return;
            toldRoom = room; toldLevel = level;
            word.store (levelWord (nowUs, level));
        }
        int toldRoom = 0, toldLevel = -1;
    };
}
