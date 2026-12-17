cmake_minimum_required (VERSION 3.22)

# Oldest macOS the app runs on. Must be set before project(), otherwise the build machine's
# own macOS version becomes the minimum.
set (CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
project (SL1D3 VERSION 1.2.1 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# Core: plain C++, no JUCE. Curves, capture, glide, pickup, clock, MIDI rate limit.
# ---------------------------------------------------------------------------
add_library (sl1d3_core STATIC
    core/Morph.cpp
    core/Capture.cpp
    core/Motion.cpp
    core/Sender.cpp)
target_include_directories (sl1d3_core PUBLIC core)
target_compile_features (sl1d3_core PUBLIC cxx_std_20)

option (SL1D3_BUILD_TESTS "Build core tests" ON)
if (SL1D3_BUILD_TESTS)
    enable_testing()
    add_executable (CoreTests tests/CoreTests.cpp)
    target_link_libraries (CoreTests PRIVATE sl1d3_core)
    add_test (NAME CoreTests COMMAND CoreTests)
endif()

option (SL1D3_BUILD_APP "Build the JUCE application" ON)
if (NOT SL1D3_BUILD_APP)
    return()
endif()

# ---------------------------------------------------------------------------
# JUCE: use ./JUCE (git submodule) if present, a local copy (-DSWTD_JUCE_PATH=...), else download.
# ---------------------------------------------------------------------------
if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory (JUCE)
elseif (DEFINED SWTD_JUCE_PATH)
    add_subdirectory ("${SWTD_JUCE_PATH}" JUCE)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable (JUCE)
endif()

juce_add_gui_app (SL1D3
    PRODUCT_NAME "SL1D3"
    COMPANY_NAME "SWTD AUDIO"
    BUNDLE_ID "com.swtdaudio.sl1d3"
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png"
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE
    PLIST_TO_MERGE "<plist><dict><key>NSLocalNetworkUsageDescription</key><string>The phone remote lets your phone control SL1D3 over your Wi-Fi.</string></dict></plist>")

target_sources (SL1D3 PRIVATE
    app/AppCore.cpp
    app/DeckView.cpp
    app/Engine.cpp
    app/Film.cpp
    app/Lang.cpp
    app/Main.cpp
    app/MainComponent.cpp
    app/ParamList.cpp
    app/Platform.cpp
    app/Session.cpp
    app/SideBar.cpp
    swtd-remote/SwtdRemote.cpp)

target_include_directories (SL1D3 PRIVATE app swtd-core swtd-remote)

target_compile_definitions (SL1D3 PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:SL1D3,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:SL1D3,JUCE_VERSION>")

option (SL1D3_SELFTEST "Test builds only: demo rig and screenshots for UI checks" OFF)
if (SL1D3_SELFTEST)
    target_compile_definitions (SL1D3 PRIVATE SL1D3_SELFTEST=1)
endif()

# Build machines without ALSA/X11 extension headers (UI checks only, no MIDI).
option (SL1D3_HEADLESS_DEPS "Test builds only: no ALSA, no X11 extensions" OFF)
if (SL1D3_HEADLESS_DEPS)
    target_compile_definitions (SL1D3 PRIVATE JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0
                                              JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0)
endif()

target_link_libraries (SL1D3
    PRIVATE
        sl1d3_core
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_data_structures
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
