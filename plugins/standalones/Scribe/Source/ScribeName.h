#pragma once

// ScribeName.h: builds UCS file names. Plain C++ (no JUCE).
//
//   CatID(-UserCategory)_(VendorCategory-)FXName_CreatorID_SourceID(_UserData).wav
//   GUNRif_Rifle Close_APK_Library_01.wav
//
// The pattern is from the UCS filename convention as remembered; the spec page could not be fetched when this was
// written, so check it against universalcategorysystem.com before release. The category list is SkUcs.h (v8.2.1).

#include "SummonerKit/SkUcs.h"
#include <algorithm>
#include <string>
#include <vector>

namespace scribe
{
    struct Fields
    {
        std::string catId, userCategory, vendorCategory, fxName, creatorId, sourceId, userData;
        std::string description, keywords;   // metadata only (iXML); never part of the file name
        bool numbering = true;      // append " 01", " 02"... to FXName when more than one file
        int  startNumber = 1;
        int  digits = 2;
    };

    // Characters that cannot go in a file name, and the two UCS separators ('_' and '-' inside a field would break
    // the parsing), become a space or are dropped. Runs of spaces collapse; ends are trimmed.
    inline std::string clean (const std::string& s)
    {
        std::string o;
        for (char c : s)
        {
            if (c == '_' || c == '-' || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"'
                || c == '<' || c == '>' || c == '|' || (unsigned char) c < 32) c = ' ';
            if (c == ' ' && (o.empty() || o.back() == ' ')) continue;
            o += c;
        }
        while (! o.empty() && o.back() == ' ') o.pop_back();
        return o;
    }

    inline std::string number (int n, int digits)
    {
        std::string d = std::to_string (n < 0 ? 0 : n);
        while ((int) d.size() < digits) d = "0" + d;
        return d;
    }

    // One name without extension. index is 0-based within the batch; count is the batch size.
    inline std::string build (const Fields& f, int index, int count)
    {
        std::string out = f.catId;                         // CatID is kept as written (CamelCase, e.g. GUNRif)
        const auto uc = clean (f.userCategory);
        if (! uc.empty()) out += "-" + uc;
        out += "_";
        const auto vc = clean (f.vendorCategory);
        if (! vc.empty()) out += vc + "-";
        auto fx = clean (f.fxName);
        if (f.numbering && count > 1) fx += (fx.empty() ? "" : " ") + number (f.startNumber + index, f.digits);
        out += fx + "_" + clean (f.creatorId) + "_" + clean (f.sourceId);
        const auto ud = clean (f.userData);
        if (! ud.empty()) out += "_" + ud;
        return out;
    }

    // What is missing for a valid name (empty = fine).
    inline std::string problem (const Fields& f)
    {
        if (sk::ucs::find (f.catId) < 0) return "Pick a category (CatID).";
        if (clean (f.fxName).empty() && ! f.numbering) return "FX name is empty.";
        if (clean (f.fxName).empty()) return "FX name is empty.";
        if (clean (f.creatorId).empty()) return "Creator ID is empty.";
        if (clean (f.sourceId).empty()) return "Source ID is empty.";
        return {};
    }

    // Names for a batch; a clash (two identical names) gets a trailing counter in the FX name position is not tried:
    // clashes are reported instead, so nothing is silently renamed. Returns the indices that clash.
    inline std::vector<int> clashes (const std::vector<std::string>& names)
    {
        std::vector<int> bad;
        for (size_t i = 0; i < names.size(); ++i)
            for (size_t j = 0; j < names.size(); ++j)
                if (i != j && names[i] == names[j]) { bad.push_back ((int) i); break; }
        return bad;
    }

    // Search the list: every word must appear in the CatID, category, sub-category (case-blind). Best first.
    inline std::vector<int> search (const std::string& query)
    {
        auto low = [] (std::string s) { for (auto& c : s) c = sk::ucs::lowerChar (c); return s; };
        std::vector<std::string> words;
        std::string w;
        for (char c : low (query)) { if (c == ' ') { if (! w.empty()) words.push_back (w); w.clear(); } else w += c; }
        if (! w.empty()) words.push_back (w);

        std::vector<std::pair<int, int>> hit;     // (score, index)
        const int n = (int) (sizeof (sk::ucs::kList) / sizeof (sk::ucs::kList[0]));
        for (int i = 0; i < n; ++i)
        {
            const auto& e = sk::ucs::kList[i];
            const auto id = low (e.id), cat = low (e.category), sub = low (e.sub);
            int score = 0;
            bool all = true;
            for (const auto& x : words)
            {
                if (id.find (x) == 0) score += 4;
                else if (sub.find (x) == 0 || cat.find (x) == 0) score += 3;
                else if (id.find (x) != std::string::npos || sub.find (x) != std::string::npos || cat.find (x) != std::string::npos) score += 1;
                else { all = false; break; }
            }
            if (all) hit.push_back ({ -score, i });
        }
        std::stable_sort (hit.begin(), hit.end());
        std::vector<int> out;
        for (auto& h : hit) out.push_back (h.second);
        return out;
    }

    // ---- reading a name back (the CHECK tab) -------------------------------------------------------------------
    struct Lint { bool ok = false; std::string message; Fields f; };

