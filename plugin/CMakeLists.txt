cmake_minimum_required(VERSION 3.22)

# Leeloo plugin: the Elements DSP (MIT, by Emilie Gillet) as
#   - AUv3 for iOS / iPadOS (AUM, Loopy Pro, GarageBand ...) + standalone app
#   - AU / VST3 / Standalone for macOS
#
# macOS:  cmake -B build -G Xcode && cmake --build build --config Release
# iOS:    cmake -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
#               -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DLEELOO_TEAM_ID=YOURTEAMID
#         then open build-ios/Leeloo.xcodeproj, pick your iPhone, Run.

project(Leeloo VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)

option(LEELOO_MUSIC_EFFECT "Build as a music effect (audio in + MIDI) instead of an instrument" OFF)
set(LEELOO_TEAM_ID "" CACHE STRING "Apple development team ID for iOS signing")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(SHIMMERS_FORMATS AUv3 Standalone)
elseif(APPLE)
    set(SHIMMERS_FORMATS AU VST3 Standalone)
else()
    set(SHIMMERS_FORMATS VST3 Standalone)
endif()

if(LEELOO_MUSIC_EFFECT)
    set(LEELOO_IS_SYNTH FALSE)
    set(LEELOO_AU_TYPE kAudioUnitType_MusicEffect)
    set(LEELOO_VST3_CAT Fx)
else()
    set(LEELOO_IS_SYNTH TRUE)
    set(LEELOO_AU_TYPE kAudioUnitType_MusicDevice)
    set(LEELOO_VST3_CAT Instrument)
endif()

juce_add_plugin(Leeloo
    PRODUCT_NAME "Leeloo"
    COMPANY_NAME "raymalonemac"
    BUNDLE_ID com.raymalonemac.leeloo
    PLUGIN_MANUFACTURER_CODE Rmal
    PLUGIN_CODE Lelo
    FORMATS ${SHIMMERS_FORMATS}
    IS_SYNTH ${LEELOO_IS_SYNTH}
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    AU_MAIN_TYPE ${LEELOO_AU_TYPE}
    VST3_CATEGORIES ${LEELOO_VST3_CAT}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Leeloo can use your microphone to excite the resonator."
    IPHONE_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait
    IPAD_SCREEN_ORIENTATIONS UIInterfaceOrientationPortrait UIInterfaceOrientationLandscapeLeft UIInterfaceOrientationLandscapeRight
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(LeelooData SOURCES Resources/panel.jpg)

set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../core)
set(CORE_SOURCES
    ${CORE}/leeloo_api.cc
    ${CORE}/elements/dsp/exciter.cc
    ${CORE}/elements/dsp/multistage_envelope.cc
    ${CORE}/elements/dsp/ominous_voice.cc
    ${CORE}/elements/dsp/part.cc
    ${CORE}/elements/dsp/resonator.cc
    ${CORE}/elements/dsp/string.cc
    ${CORE}/elements/dsp/tube.cc
    ${CORE}/elements/dsp/voice.cc
    ${CORE}/elements/resources.cc
    ${CORE}/stmlib/dsp/units.cc
    ${CORE}/stmlib/utils/random.cc
)
# TEST makes stmlib use portable C++ instead of ARM assembly.
# _USE_MATH_DEFINES gives M_PI on Windows.
set_source_files_properties(${CORE_SOURCES} PROPERTIES COMPILE_DEFINITIONS "TEST=1;_USE_MATH_DEFINES")

target_sources(Leeloo PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PanelEditor.cpp
    ${CORE_SOURCES})
target_include_directories(Leeloo PRIVATE ${CORE})

target_compile_definitions(Leeloo PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    LEELOO_MUSIC_EFFECT=$<BOOL:${LEELOO_MUSIC_EFFECT}>)

target_link_libraries(Leeloo
    PRIVATE LeelooData juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(CMAKE_SYSTEM_NAME STREQUAL "iOS" AND LEELOO_TEAM_ID)
    set_target_properties(Leeloo Leeloo_AUv3 Leeloo_Standalone PROPERTIES
        XCODE_ATTRIBUTE_DEVELOPMENT_TEAM ${LEELOO_TEAM_ID}
        XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic)
endif()
