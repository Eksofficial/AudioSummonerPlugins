#pragma once

// ScribeWav.h: copies a WAV file and puts (or replaces) an iXML chunk with the UCS fields. Plain C++17 (no JUCE).
// The audio and every other chunk are copied byte for byte; only iXML is added or replaced. RF64 and WAVs with
// an unknown (0xFFFFFFFF) chunk size are not touched: the caller gets an error and can copy the file as it is.
//
// The tag names (USER_CATEGORY, USER_CATID ...) are the ones library tools read for UCS, written from memory:
// check them against the UCS metadata notes before release.

#include "ScribeName.h"
#include <cstdint>
#include <filesystem>
#include <fstream>

namespace scribe
{
    inline std::string xmlEscape (const std::string& s)
    {
        std::string o;
        for (char c : s)
            switch (c) { case '&': o += "&amp;"; break; case '<': o += "&lt;"; break; case '>': o += "&gt;"; break; default: o += c; }
        return o;
    }

    inline std::string buildIxml (const Fields& f)
    {
        const int i = sk::ucs::find (f.catId);
        auto tag = [] (const char* name, const std::string& v) { return v.empty() ? std::string() : std::string ("<") + name + ">" + xmlEscape (v) + "</" + name + ">"; };
        std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<BWFXML><IXML_VERSION>1.61</IXML_VERSION>";
        if (i >= 0)
        {
            auto title = [] (std::string s) { bool up = true; for (auto& c : s) { if (c >= 'A' && c <= 'Z' && ! up) c = (char) (c - 'A' + 'a'); up = (c == ' '); } return s; };
            x += tag ("USER_CATEGORY", title (sk::ucs::kList[i].category)) + tag ("USER_SUBCATEGORY", title (sk::ucs::kList[i].sub)) + tag ("USER_CATID", sk::ucs::kList[i].id);
        }
        x += tag ("USER_FXNAME", clean (f.fxName)) + tag ("USER_DESCRIPTION", f.description) + tag ("USER_KEYWORDS", f.keywords)
           + tag ("USER_USERCATEGORY", clean (f.userCategory)) + tag ("USER_VENDORCATEGORY", clean (f.vendorCategory))
           + tag ("USER_CREATORID", clean (f.creatorId)) + tag ("USER_SOURCEID", clean (f.sourceId)) + tag ("USER_USERDATA", clean (f.userData))
           + "</BWFXML>\n";
        return x;
    }

    namespace detail
    {
        inline uint32_t rd32 (const unsigned char* p) { return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24); }
        inline void wr32 (unsigned char* p, uint32_t v) { p[0] = (unsigned char) v; p[1] = (unsigned char) (v >> 8); p[2] = (unsigned char) (v >> 16); p[3] = (unsigned char) (v >> 24); }
    }

    // src and dst must differ. On failure the partly written dst is removed and err says why.
    inline bool rewriteIxml (const std::filesystem::path& src, const std::filesystem::path& dst, const std::string& xml, std::string& err)
    {
        using namespace detail;
        auto fail = [&] (const std::string& m) { err = m; std::error_code ec; std::filesystem::remove (dst, ec); return false; };
        std::ifstream in (src, std::ios::binary);
        if (! in) { err = "Cannot open the file."; return false; }
        std::ofstream out (dst, std::ios::binary | std::ios::trunc);
        if (! out) { err = "Cannot write the copy."; return false; }

        unsigned char h[12];
        if (! in.read ((char*) h, 12)) return fail ("Not a WAV file.");
        if (std::memcmp (h, "RIFF", 4) != 0 || std::memcmp (h + 8, "WAVE", 4) != 0)
            return fail (std::memcmp (h, "RF64", 4) == 0 ? "RF64 files cannot take metadata here." : "Not a WAV file.");
        out.write ((const char*) h, 12);
        uint64_t written = 4;                                  // RIFF size counts everything after the first 8 bytes ("WAVE" is 4 of them)

        std::vector<char> buf (1 << 20);
        for (;;)
        {
            unsigned char ch[8];
            if (! in.read ((char*) ch, 8)) break;              // end of the chunks
            const uint32_t size = rd32 (ch + 4);
            if (size == 0xFFFFFFFFu) return fail ("This WAV has an open-ended size and cannot take metadata here.");
            const uint64_t padded = (uint64_t) size + (size & 1u);
            if (std::memcmp (ch, "iXML", 4) == 0) { in.seekg ((std::streamoff) padded, std::ios::cur); continue; }   // replaced below
            out.write ((const char*) ch, 8);
            uint64_t left = padded;
            while (left > 0)
            {
                const auto n = (std::streamsize) std::min<uint64_t> (left, buf.size());
                in.read (buf.data(), n);
                if (in.gcount() != n)
                {
                    if (padded - left + (uint64_t) in.gcount() >= size) { out.write (buf.data(), in.gcount()); left = 0; written += 8 + padded; goto done; }   // only the pad byte is missing
                    return fail ("The WAV is cut short.");
                }
                out.write (buf.data(), n);
                left -= (uint64_t) n;
            }
            written += 8 + padded;
        }
        done:
        {
            unsigned char ch[8];
            std::memcpy (ch, "iXML", 4);
            wr32 (ch + 4, (uint32_t) xml.size());
            out.write ((const char*) ch, 8);
            out.write (xml.data(), (std::streamsize) xml.size());
            written += 8 + xml.size();
            if (xml.size() & 1u) { out.put ('\0'); ++written; }
        }
        if (written > 0xFFFFFFFFull) return fail ("The file is too big for a plain WAV header.");
        unsigned char sz[4];
        wr32 (sz, (uint32_t) written);
        out.seekp (4);
        out.write ((const char*) sz, 4);
        out.flush();
        if (! out) return fail ("Writing the copy failed (disk full?).");
        return true;
    }
}
