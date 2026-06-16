# FreqHunter — plugin in development
#
# The active JUCE plugin tree (promoted from the Phase 4 prototype). Fetches
# JUCE at configure time, so an internet connection is needed for the first
# configure.
#
#   cmake -B build -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
#
# Outputs VST3 (all platforms), AU (macOS), AAX (macOS/Windows), and a Standalone
# app for quick play-testing without a host. Linux needs the usual JUCE dev packages
# (libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev
#  libxcursor-dev libfreetype6-dev libcurl4-openssl-dev
#  libwebkit2gtk-4.1-dev libgtk-3-dev).
#
# UI: the editor hosts an embedded WebView (JUCE_WEB_BROWSER=1) running the
# shared HTML/Canvas/JS front-end in ../web (bundled below as binary data) — the
# same UI as the free browser build (docs/specs/app.md). The JUCE-native
# SpectrumComponent/XPManager UI was removed in the swap.

cmake_minimum_required(VERSION 3.22)

project(FreqHunter VERSION 0.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.13
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(FreqHunter
    PRODUCT_NAME                "FreqHunter"
    COMPANY_NAME                "FreqHunter"
    BUNDLE_ID                   com.freqhunter.freqhunter
    PLUGIN_MANUFACTURER_CODE    Frqh
    PLUGIN_CODE                 Fqh1
    FORMATS                     VST3 AU AAX Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    NEEDS_WEBVIEW2              TRUE
    VST3_CATEGORIES             Fx Tools
    AAX_CATEGORY                AAX_ePlugInCategory_EQ
    AU_MAIN_TYPE                kAudioUnitType_Effect)

# The sources include the Projucer-style <JuceHeader.h>.
juce_generate_juce_header(FreqHunter)

target_sources(FreqHunter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ProfileStore.cpp)

# Bundle the free browser build (../web/index.html) as binary data so the plugin
# serves it from a local origin (offline). The game is a single self-contained
# file (inline CSS/JS), so only index.html is needed; the editor's resource
# provider serves it by basename. In plugin mode, the front-end uses the JUCE
# fhControl/fhSpectrum bridge; in browser mode, it uses Web Audio.
file(GLOB FREQHUNTER_WEB_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../web/index.html")
juce_add_binary_data(FreqHunterWebUI
    HEADER_NAME BinaryData.h
    NAMESPACE   BinaryData
    SOURCES     ${FREQHUNTER_WEB_ASSETS})

target_compile_definitions(FreqHunter PUBLIC
    JUCE_WEB_BROWSER=1                 # WebView UI (Linux needs WebKitGTK; see README)
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)

target_link_libraries(FreqHunter
    PRIVATE
        FreqHunterWebUI
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra            # juce::WebBrowserComponent
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Unit tests: pure game logic (Source/GameLogic.h, JUCE-free) pinned against
# docs/specs/golden-tables.md. Run with: ctest --test-dir build
option(FREQHUNTER_BUILD_TESTS "Build the FreqHunter unit tests" ON)
if(FREQHUNTER_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.7.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(Catch2)

    enable_testing()
    add_executable(FreqHunterTests Tests/GameLogicTests.cpp)
    target_link_libraries(FreqHunterTests PRIVATE Catch2::Catch2WithMain)
    add_test(NAME GameLogic COMMAND FreqHunterTests)
endif()

# Installer packaging configuration (Windows NSIS, macOS DMG, Linux AppImage).
# Run installers after plugin build with: cmake --build build --target package-<platform>
include(packaging/CMakeLists.txt)
