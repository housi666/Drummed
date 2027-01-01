# Drummed v0.0.14.0 · Build 96 · 2027-01-01 · Pre-Alpha
# Aufbau wie RoutedMidi und Shuttered (JUCE 8.0.4, VST3 + Standalone, Windows).
cmake_minimum_required(VERSION 3.22)

# C++-Laufzeit fest einbauen -> Benutzer brauchen kein Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# =====================================================================
#  VERSION: vier Zahlen X.Y.Z.R (Versionsregel Drummed):
#    - die letzten beiden Zahlen erhoeht Claude automatisch, die ersten beiden bestimmt Housi
#  BUILD: fortlaufend von Hand hochzaehlen (Regelwerk, keine Zeitstempel)
# =====================================================================
project(Drummed VERSION 0.0.14.0)
set(DRUMMED_BUILD 96)
set(DRUMMED_PHASE PreAlpha)

message(STATUS "Drummed v${PROJECT_VERSION} ${DRUMMED_PHASE} (Build ${DRUMMED_BUILD})")

configure_file(Source/Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h" @ONLY)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE wird beim ersten Build automatisch von GitHub geladen (wie bei RoutedMidi und Shuttered)
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Drummed
    COMPANY_NAME              "Housi Guntern"
    BUNDLE_ID                 "com.housiguntern.drummed"
    COMPANY_COPYRIGHT         "(c) Housi Guntern - Instagram / TikTok @housi_666"
    COMPANY_WEBSITE           "https://github.com/housi666/Drummed"
    PLUGIN_MANUFACTURER_CODE  Hous
    PLUGIN_CODE               Drme
    FORMATS                   VST3 Standalone
    PRODUCT_NAME              "Drummed"
    ICON_BIG                  "Drummed-Icon.svg"         # Programm-Icon (DM aus "Drummed Schriftzug und Icon.svg")
    VERSION                   ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}   # JUCE kennt nur drei Zahlen
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         TRUE
    IS_MIDI_EFFECT            TRUE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           Fx
)

# JUCE erzeugt die Dateiversion (Eigenschaften > Details) sonst nur neu, wenn sich das Icon aendert (wie Shuttered)
if(WIN32)
    get_target_property(DRUMMED_INFO_FILE Drummed JUCE_INFO_FILE)
    get_target_property(DRUMMED_GEN_DIR Drummed JUCE_GENERATED_SOURCES_DIRECTORY)
    add_custom_command(OUTPUT "${DRUMMED_GEN_DIR}/Drummed_resources.rc" APPEND DEPENDS "${DRUMMED_INFO_FILE}")
endif()

# Schriften liegen gemeinsam fuer alle Plugins in "Claude Plugins\Fonts" (eine Ebene ueber dem Projektordner).
# Texte der Fenster (UTF-8, direkt im Projektordner, von Housi bearbeitbar): Tipps, Rechtstexte, Changelog im Programm.
juce_add_binary_data(DrummedFonts SOURCES
    ../Fonts/Inter-Regular.ttf
    ../Fonts/Inter-Bold.ttf
    ../Fonts/RussoOne-Regular.ttf
    Tipps.txt
    Rechtstexte.txt
    ChangelogProgramm.txt
    "Drummed Schriftzug und Icon.svg"
    "Housi Logo.svg"                  # Housi-Logo unten rechts (von Housi, 19.12.2026, Build 82)
    Mapping_EZD3.csv                  # Hauptnoten-Wahl je Lane (Ziel EZD3)
    Mapping_MTPower.csv               # Hauptnoten-Wahl je Lane (Ziel MT Power Drum Kit 2)
    DrumMaps.json                     # weitere Ziel-Mappings (GM + 20 ungepruefte, Quelle drumverter.com)
)

target_sources(Drummed PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/HostWindow.cpp             # Groesse und Lage des Fensters, in dem Drummed steckt (Taskleiste)
    Source/ReaperHost.cpp             # Reaper-Transport (Play, Pause) ueber IReaperHostApplication
)

# VST3-SDK aus JUCE: nur fuer ReaperHost.cpp (Steinberg-Schnittstellen FUnknown, FUID)
target_include_directories(Drummed PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source"
    "${juce_SOURCE_DIR}/modules/juce_audio_processors/format_types/VST3_SDK"
)

target_compile_definitions(Drummed PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Drummed
    PRIVATE
        DrummedFonts
        juce::juce_audio_utils
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
