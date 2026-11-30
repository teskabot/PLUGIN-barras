cmake_minimum_required(VERSION 3.22)

# BARRAS: live lyric transcription plugin (whisper.cpp, runs locally on CPU).
# Self-contained project: JUCE and whisper.cpp are downloaded on first configure.
project(Barras VERSION 0.1.0 LANGUAGES C CXX)

# Windows: static MSVC runtime, so the plugin does not need the Visual C++ Redistributable
# on the user's PC (a host simply refuses to load the plugin when it is missing or too old).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# --- JUCE --------------------------------------------------------------------
# To use a local checkout instead: -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/path/to/JUCE
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# --- whisper.cpp -------------------------------------------------------------
set(BUILD_SHARED_LIBS        OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES   OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS      OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER     OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP              OFF CACHE BOOL "" FORCE) # ggml's own thread pool; no vcomp DLL in the plugin

# Portable CPU code: AVX2 + FMA + F16C runs on any x86 PC from ~2015 on. GGML_NATIVE would
# use whatever the build machine has (e.g. AVX-512) and crash the DAW on other CPUs.
# -DBARRAS_NATIVE=ON builds for this machine only (a bit faster, not shareable).
option(BARRAS_NATIVE "Optimize whisper for this CPU only (not shareable)" OFF)
set(GGML_NATIVE ${BARRAS_NATIVE} CACHE BOOL "" FORCE)
if(NOT BARRAS_NATIVE AND CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
    foreach(flag GGML_AVX GGML_AVX2 GGML_FMA GGML_F16C GGML_BMI2)
        set(${flag} ON CACHE BOOL "" FORCE)
    endforeach()
    set(GGML_AVX512 OFF CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(whisper
    GIT_REPOSITORY https://github.com/ggml-org/whisper.cpp.git
    GIT_TAG        v1.8.7
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(whisper)

# --- Fonts (OFL, see Fonts/OFL-*.txt) -----------------------------------------
juce_add_binary_data(Barras_Fonts SOURCES
    Fonts/Archivo-ExtraBold.ttf
    Fonts/Geist-Regular.ttf
    Fonts/Geist-SemiBold.ttf
    Fonts/JetBrainsMono-Medium.ttf
    Fonts/JetBrainsMono-Bold.ttf)
set_target_properties(Barras_Fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

# --- Plugin ------------------------------------------------------------------
set(BARRAS_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BARRAS_FORMATS AU)
endif()

juce_add_plugin(Barras
    COMPANY_NAME                "teskadev"
    BUNDLE_ID                   "com.teskadev.barras"
    PLUGIN_MANUFACTURER_CODE    Tskd
    PLUGIN_CODE                 Brs1
    FORMATS                     ${BARRAS_FORMATS}
    PRODUCT_NAME                "Barras"
    PLUGIN_NAME                 "BARRAS"
    DESCRIPTION                 "Transcribe tus barras en vivo mientras grabás"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    ICON_BIG                    "${CMAKE_CURRENT_SOURCE_DIR}/installer/icon/icon.png"
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Analyzer
    AU_MAIN_TYPE                kAudioUnitType_Effect)

target_sources(Barras PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Transcriber.cpp
    Source/Lyrics.cpp
    Source/Rhymes.cpp
    Source/LyricsView.cpp
    Source/ModelManager.cpp
    Source/BarrasLookAndFeel.cpp)

target_include_directories(Barras PRIVATE Source)

# Sources contain UTF-8 string literals (Spanish UI).
target_compile_options(Barras PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_compile_definitions(Barras PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Barras
    PRIVATE
        Barras_Fonts
        whisper
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Test harness: feeds a WAV through the transcriber in real time -----------
option(BARRAS_BUILD_TESTS "Build barras_harness" OFF)
if(BARRAS_BUILD_TESTS)
    juce_add_console_app(barras_harness PRODUCT_NAME "barras_harness")
    target_sources(barras_harness PRIVATE tests/harness.cpp Source/Transcriber.cpp Source/Lyrics.cpp)
    target_include_directories(barras_harness PRIVATE Source)
    target_compile_options(barras_harness PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(barras_harness PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(barras_harness PRIVATE whisper juce::juce_audio_formats juce::juce_gui_basics
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    # Offscreen snapshots of the editor + exports (no DAW needed).
    juce_add_console_app(barras_uisnap PRODUCT_NAME "barras_uisnap")
    target_sources(barras_uisnap PRIVATE tests/ui_snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp
        Source/Transcriber.cpp Source/Lyrics.cpp Source/Rhymes.cpp Source/LyricsView.cpp Source/ModelManager.cpp
        Source/BarrasLookAndFeel.cpp)
    target_include_directories(barras_uisnap PRIVATE Source)
    target_compile_options(barras_uisnap PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(barras_uisnap PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="BARRAS" JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(barras_uisnap PRIVATE Barras_Fonts whisper juce::juce_audio_utils juce::juce_recommended_config_flags)

    # Word-timestamp probe (tests/timing): accuracy of whisper's per-word onsets.
    juce_add_console_app(barras_tsprobe PRODUCT_NAME "barras_tsprobe")
    target_sources(barras_tsprobe PRIVATE tests/timing/tsprobe.cpp)
    target_compile_options(barras_tsprobe PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(barras_tsprobe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(barras_tsprobe PRIVATE whisper juce::juce_audio_formats
        juce::juce_recommended_config_flags)

    # Speed bench of the final pass (threads, flash attention, DTW, encoder window).
    juce_add_console_app(barras_bench PRODUCT_NAME "barras_bench")
    target_sources(barras_bench PRIVATE tests/timing/bench.cpp)
    target_compile_options(barras_bench PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(barras_bench PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(barras_bench PRIVATE whisper juce::juce_audio_formats
        juce::juce_recommended_config_flags)

    # Spanish syllables / rhyme keys.
    juce_add_console_app(barras_rhymetest PRODUCT_NAME "barras_rhymetest")
    target_sources(barras_rhymetest PRIVATE tests/rhymes_test.cpp Source/Rhymes.cpp)
    target_include_directories(barras_rhymetest PRIVATE Source)
    target_compile_options(barras_rhymetest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(barras_rhymetest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(barras_rhymetest PRIVATE juce::juce_core juce::juce_recommended_config_flags)

    # Encoder window size vs accuracy (scored by tests/timing/ctxscore.py).
    juce_add_console_app(barras_ctxbench PRODUCT_NAME "barras_ctxbench")
    target_sources(barras_ctxbench PRIVATE tests/timing/ctxbench.cpp)
    target_compile_options(barras_ctxbench PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_compile_definitions(barras_ctxbench PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(barras_ctxbench PRIVATE whisper juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()
