#pragma once
// Cabal: builds the control table of CabalParams.h once. Ids are fixed for good after the first release.
#include "CabalParams.h"

namespace cnc
{
    namespace names
    {
        #define CNC_LIST(n, ...) inline const char* const n[] = { __VA_ARGS__ };
        CNC_LIST (engine, "Relic","Codex","Dust","Iron","Strings","Breath","Choir","Flame","Idol","Witness","Legion","Geiger","Noise","Empty")
        CNC_LIST (subShape, "Sine","Triangle","Square","Saw")
        CNC_LIST (filter, "Ladder low-pass 24","Ladder low-pass 12","Ladder band-pass","Ladder high-pass","OTA low-pass 24","OTA low-pass 12","OTA band-pass","OTA high-pass",
                  "State low-pass","State high-pass","State notch","State low to high","Comb plus","Comb minus","Struck body","Pipe","Vowel, Ah to Oh","Vowel, Ee to Oo","Whisper","Growl","Phaser 4","Phaser 8","Crushed ladder","Telephone","Frequency shifter","Wide morph")
        CNC_LIST (routing, "Series","Parallel","Left, right")
        CNC_LIST (over, "Draft","Normal","High","Best")
        CNC_LIST (overRender, "As live","High","Best")
        CNC_LIST (poly, "Poly","Mono","Legato")
        CNC_LIST (steal, "Oldest","Quietest","Lowest","None")
        CNC_LIST (same, "Restart","Add a voice")
        CNC_LIST (feel, "Straight","Triplet","Dotted")
        CNC_LIST (shape, "Drawn","Sine","Triangle","Saw","Square")
        CNC_LIST (lfoMode, "Free","Retrig","Once")
        CNC_LIST (padMode, "By hand","Path","Follow")
        CNC_LIST (repeat, "Loop","Once","Back and forth")
        CNC_LIST (start, "With host","With note","Free")
        CNC_LIST (lane, "Main","Send A","Send B")
        CNC_LIST (chSync, "Free","4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16")
        CNC_LIST (grSync, "Free","1/4","1/8","1/16","1/32")
        CNC_LIST (pick, "Before amp","After amp","After filter")
        CNC_LIST (tieNotes, "Each its own","All together","Newest")
        CNC_LIST (stereo, "Both","Mid only")
        CNC_LIST (eqType, "Low cut","Low shelf","Bell","Notch","High shelf","High cut")
        CNC_LIST (eqChan, "L R","Mid","Side")
        CNC_LIST (key, "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B")
        CNC_LIST (mode, "Ionian","Dorian","Phrygian","Lydian","Mixolydian","Aeolian","Locrian","Harmonic minor","Chromatic")
        CNC_LIST (chord, "Triad","Seventh","Ninth","Eleventh","Thirteenth","Sus 2","Sus 4","Custom")
        CNC_LIST (voicing, "Close","Open","Drop 2","Spread")
        CNC_LIST (strum, "Down","Up","Turns","All at once")
        CNC_LIST (order, "Up","Down","Up and down","As played","Random","Chord")
        CNC_LIST (rate, "1/64","1/32","1/16","1/8","1/4","1/2","1 bar","2 bars","4 bars","8 bars","16 bars","32 bars")
        CNC_LIST (notesTo, "All","Split","Rotate","Random")
        CNC_LIST (mpe, "Off","Lower","Upper","Both")
        CNC_LIST (pattern, "A","B","C","D","E","F","G","H")
        #undef CNC_LIST
    }

    struct Table
    {
        std::vector<sk::ParamInfo> t; std::deque<std::string> s;
        const char* keep (const std::string& x) { s.push_back (x); return s.back().c_str(); }
        void c (const std::string& id, const std::string& nm, float lo, float hi, float def, const char* unit = "", int dec = 0, float centre = 0)
        { t.push_back (sk::cont (keep (id), keep (nm), lo, hi, dec == 0 && hi - lo <= 128 && centre == 0 && unit[0] == 0 ? 1.0f : 0.0f, def, dec, unit, centre)); }
        void b (const std::string& id, const std::string& nm, bool def) { t.push_back (sk::toggle (keep (id), keep (nm), def)); }
        template <int N> void o (const std::string& id, const std::string& nm, const char* const (&l)[N], int def) { t.push_back (sk::choice (keep (id), keep (nm), l, def)); }
        static std::string n2 (int i) { char q[8]; std::snprintf (q, sizeof q, "%02d", i); return q; }
        static std::string n (int i) { return std::to_string (i); }

