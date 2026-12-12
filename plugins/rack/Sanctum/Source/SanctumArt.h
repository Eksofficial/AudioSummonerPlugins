#pragma once

// Made by art/rack.py from the faceplate specs: do not edit by hand.
// Where each card's controls and meters sit on its rendered faceplate (bay points, 146 x 500), and the images they use
// (Assets/, at 2x). The editor only places, turns and lights these images.

#include <vector>

namespace snc::art
{
    enum Kind { knob, sel, toggle, button, needle, lamp, ladder, grid, flame, overlay, eye };
    enum Src { none, mod, lufs, level, cut };
    struct Ctl
    {
        Kind kind; const char* param = nullptr; float x = 0, y = 0;
        const char* img = nullptr; int frame = 0; float r = 0;          // the strip and the size of one frame (2x px), the hit radius
        std::vector<int> choiceFrames {};                                // sel: the frame for each choice
        Src src = none; int k = 0; float lo = 0, hi = 1; int curve = 0;  // meters: what they read, mapped to 0..1
        float a0 = 0, a1 = 0, pivot = 0;                                 // needle: its swing (degrees) and pivot in the image (2x px)
        float dx = 0, dy = 0; int n = 1, rows = 1; bool invert = false, each = false;   // ladders and grids
        const char* lit = nullptr;                                       // the lit lamp (or lamps, comma separated, per row)
    };
    struct Panel { int id; const char* plate; std::vector<Ctl> ctls; };

