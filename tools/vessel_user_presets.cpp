// Writes Vessel factory presets as user-preset files (.aspreset), so a build that already exists can load them with no rebuild:
// drop the files into  Mac: ~/Library/Application Support/Audio Summoner/Presets/Vessel/   Windows: %APPDATA%\Audio Summoner\Presets\Vessel\
// then reopen the preset menu. Build and run from the repo root:
//   g++ -std=c++17 -I Common/Source/SummonerKit -I plugins/alternative/Vessel/Source tools/vessel_user_presets.cpp -o vup
//   ./vup <out dir> [names.txt]      names.txt: one preset name per line (only those are written); none = all
#include "VesselParams.h"
#include <cstdio>
#include <fstream>
#include <set>
#include <string>
int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    std::set<std::string> only;
    if (argc > 2) { std::ifstream f (argv[2]); std::string l; while (std::getline (f, l)) if (! l.empty()) only.insert (l); }
    int n = 0;
    for (auto& p : vsl::presets())
    {
        if (! only.empty() && ! only.count (p.name)) continue;
        std::string fn = p.name; for (auto& c : fn) if (c == ':' || c == '/' || c == '\\') c = '-';
        std::ofstream o (std::string (argv[1]) + "/" + fn + ".aspreset");
        const auto v = sk::presetValues (p, vsl::kParams, vsl::kNumParams);
        o << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\n<AudioSummonerPreset plugin=\"Vessel\" name=\"" << p.name << "\" version=\"1\" seed=\"0\">\n";
        for (int i = 0; i < vsl::kNumParams; ++i) o << "  <Param id=\"" << vsl::kParams[i].id << "\" value=\"" << v[(size_t) i] << "\"/>\n";
        o << "</AudioSummonerPreset>\n";
        ++n;
    }
    std::printf ("%d presets\n", n);
}