        Table()
        {
            t.reserve ((size_t) kNumControls);
            for (int l = 1; l <= kLayers; ++l)
            {
                const auto i = "l" + n (l) + "_"; const auto N = "L" + n (l) + " ";
                for (int d = 1; d <= kDials; ++d) { t.push_back (sk::cont (keep (i + "d" + n2 (d)), keep (N + "Dial " + n (d)), 0, 1, 0, l == 1 ? unwarp (kDial[eIdol][d - 1].def, kDial[eIdol][d - 1].lo, kDial[eIdol][d - 1].hi, kDial[eIdol][d - 1].centre) : 0.5f, 3, "")); }
                c (i + "level", N + "Level", -60, 6, 0, "dB", 1, -12); c (i + "pan", N + "Pan", -100, 100, 0, "%"); c (i + "f1f2", N + "F1 / F2", 0, 100, 0, "%"); c (i + "drive", N + "Drive", 0, 24, 0, "dB", 1);
                c (i + "oct", N + "Octave", -4, 4, 0); c (i + "semi", N + "Semitone", -12, 12, 0); c (i + "fine", N + "Fine", -100, 100, 0, "ct", 1); c (i + "key", N + "Key follow", 0, 200, 100, "%");
                c (i + "a", N + "Attack", 0, 20, 0.002f, "s", 3, 0.5f); c (i + "d", N + "Decay", 0.001f, 30, 0.5f, "s", 3, 1); c (i + "s", N + "Sustain", 0, 100, 100, "%"); c (i + "r", N + "Release", 0.001f, 30, 0.2f, "s", 3, 1);
                c (i + "voices", N + "Unison voices", 1, 8, 1); c (i + "detune", N + "Detune", 0, 100, 14, "ct", 1, 20); c (i + "blend", N + "Blend", 0, 100, 60, "%"); c (i + "width", N + "Unison width", 0, 100, 80, "%");
                b (i + "mute", N + "Mute", false); b (i + "solo", N + "Solo", false);
            }
            for (int f = 1; f <= 2; ++f)
            {
                const auto i = "f" + n (f) + "_"; const auto N = "Filter " + n (f) + " ";
                c (i + "cutoff", N + "Cutoff", 20, 20000, 20000, "Hz", 0, 640); c (i + "reso", N + "Reso", 0, 100, 0, "%"); c (i + "drive", N + "Drive", 0, 24, 0, "dB", 1); c (i + "own", N + "Character", 0, 100, 0, "%");
                c (i + "mix", N + "Mix", 0, 100, 100, "%"); c (i + "pan", N + "Pan", -100, 100, 0, "%"); c (i + "level", N + "Level", -24, 12, 0, "dB", 1); c (i + "key", N + "Key follow", 0, 200, 0, "%");
            }
            c ("f_balance", "Filter balance", 0, 100, 50, "%");
            const char* mac[] = { "Light","Swell","Air","Closeness","Age","Grit","Drift","Depths" };
            for (int m = 0; m < 8; ++m) c ("mac" + n (m + 1), std::string ("Macro ") + n (m + 1) + " " + mac[m], 0, 100, 0, "%");
            c ("pad_x", "Mix pad X", -1, 1, 0, "", 3); c ("pad_y", "Mix pad Y", -1, 1, 0, "", 3); c ("pad_close", "Pad closeness", 0, 100, 0, "%"); c ("pad_spread", "Pad spread", 0, 100, 0, "%");
            c ("pad_smooth", "Pad smooth", 0, 2, 0.12f, "s", 3, 0.2f); c ("pad_floor", "Pad floor", -60, 0, -60, "dB", 1); c ("pad_depth", "Pad depth", 0, 100, 100, "%");
            fx();
            c ("send_a", "Send A", -60, 6, -60, "dB", 1, -12); c ("return_a", "Return A", -60, 6, 0, "dB", 1, -12); c ("send_b", "Send B", -60, 6, -60, "dB", 1, -12); c ("return_b", "Return B", -60, 6, 0, "dB", 1, -12);
            c ("fx_mix", "Effects mix", 0, 100, 100, "%"); c ("fx_out", "Effects output", -24, 12, 0, "dB", 1);
            for (int e = 2; e <= 4; ++e)
            {
                const auto i = "env" + n (e) + "_"; const auto N = "Env " + n (e) + " ";
                c (i + "delay", N + "Delay", 0, 10, 0, "s", 3, 0.5f); c (i + "a", N + "Attack", 0, 20, 0.01f, "s", 3, 0.5f); c (i + "hold", N + "Hold", 0, 10, 0, "s", 3, 0.5f); c (i + "d", N + "Decay", 0.001f, 30, 0.6f, "s", 3, 1);
                c (i + "s", N + "Sustain", 0, 100, 50, "%"); c (i + "r", N + "Release", 0.001f, 30, 0.4f, "s", 3, 1); c (i + "curve", N + "Curve", -100, 100, 30, "", 0); c (i + "vel", N + "Velocity", 0, 100, 0, "%");
            }
            for (int f = 1; f <= 6; ++f) { const auto i = "lfo" + n (f) + "_"; const auto N = "LFO " + n (f) + " "; c (i + "rate", N + "Rate", 0.01f, 50, 1, "Hz", 2, 1.5f); c (i + "depth", N + "Depth", 0, 100, 100, "%"); }
            c ("main", "Main", -60, 12, 0, "dB", 1, -8); c ("ceiling", "Ceiling", -24, 0, -1.2f, "dB", 1);
            for (int k = 1; k <= kTies; ++k) { const auto i = "t" + n2 (k) + "_"; const auto N = "Tie " + n (k) + " "; b (i + "on", N + "On", false); c (i + "amount", N + "Amount", -100, 100, 50, "%"); c (i + "tone", N + "Tone", 100, 18000, 18000, "Hz", 0, 1400); c (i + "dial3", N + "Dial 3", 0, 1, 0.5f, "", 3); }
            for (int r = 1; r <= kRows; ++r) c ("m" + n2 (r) + "_amount", "Matrix " + n (r) + " amount", -100, 100, 0, "%");
            c ("f1_spread", "Filter 1 Spread", 0, 100, 0, "%"); c ("f2_spread", "Filter 2 Spread", 0, 100, 0, "%");      // added after the matrix, so the older ids keep their places
            c ("mod_amount", "Modulation amount", 0, 200, 100, "%");
#if CABAL_FX
            c ("in_level", "Input Level", -60, 12, 0, "dB", 1, -8); c ("in_pan", "Input Pan", -100, 100, 0, "%"); c ("in_filter", "Input to filters", 0, 100, 0, "%"); b ("in_mute", "Input Mute", false); b ("in_solo", "Input Solo", false);
            b ("in_trig", "Input strikes notes", false); c ("in_thresh", "Trigger threshold", -60, 0, -24, "dB", 1); c ("in_hold", "Trigger hold", 5, 4000, 120, "ms", 0, 250); c ("in_mix", "Mix", 0, 100, 100, "%");
#endif
            fxMore();
            soft();
        }