    inline const std::vector<Panel>& panels()
    {
        static const std::vector<Panel> p = {
            { 1, "plate_veil_jpg", {
                { needle, nullptr, 73.0f, 110.0f, "needle_130_png", 0, 0, {}, mod, 0, 0.0f, 0.3f, 0, -50.0f, 50.0f, 59.5f },
                { knob, "vl_hp", 37.5f, 210.0f, "knob_bakelite_l_png", 66, 18.0f, {} },
                { knob, "vl_lp", 108.5f, 210.0f, "knob_bakelite_l_png", 66, 18.0f, {} },
                { sel, "vl_slope", 73.0f, 277.5f, "knob_bakelite_m_png", 50, 14.0f, {18, 32, 46} },
                { knob, "vl_drive", 37.5f, 347.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "vl_haunt", 108.5f, 347.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { lamp, nullptr, 73.0f, 347.5f, nullptr, 0, 2.75f, {}, mod, 1, 0.0f, 0.5f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_violet_png" },
                { toggle, "vl_in", 73.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 2, "plate_litany_jpg", {
                { knob, "eq_hg", 47.5f, 125.0f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "eq_hf", 105.0f, 125.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "eq_pg", 47.5f, 192.5f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "eq_pf", 105.0f, 192.5f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "eq_bg", 47.5f, 260.0f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "eq_bf", 105.0f, 260.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "eq_lg", 47.5f, 327.5f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "eq_lf", 105.0f, 327.5f, "knob_ivory_s_png", 36, 10.5f, {} },
                { sel, "eq_shape", 37.5f, 390.0f, "knob_ivory_s_png", 36, 10.5f, {22, 41} },
                { knob, "eq_swing", 108.5f, 390.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { lamp, nullptr, 73.0f, 390.0f, nullptr, 0, 2.25f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { toggle, "eq_in", 73.0f, 440.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 3, "plate_hush_jpg", {
                { ladder, nullptr, 73.0f, 82.5f, nullptr, 0, 2.5f, {}, mod, 0, 0.0f, 12.0f, 0, 0, 0, 0, 0.0f, 11.0f, 10, 1, true, false, "lamp_red_png,lamp_red_png,lamp_amber_png,lamp_amber_png,lamp_amber_png,lamp_amber_png,lamp_green_png,lamp_green_png,lamp_green_png,lamp_green_png" },
                { knob, "hs_freq", 37.5f, 245.0f, "knob_alu_l_png", 66, 18.0f, {} },
                { knob, "hs_amt", 108.5f, 245.0f, "knob_alu_l_png", 66, 18.0f, {} },
                { knob, "hs_mercy", 73.0f, 312.5f, "knob_alu_m_png", 50, 14.0f, {} },
                { button, "hs_auto", 37.5f, 375.0f, "button_black_png", 40, 7.0f, {}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_green_png" },
                { button, "hs_listen", 108.5f, 375.0f, "button_black_png", 40, 7.0f, {}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { toggle, "hs_in", 73.0f, 435.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 4, "plate_binding_jpg", {
                { needle, nullptr, 73.0f, 107.5f, "needle_130_png", 0, 0, {}, mod, 0, 0.0f, 20.0f, 1, -50.0f, 50.0f, 59.5f },
                { sel, "cp_char", 73.0f, 190.0f, "knob_chicken_m_png", 57, 14.0f, {18, 27, 36, 46} },
                { knob, "cp_thr", 37.5f, 252.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "cp_ratio", 108.5f, 252.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "cp_att", 29.0f, 315.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "cp_rel", 73.0f, 315.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "cp_make", 117.0f, 315.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "cp_tremble", 73.0f, 367.5f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { toggle, "cp_auto", 30.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
                { toggle, "cp_schp", 73.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
                { toggle, "cp_in", 116.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 5, "plate_brand_jpg", {
                { sel, "br_type", 73.0f, 147.5f, "knob_chicken_l_png", 75, 18.0f, {6, 16, 26, 37, 47, 57} },
                { knob, "br_drive", 73.0f, 232.5f, "knob_chicken_l_png", 75, 18.0f, {} },
                { knob, "br_tone", 37.5f, 300.0f, "knob_chicken_m_png", 57, 14.0f, {} },
                { knob, "br_mix", 108.5f, 300.0f, "knob_chicken_m_png", 57, 14.0f, {} },
                { knob, "br_hunger", 73.0f, 352.5f, "knob_chicken_s_png", 41, 10.5f, {} },
                { lamp, nullptr, 27.5f, 350.0f, nullptr, 0, 2.75f, {}, mod, 0, 0.0f, 0.3f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_red_png" },
                { lamp, nullptr, 118.5f, 350.0f, nullptr, 0, 2.75f, {}, mod, 1, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { toggle, "br_auto", 37.5f, 427.5f, "toggle_brass_png", 60, 9.0f },
                { toggle, "br_in", 108.5f, 427.5f, "toggle_brass_png", 60, 9.0f },
            } },
            { 6, "plate_undertow_jpg", {
                { needle, nullptr, 73.0f, 110.0f, "needle_130_png", 0, 0, {}, mod, 0, -12.0f, 12.0f, 0, -50.0f, 50.0f, 59.5f },
                { knob, "un_weight", 73.0f, 205.0f, "knob_alu_l_png", 66, 18.0f, {} },
                { knob, "un_tune", 37.5f, 275.0f, "knob_alu_m_png", 50, 14.0f, {} },
                { knob, "un_room", 108.5f, 275.0f, "knob_alu_m_png", 50, 14.0f, {} },
                { knob, "un_pull", 73.0f, 337.5f, "knob_alu_s_png", 36, 10.5f, {} },
                { lamp, nullptr, 73.0f, 385.0f, nullptr, 0, 2.75f, {}, mod, 1, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_blue_png" },
                { toggle, "un_in", 73.0f, 435.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 7, "plate_apse_jpg", {
                { sel, "rv_room", 73.0f, 140.0f, "knob_ivory_l_png", 66, 18.0f, {4, 15, 26, 37, 48, 60} },
                { knob, "rv_size", 37.5f, 217.5f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "rv_decay", 108.5f, 217.5f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "rv_pre", 29.0f, 280.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "rv_mix", 73.0f, 280.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "rv_seance", 117.0f, 280.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { button, "rv_duck", 37.5f, 340.0f, "button_brass_png", 40, 7.0f, {}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { button, "rv_freeze", 108.5f, 340.0f, "button_brass_png", 40, 7.0f, {}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_blue_png" },
                { ladder, nullptr, 53.0f, 382.5f, nullptr, 0, 2.25f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 10.0f, 0.0f, 5, 1, false, false, "lamp_amber_png" },
                { toggle, "rv_in", 73.0f, 435.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 8, "plate_measure_jpg", {
                { needle, nullptr, 73.0f, 110.0f, "needle_140_png", 0, 0, {}, lufs, 0, -30.0f, 0.0f, 0, -50.0f, 50.0f, 63.5f },
                { sel, "lm_target", 73.0f, 197.5f, "knob_bakelite_m_png", 50, 14.0f, {18, 27, 36, 46} },
                { knob, "lm_gain", 37.5f, 257.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "lm_ceil", 108.5f, 257.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "lm_rel", 29.0f, 320.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "lm_look", 73.0f, 320.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "lm_iron", 117.0f, 320.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { lamp, nullptr, 73.0f, 375.0f, nullptr, 0, 2.75f, {}, mod, 0, 0.0f, 3.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_red_png" },
                { toggle, "lm_tp", 37.5f, 430.0f, "toggle_chrome_png", 60, 9.0f },
                { toggle, "lm_in", 108.5f, 430.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 9, "plate_vigil_jpg", {
                { lamp, nullptr, 73.0f, 100.0f, nullptr, 0, 6.0f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { knob, "vg_thr", 73.0f, 190.0f, "knob_bone_l_png", 66, 18.0f, {} },
                { knob, "vg_range", 37.5f, 265.0f, "knob_bone_m_png", 50, 14.0f, {} },
                { knob, "vg_rel", 108.5f, 265.0f, "knob_bone_m_png", 50, 14.0f, {} },
                { knob, "vg_darken", 37.5f, 330.0f, "knob_bone_s_png", 36, 10.5f, {} },
                { knob, "vg_key", 108.5f, 330.0f, "knob_bone_s_png", 36, 10.5f, {} },
                { toggle, "vg_in", 73.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 10, "plate_seal_jpg", {
                { needle, nullptr, 73.0f, 107.5f, "needle_125_png", 0, 0, {}, mod, 0, 0.0f, 20.0f, 1, -50.0f, 50.0f, 57.5f },
                { knob, "se_gain", 73.0f, 200.0f, "knob_oxblood_l_seal_png", 66, 18.0f, {} },
                { knob, "se_ceil", 37.5f, 275.0f, "knob_oxblood_m_png", 50, 14.0f, {} },
                { knob, "se_rel", 108.5f, 275.0f, "knob_oxblood_m_png", 50, 14.0f, {} },
                { knob, "se_wax", 73.0f, 335.0f, "knob_oxblood_m_png", 50, 14.0f, {} },
                { toggle, "se_in", 73.0f, 425.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 11, "plate_strike_jpg", {
                { lamp, nullptr, 73.0f, 82.5f, nullptr, 0, 4.0f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { needle, nullptr, 73.0f, 147.5f, "needle_120_light_png", 0, 0, {}, mod, 1, -12.0f, 12.0f, 0, -50.0f, 50.0f, 55.0f },
                { knob, "st_attack", 37.5f, 230.0f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "st_sustain", 108.5f, 230.0f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "st_speed", 29.0f, 295.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "st_anvil", 73.0f, 295.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "st_tune", 117.0f, 295.0f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { toggle, "st_in", 73.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 12, "plate_choir_jpg", {
                { ladder, nullptr, 43.0f, 90.0f, nullptr, 0, 3.25f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 20.0f, 0.0f, 4, 1, false, true, "lamp_blue_png" },
                { sel, "ch_voices", 73.0f, 157.5f, "knob_ivory_m_png", 50, 14.0f, {18, 27, 36, 46} },
                { knob, "ch_rate", 37.5f, 225.0f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "ch_depth", 108.5f, 225.0f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "ch_width", 29.0f, 290.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "ch_age", 73.0f, 290.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "ch_mix", 117.0f, 290.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { toggle, "ch_in", 73.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 13, "plate_echoes_jpg", {
                { knob, "ec_time", 73.0f, 130.0f, "knob_bakelite_l_png", 66, 18.0f, {} },
                { knob, "ec_fb", 37.5f, 207.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "ec_mix", 108.5f, 207.5f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "ec_tone", 29.0f, 272.5f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "ec_wear", 73.0f, 272.5f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { knob, "ec_scatter", 117.0f, 272.5f, "knob_bakelite_s_png", 36, 10.5f, {} },
                { ladder, nullptr, 38.0f, 337.5f, nullptr, 0, 2.25f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 10.0f, 0.0f, 8, 1, false, false, "lamp_green_png,lamp_green_png,lamp_green_png,lamp_green_png,lamp_green_png,lamp_green_png,lamp_amber_png,lamp_red_png" },
                { toggle, "ec_ping", 37.5f, 425.0f, "toggle_chrome_png", 60, 9.0f },
                { toggle, "ec_in", 108.5f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 14, "plate_gilding_jpg", {
                { knob, "gd_lboost", 37.5f, 117.5f, "knob_chicken_m_png", 57, 14.0f, {} },
                { knob, "gd_latten", 108.5f, 117.5f, "knob_chicken_m_png", 57, 14.0f, {} },
                { sel, "gd_lfreq", 73.0f, 180.0f, "knob_chicken_s_png", 41, 10.5f, {18, 27, 36, 46} },
                { knob, "gd_hboost", 37.5f, 252.5f, "knob_chicken_m_png", 57, 14.0f, {} },
                { knob, "gd_hatten", 108.5f, 252.5f, "knob_chicken_m_png", 57, 14.0f, {} },
                { sel, "gd_hfreq", 73.0f, 315.0f, "knob_chicken_s_png", 41, 10.5f, {6, 14, 23, 32, 40, 49, 57} },
                { lamp, nullptr, 73.0f, 372.5f, nullptr, 0, 2.75f, {}, mod, 0, 0.0f, 0.3f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { toggle, "gd_in", 73.0f, 430.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 15, "plate_shackle_jpg", {
                { needle, nullptr, 73.0f, 107.5f, "needle_130_png", 0, 0, {}, mod, 0, 0.0f, 20.0f, 1, -50.0f, 50.0f, 59.5f },
                { knob, "sh_squeeze", 73.0f, 197.5f, "knob_skull_l_png", 75, 18.0f, {} },
                { knob, "sh_strain", 37.5f, 270.0f, "knob_skull_m_png", 57, 14.0f, {} },
                { sel, "sh_speed", 108.5f, 270.0f, "knob_bakelite_s_png", 36, 10.5f, {18, 32, 46} },
                { knob, "sh_rattle", 37.5f, 335.0f, "knob_skull_s_png", 41, 10.5f, {} },
                { knob, "sh_mix", 108.5f, 335.0f, "knob_skull_s_png", 41, 10.5f, {} },
                { toggle, "sh_in", 73.0f, 425.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 16, "plate_covenant_jpg", {
                { needle, nullptr, 73.0f, 107.5f, "needle_130_light_png", 0, 0, {}, mod, 0, 0.0f, 20.0f, 1, -50.0f, 50.0f, 59.5f },
                { knob, "cv_thr", 73.0f, 195.0f, "knob_alu_l_png", 66, 18.0f, {} },
                { sel, "cv_ratio", 29.0f, 267.5f, "knob_alu_s_png", 36, 10.5f, {15, 26, 37, 48} },
                { sel, "cv_attack", 73.0f, 267.5f, "knob_alu_s_png", 36, 10.5f, {6, 16, 26, 37, 47, 57} },
                { sel, "cv_release", 117.0f, 267.5f, "knob_alu_s_png", 36, 10.5f, {10, 21, 32, 42, 52} },
                { knob, "cv_mix", 37.5f, 340.0f, "knob_alu_m_png", 50, 14.0f, {} },
                { button, "cv_oath", 108.5f, 340.0f, "button_black_png", 40, 7.0f, {}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_red_png" },
                { toggle, "cv_in", 73.0f, 425.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 17, "plate_scroll_jpg", {
                { needle, nullptr, 73.0f, 130.0f, "needle_120_png", 0, 0, {}, mod, 1, 0.0f, 1.0f, 0, -50.0f, 50.0f, 55.0f },
                { knob, "sc_drive", 73.0f, 215.0f, "knob_ivory_l_png", 66, 18.0f, {} },
                { knob, "sc_wow", 29.0f, 280.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "sc_flutter", 73.0f, 280.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "sc_bump", 117.0f, 280.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "sc_hiss", 37.5f, 337.5f, "knob_ivory_s_png", 36, 10.5f, {} },
                { knob, "sc_age", 108.5f, 337.5f, "knob_ivory_s_png", 36, 10.5f, {} },
                { sel, "sc_speed", 73.0f, 372.5f, "knob_ivory_s_png", 36, 10.5f, {20, 32, 43} },
                { toggle, "sc_in", 73.0f, 436.25f, "toggle_brass_png", 60, 9.0f },
            } },
            { 18, "plate_shear_jpg", {
                { lamp, nullptr, 37.5f, 90.0f, nullptr, 0, 2.75f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_green_png" },
                { lamp, nullptr, 73.0f, 90.0f, nullptr, 0, 3.25f, {}, mod, 1, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_red_png" },
                { lamp, nullptr, 108.5f, 90.0f, nullptr, 0, 2.75f, {}, mod, 2, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { sel, "sr_type", 73.0f, 160.0f, "knob_bakelite_m_png", 50, 14.0f, {15, 26, 37, 48} },
                { knob, "sr_input", 37.5f, 232.5f, "knob_bakelite_l_png", 66, 18.0f, {} },
                { knob, "sr_ceil", 108.5f, 232.5f, "knob_bakelite_l_png", 66, 18.0f, {} },
                { knob, "sr_output", 37.5f, 310.0f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { knob, "sr_shatter", 108.5f, 310.0f, "knob_bakelite_m_png", 50, 14.0f, {} },
                { toggle, "sr_in", 73.0f, 425.0f, "toggle_chrome_png", 60, 9.0f },
            } },
            { 19, "plate_wings_jpg", {
                { needle, nullptr, 73.0f, 107.5f, "needle_130_png", 0, 0, {}, mod, 0, -1.0f, 1.0f, 0, -50.0f, 50.0f, 59.5f },
                { knob, "wg_width", 73.0f, 195.0f, "knob_ivory_l_png", 66, 18.0f, {} },
                { knob, "wg_bass", 37.5f, 265.0f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "wg_flap", 108.5f, 265.0f, "knob_ivory_m_png", 50, 14.0f, {} },
                { knob, "wg_rate", 73.0f, 325.0f, "knob_ivory_s_png", 36, 10.5f, {} },
                { button, "wg_mono", 37.5f, 425.0f, "button_brass_png", 40, 7.0f, {}, none, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { toggle, "wg_in", 108.5f, 425.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 20, "plate_absolve_jpg", {
                { grid, nullptr, 16.75f, 87.5f, nullptr, 0, 2.25f, {}, cut, 0, 0.0f, 12.0f, 0, 0, 0, 0, 7.5f, 7.5f, 16, 4, false, false, "lamp_red_png,lamp_amber_png,lamp_amber_png,lamp_green_png" },
                { knob, "ab_depth", 73.0f, 190.0f, "knob_copper_l_png", 66, 18.0f, {} },
                { knob, "ab_speed", 37.5f, 262.5f, "knob_copper_m_png", 50, 14.0f, {} },
                { knob, "ab_sharp", 108.5f, 262.5f, "knob_copper_m_png", 50, 14.0f, {} },
                { sel, "ab_focus", 73.0f, 330.0f, "knob_copper_m_png", 50, 14.0f, {15, 26, 37, 48} },
                { toggle, "ab_in", 73.0f, 430.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 21, "plate_pilgrim_jpg", {
                { lamp, nullptr, 73.0f, 92.5f, nullptr, 0, 5.0f, {}, mod, 0, 0.0f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "lamp_amber_png" },
                { knob, "pg_distance", 73.0f, 162.5f, "knob_jade_l_png", 66, 18.0f, {} },
                { knob, "pg_air", 37.5f, 240.0f, "knob_jade_m_png", 50, 14.0f, {} },
                { knob, "pg_wander", 108.5f, 240.0f, "knob_jade_m_png", 50, 14.0f, {} },
                { knob, "pg_side", 73.0f, 305.0f, "knob_jade_m_png", 50, 14.0f, {} },
                { toggle, "pg_in", 73.0f, 425.0f, "toggle_brass_png", 60, 9.0f },
            } },
            { 22, "fl_plate_png", {
                { knob, "fl_vow", 42.5f, 273.5f, "fl_knob_vow_png", 68, 18.5f, {} },
                { knob, "fl_penance", 103.5f, 273.5f, "fl_knob_penance_png", 68, 18.5f, {} },
                { knob, "fl_omen", 42.5f, 326.5f, "fl_knob_omen_png", 54, 15.0f, {} },
                { knob, "fl_absolution", 103.5f, 326.5f, "fl_knob_absolution_png", 54, 15.0f, {} },
                { knob, "fl_tithe", 31.5f, 373.5f, "fl_knob_tithe_png", 40, 11.5f, {} },
                { knob, "fl_communion", 73.0f, 373.5f, "fl_knob_communion_png", 40, 11.5f, {} },
                { knob, "fl_veil", 114.5f, 373.5f, "fl_knob_veil_png", 40, 11.5f, {} },
                { sel, "fl_voice", 73.0f, 229.0f, "fl_lever_png", 120, 14.0f, {0, 1, 2} },
                { toggle, "fl_sacrifice", 29.5f, 421.0f, "fl_toggle_png", 60, 9.0f },
                { button, "fl_confess", 73.0f, 421.0f, "fl_button_png", 40, 8.0f },
                { needle, nullptr, 73.0f, 141.5f, "fl_needle_png", 0, 0, {}, mod, 0, 0.0f, 20.0f, 1, -58.0f, 58.0f, 68.0f },
                { flame, nullptr, 116.5f, 422.5f, "fl_flame_png", 0, 0, {}, mod, 2, 0.0f, 1.0f },
                { lamp, nullptr, 46.0f, 468.0f, nullptr, 0, 2.75f, {}, mod, 1, 0.0f, 0.2f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "fl_lamp_png" },
                { lamp, nullptr, 59.5f, 469.312f, nullptr, 0, 2.75f, {}, mod, 1, 0.2f, 0.4f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "fl_lamp_png" },
                { lamp, nullptr, 73.0f, 469.75f, nullptr, 0, 2.75f, {}, mod, 1, 0.4f, 0.6f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "fl_lamp_png" },
                { lamp, nullptr, 86.5f, 469.312f, nullptr, 0, 2.75f, {}, mod, 1, 0.6f, 0.8f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "fl_lamp_png" },
                { lamp, nullptr, 100.0f, 468.0f, nullptr, 0, 2.75f, {}, mod, 1, 0.8f, 1.0f, 0, 0, 0, 0, 0, 0, 1, 1, false, false, "fl_lamp_png" },
                { overlay, nullptr, 0.0f, 0.0f, "fl_soot_png", 0, 0, {}, mod, 1, 0.0f, 1.0f },
                { eye, "fl_heresy", 73.0f, 73.0f, "fl_eye_glow_png", 0, 12.0f },
            } },
        };
        return p;
    }

    inline const Panel* panel (int id)
    {
        for (auto& p : panels()) if (p.id == id) return &p;
        return nullptr;
    }
}
