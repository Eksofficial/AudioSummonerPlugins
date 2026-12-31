# Shared code for all Audio Summoner plugins: the Grimoire UI style
# (fonts and drawing helpers). Plugins link AudioSummonerCommon.

juce_add_binary_data(AudioSummonerFonts
    HEADER_NAME GrimoireFonts.h
    NAMESPACE GrimoireFonts
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/IMFellEnglishSC.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/IMFellEnglishItalic.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/SpectralRegular.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/SpectralMedium.ttf
)

add_library(AudioSummonerCommon INTERFACE)
target_include_directories(AudioSummonerCommon INTERFACE ${CMAKE_CURRENT_LIST_DIR}/Source)
target_link_libraries(AudioSummonerCommon INTERFACE AudioSummonerFonts)

# ---------------------------------------------------------------------------
# Summoner Kit: the shared engine and editor frame behind Beastiary,
# Siegecraft, Haunt, Incant, Hearth and Weathercaller (built from Warband's
# code). These plugins open in the Grimoire style until the user picks one.
juce_add_binary_data(SummonerKitFonts
    HEADER_NAME SkFonts.h
    NAMESPACE SkFonts
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/CinzelBold.ttf
)

add_library(SummonerKit INTERFACE)
target_include_directories(SummonerKit INTERFACE ${CMAKE_CURRENT_LIST_DIR}/Source/SummonerKit)
target_link_libraries(SummonerKit INTERFACE AudioSummonerCommon SummonerKitFonts)
target_compile_definitions(SummonerKit INTERFACE GRIMOIRE_DEFAULT_STYLE=1 GRIMOIRE_NO_CLASSIC=1)   # (the standalones link AudioSummonerCommon only and keep Classic)

# ---------------------------------------------------------------------------
# The grimoire skin (SkGrimoire.h): cut-corner gold frames, parchment or flat slate, Cormorant Garamond.
# Opt-in: call summoner_grimoire(<Name>) after summoner_add_plugin / summoner_add_instrument. A plugin without the call is unchanged.
# The skin has its own light look, so it also turns the kit's parchment light switch on.
juce_add_binary_data(GrimoireSkinFonts
    HEADER_NAME GrimoireSkinFonts.h
    NAMESPACE GrimoireSkinFonts
    SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/CormorantGaramond-SemiBold.ttf
        ${CMAKE_CURRENT_LIST_DIR}/Fonts/CormorantGaramond-MediumItalic.ttf
)

function(summoner_grimoire NAME)
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE=1 SK_LIGHT_PARCHMENT=1)
    target_link_libraries(${NAME} PRIVATE GrimoireSkinFonts)
endfunction()

# The same look for a Hand window (SkUI.h, SkGrimoireHand.h): dark keeps the plugin's own colours, light is parchment.
function(summoner_grimoire_hand NAME)
    summoner_grimoire(${NAME})
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_HAND=1 SK_GRIMOIRE_FONTS=1)
endfunction()

# The Hand windows that joined later (2026-12-28): as _hand, and words squeeze further before they are cut off.
function(summoner_grimoire_cards NAME)
    summoner_grimoire_hand(${NAME})
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_R2=1)
endfunction()

# The same look on a window that keeps its own colours in Dark (the released Rites): only Light takes the parchment.
function(summoner_grimoire_keep NAME)
    summoner_grimoire(${NAME})
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_KEEP=1 SK_GRIMOIRE_FONTS=1)
endfunction()

# The Rites that joined later (2026-12-28): as _keep, and the choice
# tiles of the wide Rites (SkRiteWide.h) have cut corners.
function(summoner_grimoire_rite NAME)
    summoner_grimoire_keep(${NAME})
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_R2=1)
endfunction()

# The same look for a cantrip (SkCantrip.h): the window round the pixel scene changes; the scene and its pixel readouts stay.
function(summoner_grimoire_cantrip NAME)
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_CANTRIP=1 SK_GRIMOIRE_FONTS=1 SK_LIGHT_PARCHMENT=1)
    target_link_libraries(${NAME} PRIVATE GrimoireSkinFonts)
endfunction()

# The Pillars (SkConsole.h) stay 3D: they borrow only the lettering (Cormorant on the panels, the keys and the name plate) and the diamond on the dials.
function(summoner_grimoire_lettering NAME)
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_CON=1 SK_GRIMOIRE_FONTS=1)
    target_link_libraries(${NAME} PRIVATE GrimoireSkinFonts)
endfunction()

# The same look for a window with its own drawing (the standalones): cut corners on its boxes, Cormorant, the grimoire parchment.
function(summoner_grimoire_stand NAME)
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_STAND=1 SK_GRIMOIRE_FONTS=1)
    target_link_libraries(${NAME} PRIVATE GrimoireSkinFonts)
endfunction()

# The windows with their own drawing that joined later (2026-12-28): as _stand, and an empty meter is a pale track in Light.
function(summoner_grimoire_window NAME)
    summoner_grimoire_stand(${NAME})
    target_compile_definitions(${NAME} PUBLIC SK_GRIMOIRE_R2=1)
endfunction()