        void fxMore()      // the effects' later dials, in the order of kFxMore
        {
            auto d = [this] (const std::string& id, const std::string& nm, float lo, float hi, float def, const char* u, int dec = 0, float ce = 0) { c ("fx_" + id, nm, lo, hi, def, u, dec, ce); };
            d ("drive_lowamt", "Drive lows", -24, 24, 0, "dB", 1); d ("drive_midamt", "Drive mids", -24, 24, 0, "dB", 1); d ("drive_highamt", "Drive highs", -24, 24, 0, "dB", 1); d ("drive_x1", "Drive low split", 60, 1000, 250, "Hz", 0, 250); d ("drive_x2", "Drive high split", 1000, 12000, 2500, "Hz", 0, 3000);
            o ("fx_chorus_sync", "Chorus sync", names::chSync, 0);
            static const char* const bandN[4] = { "low", "low mid", "high mid", "high" };
            for (int k = 0; k < 4; ++k) d ("trans_a" + n (k + 1), std::string ("Transient ") + bandN[k] + " attack", -15, 15, 0, "dB", 1);
            for (int k = 0; k < 4; ++k) d ("trans_s" + n (k + 1), std::string ("Transient ") + bandN[k] + " sustain", -15, 15, 0, "dB", 1);
            for (int k = 1; k <= 8; ++k) d ("eq" + n (k) + "_range", "EQ " + n (k) + " dynamic range", -18, 18, 0, "dB", 1);
            for (int k = 1; k <= 8; ++k) d ("eq" + n (k) + "_thresh", "EQ " + n (k) + " dynamic threshold", -60, 0, -24, "dB", 1);
            b ("fx_comp_auto", "Comp auto makeup", false);
            d ("tape_spin", "Tape spin back", 0, 100, 0, "%");
            for (int k = 1; k <= 4; ++k) b ("fx_delay" + n (k) + "_rev", "Delay " + n (k) + " reverse", false);
            for (int k = 1; k <= 4; ++k) d ("delay" + n (k) + "_tone", "Delay " + n (k) + " tone", -100, 100, 0, "%");
            d ("grain_pitch", "Grain pitch", -24, 24, 0, "st", 1); d ("grain_fb", "Grain feedback", 0, 95, 0, "%"); o ("fx_grain_sync", "Grain sync", names::grSync, 0);
            d ("after_noise", "Afterimage noise", 0, 100, 0, "%");
            b ("fx_rev_freeze", "Reverb freeze", false); d ("rev_shimmer", "Reverb shimmer", 0, 100, 0, "%"); d ("rev_duck", "Reverb ducking", 0, 100, 0, "%");
        }
        void fx()
        {
            auto on = [this] (const char* id, const char* nm) { b (std::string ("fx_") + id + "_on", std::string (nm) + " on", false); };
            auto d = [this] (const char* id, const char* nm, float lo, float hi, float def, const char* u, int dec = 0, float ce = 0) { c (std::string ("fx_") + id, nm, lo, hi, def, u, dec, ce); };
            on ("drive","Drive"); d("drive_amt","Drive",0,40,6,"dB",1); d("drive_bias","Drive bias",-100,100,0,"%"); d("drive_low","Drive low keep",20,500,20,"Hz",0,100); d("drive_tone","Drive tone",500,20000,20000,"Hz",0,4000); d("drive_out","Drive output",-24,12,0,"dB",1); d("drive_mix","Drive mix",0,100,100,"%");
            on ("chorus","Chorus"); d("chorus_voices","Chorus voices",1,8,4,""); d("chorus_rate","Chorus rate",0.01f,10,0.4f,"Hz",2,0.6f); d("chorus_depth","Chorus depth",0,20,3,"ms",1,4); d("chorus_delay","Chorus delay",0.5f,40,9,"ms",1,10); d("chorus_fb","Chorus feedback",-95,95,0,"%"); d("chorus_detune","Chorus detune",0,50,6,"ct",1); d("chorus_width","Chorus width",0,100,100,"%"); d("chorus_mix","Chorus mix",0,100,30,"%");
            on ("trans","Transient"); d("trans_a","Transient attack",-15,15,0,"dB",1); d("trans_s","Transient sustain",-15,15,0,"dB",1); d("trans_tilt","Transient tilt",-100,100,0,"%"); d("trans_drive","Transient drive",0,100,0,"%"); d("trans_out","Transient output",-24,12,0,"dB",1); d("trans_mix","Transient mix",0,100,100,"%");
            on ("eq","EQ"); const float hz[8] = { 30,110,290,720,1900,4200,9000,16500 };
            for (int k = 1; k <= 8; ++k) { const auto i = "eq" + n (k) + "_"; const auto N = "EQ " + n (k) + " "; d ((i + "freq").c_str(), (N + "freq").c_str(), 20,20000,hz[k-1],"Hz",0,640); d ((i + "gain").c_str(), (N + "gain").c_str(), -18,18,0,"dB",1); d ((i + "q").c_str(), (N + "Q").c_str(), 0.1f,20,1,"",2,1); }
            d("eq_scale","EQ scale",0,200,100,"%"); d("eq_out","EQ output",-24,12,0,"dB",1); d("eq_mix","EQ mix",0,100,100,"%");
            on ("comp","Compressor"); d("comp_thr","Comp threshold",-60,0,-18,"dB",1); d("comp_ratio","Comp ratio",1,20,3,": 1",1,4); d("comp_knee","Comp knee",0,24,6,"dB",1); d("comp_a","Comp attack",0.1f,200,12,"ms",1,12); d("comp_r","Comp release",5,2000,140,"ms",0,140); d("comp_key","Comp key cut",20,500,20,"Hz",0,100); d("comp_gain","Comp makeup",0,24,0,"dB",1); d("comp_x1","Comp low split",40,800,150,"Hz",0,200); d("comp_x2","Comp high split",800,12000,2500,"Hz",0,3000); d("comp_lo_thr","Comp low threshold",-30,30,0,"dB",1); d("comp_lo_drive","Comp low drive",0,30,0,"dB",1); d("comp_lo_gain","Comp low level",-24,12,0,"dB",1); d("comp_mid_thr","Comp mid threshold",-30,30,0,"dB",1); d("comp_mid_drive","Comp mid drive",0,30,0,"dB",1); d("comp_mid_gain","Comp mid level",-24,12,0,"dB",1); d("comp_hi_thr","Comp high threshold",-30,30,0,"dB",1); d("comp_hi_drive","Comp high drive",0,30,0,"dB",1); d("comp_hi_gain","Comp high level",-24,12,0,"dB",1); d("comp_mix","Comp mix",0,100,100,"%");
            on ("tape","Tape stop"); d("tape_stop","Tape stop time",0.03125f,4,2,"beats",3,0.5f); d("tape_hold","Tape hold",0.03125f,4,0.5f,"beats",3,0.5f); d("tape_start","Tape start time",0.03125f,4,0.5f,"beats",3,0.5f); d("tape_curve","Tape curve",-100,100,30,""); d("tape_lp","Tape low pass",0,100,50,"%"); d("tape_mix","Tape mix",0,100,100,"%");
            on ("delay","Delay"); const float tm[4] = { 1,0.75f,0.5f,2 };
            for (int k = 1; k <= 4; ++k) { const auto i = "delay" + n (k) + "_"; const auto N = "Delay " + n (k) + " "; d ((i + "time").c_str(), (N + "time").c_str(), 0.0625f,8,tm[k-1],"beats",3,1); d ((i + "level").c_str(), (N + "level").c_str(), 0,100,k == 1 ? 80.0f : 0.0f,"%"); d ((i + "pan").c_str(), (N + "pan").c_str(), -100,100,0,"%"); }
            d("delay_fb","Delay feedback",0,110,35,"%"); d("delay_lo","Delay low cut",20,2000,20,"Hz",0,150); d("delay_hi","Delay high cut",500,20000,20000,"Hz",0,4000); d("delay_duck","Delay ducking",-24,0,0,"dB",1); d("delay_wave","Delay waver",0,100,0,"%"); d("delay_width","Delay width",0,100,100,"%"); d("delay_mix","Delay mix",0,100,30,"%");
            on ("grain","Grain"); d("grain_size","Grain size",5,500,90,"ms",0,90); d("grain_dens","Grain density",1,200,28,"/s",0,28); d("grain_scat","Grain scatter",0,2000,300,"ms",0,300); d("grain_oct","Grain octaves",0,100,0,"%"); d("grain_rev","Grain reverse",0,100,0,"%"); d("grain_mix","Grain mix",0,100,30,"%");
            on ("after","Afterimage"); d("after_fade","Afterimage fade",0.1f,30,3,"s",2,3); d("after_smear","Afterimage smear",0,100,40,"%"); d("after_focus","Afterimage focus",-60,0,-38,"dB",1); d("after_bend","Afterimage bend",-100,100,0,"ct",1); d("after_tilt","Afterimage tilt",-12,12,0,"dB",1); d("after_mix","Afterimage mix",0,100,30,"%");
            on ("reverb","Reverb"); d("rev_size","Reverb size",2,80,25,"m",1,20); d("rev_decay","Reverb decay",0.1f,30,2.5f,"s",2,2.5f); d("rev_pre","Reverb pre-delay",0,250,15,"ms",0,40); d("rev_low","Reverb low decay",0.1f,4,1.2f,"x",2,1); d("rev_high","Reverb high decay",0.1f,4,0.5f,"x",2,1); d("rev_early","Reverb early",-60,0,-8,"dB",1); d("rev_motion","Reverb motion",0,100,20,"%"); d("rev_mix","Reverb mix",0,100,30,"%");
        }

