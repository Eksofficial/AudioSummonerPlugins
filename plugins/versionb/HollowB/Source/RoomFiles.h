#pragma once

// RoomFiles.h - file helpers for the room link between Masonry and Hollow.
// A room is the text of sk::room::toText (SkRoom.h). It is saved as a `*.room`
// file, and every SAVE ROOM also writes the same text to the shared "last room"
// file, which USE LAST ROOM reads in either plugin:
//   <userApplicationDataDirectory>/Audio Summoner/LastRoom.room
// (Application Support on macOS, like the settings and user presets).
// Nothing here throws; every function reports failure with its return value.
// Message thread only.

#include <juce_core/juce_core.h>

namespace roomfiles
{
    constexpr juce::int64 kMaxBytes = 1 << 20;   // same 1 MB limit as sk::room::fromText

    inline juce::File lastRoomFile()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        dir = dir.getChildFile ("Application Support");
       #endif
        return dir.getChildFile ("Audio Summoner").getChildFile ("LastRoom.room");
    }

    // Writes `text` (creating the folder). false on any failure.
    inline bool writeText (const juce::File& f, const juce::String& text)
    {
        try
        {
            if (f == juce::File() || text.isEmpty()) return false;
            if (! f.getParentDirectory().createDirectory().wasOk()) return false;
            return f.replaceWithText (text, false, false, "\n");
        }
        catch (...) { return false; }
    }

    // Reads a whole small text file. false if it is missing, too big or unreadable.
    inline bool readText (const juce::File& f, juce::String& text)
    {
        try
        {
            if (! f.existsAsFile() || f.getSize() > kMaxBytes) return false;
            juce::FileInputStream in (f);
            if (in.failedToOpen()) return false;
            text = in.readEntireStreamAsString();
            return true;
        }
        catch (...) { return false; }
    }

    inline bool writeLastRoom (const juce::String& text)  { return writeText (lastRoomFile(), text); }
    inline bool lastRoomExists()                           { try { return lastRoomFile().existsAsFile(); } catch (...) { return false; } }
    inline bool readLastRoom (juce::String& text)          { return readText (lastRoomFile(), text); }

    // Where a chooser starts.
    inline juce::File defaultFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    }

    inline juce::File withRoomExtension (const juce::File& f)
    {
        return f.hasFileExtension ("room") ? f : f.getParentDirectory().getChildFile (f.getFileName() + ".room");
    }
}