# Plugin descriptions (SUMMONER_DESC_<Name>), used by every plugin.cmake.
include(${CMAKE_CURRENT_LIST_DIR}/descriptions.cmake)
# The browser name of each plugin, 'Name - Category'.
include(${CMAKE_CURRENT_LIST_DIR}/names.cmake)

# summoner_version(<Name> <out var>): the plugin's version from plugins/<group>/<Name>/VERSION
# (one line, e.g. 1.0.0). Every plugin has one; see VERSIONS.md.
function(summoner_version NAME OUT)
    file(GLOB _version_files "${CMAKE_SOURCE_DIR}/plugins/*/${NAME}/VERSION")
    list(GET _version_files 0 _version_file)
    if(NOT _version_files)
        message(FATAL_ERROR "${NAME}: missing plugins/<group>/${NAME}/VERSION (see VERSIONS.md)")
    endif()
    file(STRINGS "${_version_file}" _version LIMIT_COUNT 1)
    string(STRIP "${_version}" _version)
    if(NOT _version MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
        message(FATAL_ERROR "${NAME}/VERSION must look like 1.2.3, not '${_version}'")
    endif()
    message(STATUS "${NAME} v${_version}")
    set(${OUT} "${_version}" PARENT_SCOPE)
endfunction()

# summoner_add_plugin(<Name> <4-char code> <VST3 categories> <source files...>)
# Categories: one or more VST3 sub-categories separated by '|', the main one first,
# e.g. "Pitch Shift|Modulation" (Fx is always added first).
function(summoner_add_plugin NAME CODE CATEGORY)
    summoner_version(${NAME} _version)
    string(REPLACE "|" ";" _cats "${CATEGORY}")
    list(REMOVE_ITEM _cats Fx)
    set(_midi_in FALSE)   # opt-in: set(SUMMONER_MIDI_IN_<Name> TRUE) before this call for an effect that also takes MIDI
    if(SUMMONER_MIDI_IN_${NAME})
        set(_midi_in TRUE)
    endif()
    set(_midi_out FALSE)   # opt-in: set(SUMMONER_MIDI_OUT_<Name> TRUE) before this call for a plugin that sends MIDI (Traits::kMidiOutput)
    if(SUMMONER_MIDI_OUT_${NAME})
        set(_midi_out TRUE)
    endif()

    set(_web_ui FALSE)   # opt-in: set(SUMMONER_WEB_UI_<Name> TRUE) before this call for a window drawn in a web view (WebView2 on Windows)
    set(_web_browser 0)
    if(SUMMONER_WEB_UI_${NAME})
        set(_web_ui TRUE)
        set(_web_browser 1)
    endif()

    juce_add_plugin(${NAME}
        VERSION "${_version}"
        COMPANY_NAME "Audio Summoner"
        PLUGIN_MANUFACTURER_CODE Asmn
        PLUGIN_CODE ${CODE}
        FORMATS VST3
        PRODUCT_NAME "${NAME}"
        PLUGIN_NAME "${SUMMONER_NAME_${NAME}}"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT ${_midi_in}
        NEEDS_MIDI_OUTPUT ${_midi_out}
        NEEDS_WEBVIEW2 ${_web_ui}
        NEEDS_WEB_BROWSER ${_web_ui}
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Fx ${_cats}
        DESCRIPTION "${SUMMONER_DESC_${NAME}}"
    )
    target_sources(${NAME} PRIVATE ${ARGN})
    target_compile_definitions(${NAME} PRIVATE "SK_PLUGIN_VERSION=\"${_version}\"")   # shown in the editor (Brand.h)
    target_compile_definitions(${NAME} PUBLIC
        JUCE_WEB_BROWSER=${_web_browser}
        $<$<BOOL:${_web_ui}>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>   # without it Windows has no WebView2 backend
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
    target_link_libraries(${NAME}
        PRIVATE
            SummonerKit
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
    )
endfunction()


# summoner_add_instrument(<Name> <4-char code> <VST3 categories> <source files...>)
# Like summoner_add_plugin, for kit instruments (Traits::isInstrument, see SkInstrument.h):
# a synth with MIDI input. Categories: "Instrument" is added first, e.g. "Synth|Sampler".
function(summoner_add_instrument NAME CODE CATEGORY)
    summoner_version(${NAME} _version)
    string(REPLACE "|" ";" _cats "${CATEGORY}")
    list(REMOVE_ITEM _cats Instrument)

    juce_add_plugin(${NAME}
        VERSION "${_version}"
        COMPANY_NAME "Audio Summoner"
        PLUGIN_MANUFACTURER_CODE Asmn
        PLUGIN_CODE ${CODE}
        FORMATS VST3
        PRODUCT_NAME "${NAME}"
        PLUGIN_NAME "${SUMMONER_NAME_${NAME}}"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Instrument ${_cats}
        DESCRIPTION "${SUMMONER_DESC_${NAME}}"
    )
    target_sources(${NAME} PRIVATE ${ARGN})
    target_compile_definitions(${NAME} PRIVATE "SK_PLUGIN_VERSION=\"${_version}\"")
    target_compile_definitions(${NAME} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
    )
    target_link_libraries(${NAME}
        PRIVATE
            SummonerKit
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
    )
endfunction()