        void soft()
        {
            using namespace names;
            for (int l = 1; l <= kLayers; ++l)
            {
                const auto i = "l" + n (l) + "s_"; const auto N = "L" + n (l) + " ";
                o (i + "engine", N + "Engine", engine, l == 1 ? eIdol : eEmpty);
                for (int k = 1; k <= kOpts; ++k) c (i + "opt" + n (k), N + "Option " + n (k), -100, 100, 0, "", 2);   // meaning per engine: docs/CABAL.md
                c (i + "delay", N + "Amp delay", 0, 10, 0, "s", 3, 0.5f); c (i + "hold", N + "Amp hold", 0, 10, 0, "s", 3, 0.5f); c (i + "curve", N + "Amp curve", -100, 100, 30); c (i + "vel", N + "Amp velocity", 0, 100, 55, "%");
                b (i + "sync", N + "Amp in beats", false); b (i + "loop", N + "Amp loop", false); b (i + "f1", N + "To filter 1", true); b (i + "f2", N + "To filter 2", false); b (i + "fx", N + "To effects", false); b (i + "dir", N + "Direct", false);
                c (i + "root", N + "Root key", 0, 127, 60); c (i + "rand", N + "Random start", 0, 100, 0, "%"); c (i + "klo", N + "Lowest key", 0, 127, 0); c (i + "khi", N + "Highest key", 0, 127, 127); c (i + "vlo", N + "Lowest velocity", 1, 127, 1); c (i + "vhi", N + "Highest velocity", 1, 127, 127);
                c (i + "az", N + "Angle", -180, 180, 0, "deg"); c (i + "dist", N + "Distance", 1, 8, 2, "m", 1); c (i + "wide", N + "Place width", 0, 180, 30, "deg"); c (i + "lfe", N + "To LFE", -60, 6, -60, "dB", 1); b (i + "notes", N + "Takes notes", true); b (i + "late", N + "Starts at delay", true);
                c (i + "sub", N + "Sub level", 0, 100, 0, "%"); c (i + "suboct", N + "Sub octaves down", 1, 3, 1); o (i + "subshape", N + "Sub shape", subShape, 0); c (i + "subdrive", N + "Sub drive", 0, 100, 0, "%");
            }
            for (int f = 1; f <= 2; ++f) { const auto i = "f" + n (f) + "s_"; const auto N = "Filter " + n (f) + " "; b (i + "on", N + "On", f == 1); o (i + "type", N + "Type", filter, f == 1 ? 0 : 16); }
            for (int e = 2; e <= 4; ++e) { const auto i = "env" + n (e) + "s_"; const auto N = "Env " + n (e) + " "; b (i + "sync", N + "In beats", false); b (i + "loop", N + "Loop", false); }
            for (int f = 1; f <= 6; ++f)
            {
                const auto i = "lfo" + n (f) + "s_"; const auto N = "LFO " + n (f) + " ";
                o (i + "shape", N + "Shape", shape, 1); c (i + "sync", N + "Synced rate", 0, 12, 0); o (i + "feel", N + "Feel", feel, 0); c (i + "phase", N + "Phase", 0, 360, 0, "deg"); c (i + "rise", N + "Rise", 0, 10, 0, "s", 2, 0.6f); c (i + "delay", N + "Delay", 0, 10, 0, "s", 2, 0.6f); c (i + "smooth", N + "Smooth", 0, 100, 0, "%"); o (i + "mode", N + "Start", lfoMode, 0); b (i + "voice", N + "Per voice", true);
            }
            for (int r = 1; r <= 2; ++r) { const auto i = "rnd" + n (r) + "s_"; const auto N = "Random " + n (r) + " "; c (i + "rate", N + "Rate", 0.05f, 50, 4, "Hz", 2, 4); c (i + "spread", N + "Spread", 0, 100, 100, "%"); c (i + "smooth", N + "Smooth", 0, 100, 0, "%"); c (i + "bias", N + "Bias", -100, 100, 0, "%"); c (i + "seed", N + "Seed", 1, 999, 117); b (i + "steps", N + "Stepped", true); c (i + "sync", N + "Synced rate", 0, 12, 0); }
            for (int q = 1; q <= 2; ++q) { const auto i = "seq" + n (q) + "s_"; const auto N = "Steps " + n (q) + " "; c (i + "steps", N + "Count", 1, 64, 16); o (i + "rate", N + "Rate", rate, 2); c (i + "swing", N + "Swing", 50, 75, 50, "%"); c (i + "smooth", N + "Smooth", 0, 100, 0, "%"); c (i + "depth", N + "Depth", 0, 100, 100, "%"); c (i + "phase", N + "Phase", 0, 360, 0, "deg"); o (i + "feel", N + "Feel", feel, 0); b (i + "both", N + "Both ways", false); b (i + "voice", N + "Per voice", false); }
            for (int k = 1; k <= kTies; ++k)
            {
                const auto i = "t" + n2 (k) + "s_"; const auto N = "Tie " + n (k) + " ";
                c (i + "dial4", N + "Dial 4", 0, 1, 0.5f, "", 3); c (i + "a", N + "Attack", 0, 500, 2, "ms", 1, 30); c (i + "hold", N + "Hold", 0, 500, 30, "ms", 0, 60); c (i + "r", N + "Release", 1, 5000, 30, "ms", 0, 150); c (i + "vel", N + "Velocity", 0, 100, 0, "%");
                c (i + "pre", N + "Before", -24, 24, 0, "dB", 1); c (i + "post", N + "After", -24, 24, 0, "dB", 1); c (i + "own", N + "Own", 0, 100, 100, "%"); c (i + "width", N + "Width", 0, 100, 100, "%");
                o (i + "pick", N + "Picked up", pick, 1); o (i + "notes", N + "Notes", tieNotes, 0); c (i + "lowcut", N + "Low cut", 20, 2000, 20, "Hz", 0, 150); c (i + "delay", N + "Delay", 0, 50, 0, "ms", 1); o (i + "stereo", N + "Stereo", stereo, 0); b (i + "mute", N + "Mute", false);
            }
            for (int f = 0; f < kFx; ++f) { const auto i = "fxs" + n (f + 1) + "_"; o (i + "lane", "Effect " + n (f + 1) + " lane", lane, 0); for (int k = 0; k < 3; ++k) c (i + "abc"[k], "Effect " + n (f + 1) + " option " + n (k + 1), 0, 32, 0); c (i + "low", "Effect " + n (f + 1) + " clean below", 20, 1000, 20, "Hz", 0, 150); c (i + "high", "Effect " + n (f + 1) + " clean above", 1000, 20000, 20000, "Hz", 0, 5000); }
            for (int k = 1; k <= 8; ++k) o ("eqs_type" + n (k), "EQ " + n (k) + " type", eqType, k == 1 ? 0 : k == 2 ? 1 : k == 7 ? 4 : k == 8 ? 5 : 2);
            for (int k = 1; k <= 8; ++k) o ("eqs_chan" + n (k), "EQ " + n (k) + " channel", eqChan, 0);
            // globals, in the order of enum Global
            o ("g_routing", "Filter routing", routing, 0); b ("g_match", "Match level", true); o ("g_fq", "Filter quality", over, 1); o ("g_dq", "Drive quality", over, 1); o ("g_poly", "Play", poly, 0); c ("g_voices", "Voices", 1, 32, 16); o ("g_steal", "When full, stop", steal, 1); o ("g_same", "Same note", same, 0);
            c ("g_glide", "Glide", 0, 5, 0, "s", 3, 0.3f); c ("g_drift", "Drift", 0, 100, 0, "%"); c ("g_spread", "Voice spread", 0, 100, 0, "%"); c ("g_velcurve", "Velocity curve", -100, 100, 0); c ("g_bend", "Bend range", 0, 24, 2); c ("g_a4", "Tuning", 400, 480, 440, "Hz", 1);
            o ("g_mpe", "MPE zone", mpe, 0); c ("g_mpebend", "MPE note bend", 0, 96, 48); c ("g_mpech", "MPE note channels", 1, 15, 15); o ("g_live", "Live quality", over, 1); o ("g_render", "Render quality", overRender, 2); b ("g_fine", "Fine modulation", false); c ("g_partials", "Most partials", 128, 512, 512, "", 1); c ("g_cpu", "CPU limit", 10, 100, 75, "%"); b ("g_stop", "Stop silent layers", true); b ("g_samernd", "Same random each play", true);
            o ("g_padmode", "Mix pad mode", padMode, 0); o ("g_padlen", "Pad length", rate, 8); c ("g_padspeed", "Pad speed", 0.25f, 4, 1, "x", 2); o ("g_padrep", "Pad repeat", repeat, 0); o ("g_padstart", "Pad start", start, 0); c ("g_padfx", "Across follows", 0, kSources - 1, 0); c ("g_padfy", "Up follows", 0, kSources - 1, 0);
            b ("g_chord", "Chord player", false); o ("g_key", "Key", key, 0); o ("g_mode", "Mode", mode, 0); o ("g_chordkind", "Chord", chord, 0); o ("g_voicing", "Voicing", voicing, 0); c ("g_strum", "Strum", 0, 80, 0, "ms"); o ("g_strumdir", "Strum direction", strum, 1); c ("g_chspread", "Chord spread", 0, 4, 0); c ("g_tilt", "Chord tilt", -100, 100, 0, "%"); c ("g_human", "Human", 0, 40, 0, "ms");
            b ("g_arp", "Arpeggiator", false); b ("g_step", "Steps set by hand", false); o ("g_order", "Order", order, 0); o ("g_arprate", "Arp rate", rate, 3); o ("g_arpfeel", "Arp feel", feel, 0); c ("g_arpsteps", "Arp steps", 1, 64, 16); c ("g_arpoct", "Arp octaves", 1, 4, 1); c ("g_gate", "Gate", 1, 200, 80, "%"); c ("g_swing", "Swing", 50, 75, 50, "%"); c ("g_rep", "Repeat", 1, 4, 1); b ("g_latch", "Latch", false); b ("g_retrig", "New chord starts again", true); b ("g_own", "Own tempo", false); c ("g_tempo", "Tempo", 20, 300, 120, "bpm", 1); o ("g_pattern", "Pattern", pattern, 0); b ("g_chain", "Play chain", false); b ("g_nextbar", "Change at the next bar", true);
            o ("g_notesto", "Notes go to", notesTo, 0); b ("g_stut", "Stutter", false); c ("g_stutkey", "Stutter key", 0, 127, 24); o ("g_stutgrid", "Stutter grid", rate, 2); c ("g_stutbars", "Stutter bars", 1, 4, 2); b ("g_stutnext", "Stutter on the next beat", true); b ("g_stutalways", "Stutter always on", false); c ("g_stuttone", "Stutter tone", 200, 20000, 20000, "Hz", 0, 2000); c ("g_stutfade", "Stutter fade", 0, 50, 4, "ms"); c ("g_stutstop", "Stutter stop time", 0.1f, 4, 0.5f, "s", 2); c ("g_stutmix", "Stutter mix", 0, 100, 100, "%");
            b ("g_follow", "Follow mix pad", false); b ("g_fardull", "Far is duller", true); b ("g_link", "Sounds as links", false); c ("g_analog", "Analog", 0, 100, 0, "%");
            c ("g_weight", "OTT", 0, 100, 25, "%"); c ("g_room", "Room", 0, 100, 20, "%"); c ("g_width", "Width", 0, 100, 30, "%");      // OTT (CabalOtt.h); Room and Width (CabalWeight.h)
            c ("g_epic", "Epic", 0, 100, 0, "%"); c ("g_bass", "Bass", 0, 100, 0, "%");      // the big stage (CabalEpic.h): Epic is how much Tail and Clip, Bass how much Sub and Punch
            c ("g_subgrit", "Grit", 0, 100, 30, "%"); c ("g_subtune", "Sub tune", 25, 90, 45, "Hz", 1, 45); c ("g_subdrop", "Drop", 0, 36, 18, "st", 1); c ("g_subdecay", "Length", 0.1f, 8, 1.4f, "s", 2, 1.4f);
            c ("g_punch", "Punch", 0, 100, 0, "%"); c ("g_tail", "Tail", 0, 100, 60, "%"); c ("g_tailtime", "Scale", 0.5f, 12, 4, "s", 2, 3.5f); c ("g_clip", "Clip", 0, 100, 40, "%");
            c ("g_swellwait", "Swell before the hit", 0, 10, 0, "s", 3, 1);      // CabalSwell.h: the boom and the letting go of a key come this much later
            c ("g_swell", "Swell level", -48, 18, 0, "dB", 1);
            c ("g_plantrate", "Plant rate", 0.05f, 12, 1, "x", 2, 1); c ("g_plantsense", "Plant sensitivity", 0, 100, 50, "%"); c ("g_plantsmooth", "Plant smoothness", 0, 100, 50, "%"); c ("g_plantseed", "Plant seed", 1, 999, 7);
            b ("g_hp", "Subsonic filter", false); b ("g_monolow", "Mono bass", false);      // CabalFloor.h: off in saved work, on in new sounds
#if CABAL_FX
            c ("ins_note", "Trigger note", 0, 127, 60); b ("ins_pitch", "Trigger at the pitch heard", false); c ("ins_vel", "Trigger velocity", 0, 100, 70, "%");
            c ("ins_az", "Input Angle", -180, 180, 0, "deg"); c ("ins_dist", "Input Distance", 1, 8, 2, "m", 1); c ("ins_wide", "Input Place width", 0, 180, 60, "deg"); c ("ins_lfe", "Input To LFE", -60, 6, -60, "dB", 1);
#endif
            for (int l = 1; l <= kLayers; ++l) for (int k = 0; k < 2; ++k) { const auto i = "l" + n (l) + (k == 0 ? "s_senda" : "s_sendb"); const auto N = "L" + n (l) + (k == 0 ? " Send A" : " Send B"); c (i, N, -60, 6, -60, "dB", 1, -12); }
            for (int l = 1; l <= kLayers; ++l) c ("l" + n (l) + "s_tone", "L" + n (l) + " Filter", -100, 100, 0, "%");
        }
    };
    inline const Table& table() { static const Table t; return t; }
    inline const sk::ParamInfo* controls() { return table().t.data(); }
}