    inline std::vector<std::string> splitOn (const std::string& s, char sep)
    {
        std::vector<std::string> out; std::string cur;
        for (char c : s) { if (c == sep) { out.push_back (cur); cur.clear(); } else cur += c; }
        out.push_back (cur);
        return out;
    }

    // Is this file name (without extension) a UCS name?  CatID(-User)_(Vendor-)FX_Creator_Source(_UserData)
    inline Lint lint (const std::string& stem)
    {
        Lint r;
        auto parts = splitOn (stem, '_');
        if (parts.size() < 4) { r.message = "Needs at least four parts: CatID_FXName_CreatorID_SourceID."; return r; }
        if (parts.size() > 5) { r.message = "Too many underscores: only one User data part may follow the SourceID."; return r; }
        std::string cat = parts[0];
        if (auto d = cat.find ('-'); d != std::string::npos) { r.f.userCategory = cat.substr (d + 1); cat = cat.substr (0, d); }
        if (sk::ucs::find (cat) < 0) { r.message = "'" + cat + "' is not a CatID in the UCS list."; return r; }
        r.f.catId = sk::ucs::kList[sk::ucs::find (cat)].id;
        std::string fx = parts[1];
        if (auto d = fx.find ('-'); d != std::string::npos) { r.f.vendorCategory = fx.substr (0, d); fx = fx.substr (d + 1); }
        r.f.fxName = fx; r.f.creatorId = parts[2]; r.f.sourceId = parts[3];
        if (parts.size() == 5) r.f.userData = parts[4];
        if (clean (r.f.fxName).empty()) { r.message = "The FX name is empty."; return r; }
        if (clean (r.f.creatorId).empty()) { r.message = "The Creator ID is empty."; return r; }
        if (clean (r.f.sourceId).empty()) { r.message = "The Source ID is empty."; return r; }
        r.ok = true;
        return r;
    }

    // A short FX name from an old file name: "door_creak_03" -> "door creak". A UCS name gives its FX name.
    inline std::string fxFromFilename (const std::string& stem)
    {
        if (auto l = lint (stem); l.ok) return l.f.fxName;
        std::string t;
        for (char c : stem) t += (c == '_' || c == '-' || c == '.') ? ' ' : c;
        std::vector<std::string> words; std::string w;
        for (char c : t + " ") { if (c == ' ') { if (! w.empty()) words.push_back (w); w.clear(); } else w += c; }
        if (words.size() > 1 && sk::ucs::find (words[0]) >= 0) words.erase (words.begin());     // a CatID in front
        auto allDigits = [] (const std::string& x) { return ! x.empty() && std::all_of (x.begin(), x.end(), [] (char c) { return c >= '0' && c <= '9'; }); };
        while (words.size() > 1 && allDigits (words.back())) words.pop_back();
        std::string out;
        for (auto& x : words) out += (out.empty() ? "" : " ") + x;
        return clean (out);
    }

    // The categories a file name most likely belongs to (best first, at most n). Words are matched against the
    // CatID, category and sub-category names: an exact word counts most, a prefix less, a substring least.
    inline std::vector<int> guess (const std::string& stem, int n = 3)
    {
        auto low = [] (std::string s) { for (auto& c : s) c = sk::ucs::lowerChar (c); return s; };
        std::vector<std::string> words; std::string w;
        for (size_t i = 0; i <= stem.size(); ++i)
        {
            const char c = i < stem.size() ? stem[i] : ' ';
            const bool alnum = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
            const bool camel = alnum && ! w.empty() && c >= 'A' && c <= 'Z' && w.back() >= 'a' && w.back() <= 'z';
            if (! alnum || camel) { if (w.size() >= 3) words.push_back (low (w)); w.clear(); }
            if (alnum) w += c;
        }
        std::vector<std::pair<float, int>> hit;
        const int count = (int) (sizeof (sk::ucs::kList) / sizeof (sk::ucs::kList[0]));
        for (int i = 0; i < count; ++i)
        {
            const auto& e = sk::ucs::kList[i];
            const auto id = low (e.id), cat = low (e.category), sub = low (e.sub);
            float score = 0;
            for (auto x : words)
            {
                bool digits = true; for (char c : x) if (c < '0' || c > '9') digits = false;
                if (digits) continue;
                std::string sing = (x.size() > 3 && x.back() == 's') ? x.substr (0, x.size() - 1) : x;
                float best = 0;
                for (const auto& v : { x, sing })
                {
                    if (id == v || sub == v) best = std::max (best, 6.0f);
                    else if (cat == v || cat == v + "s") best = std::max (best, 5.0f);
                    else if (sub.find (v) == 0 || cat.find (v) == 0) best = std::max (best, 3.0f);
                    else if (sub.find (v) != std::string::npos || cat.find (v) != std::string::npos) best = std::max (best, 1.0f);
                }
                score += best;
            }
            if (score > 0 && sub == "misc") score -= 0.5f;
            if (score > 0) hit.push_back ({ -score, i });
        }
        if (auto l = lint (stem); l.ok) hit.push_back ({ -100.0f, sk::ucs::find (l.f.catId) });   // already named: its own CatID first
        std::stable_sort (hit.begin(), hit.end());
        std::vector<int> out;
        for (auto& h : hit) { if ((int) out.size() >= n) break; if (std::find (out.begin(), out.end(), h.second) == out.end()) out.push_back (h.second); }
        return out;
    }
}
