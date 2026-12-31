cmake_minimum_required(VERSION 3.22)
# GitHub numbers its builds. The app shows 1.<number> and offers any higher one as an update; 0 is a build of your own.
set(OBS_BUILD 0 CACHE STRING "Number of this build")
project(ObsidianSamples VERSION 1.${OBS_BUILD}.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: build the Visual C++ runtime into the plugin, so it loads on any PC.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE and the tempo/pitch library are downloaded the first time.
# Already have them? -DOBS_JUCE_PATH=... -DOBS_STRETCH_PATH=... -DOBS_LINEAR_PATH=...
set(OBS_JUCE_PATH    "" CACHE PATH "Optional path to JUCE")
set(OBS_STRETCH_PATH "" CACHE PATH "Optional path to signalsmith-stretch")
set(OBS_LINEAR_PATH  "" CACHE PATH "Optional path to signalsmith-linear")
option(OBS_TESTS "Build the test programs" OFF)

include(FetchContent)
if(OBS_JUCE_PATH)
    add_subdirectory(${OBS_JUCE_PATH} ${CMAKE_BINARY_DIR}/JUCE)
else()
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE GIT_PROGRESS TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

add_library(obs_stretch INTERFACE)
if(OBS_STRETCH_PATH AND OBS_LINEAR_PATH)
    target_include_directories(obs_stretch SYSTEM INTERFACE ${OBS_STRETCH_PATH}/include ${OBS_LINEAR_PATH}/include)
else()
    FetchContent_Declare(stretch_src GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git GIT_TAG 88061fd4eda56a2353c5d65c74aa3f4ccf76f9da SOURCE_SUBDIR none)
    FetchContent_Declare(linear_src  GIT_REPOSITORY https://github.com/Signalsmith-Audio/linear.git GIT_TAG 7bb1c8f36794d6980080ce817c91f8da8fe56a66 SOURCE_SUBDIR none)
    FetchContent_MakeAvailable(stretch_src linear_src)
    target_include_directories(obs_stretch SYSTEM INTERFACE ${stretch_src_SOURCE_DIR}/include ${linear_src_SOURCE_DIR}/include)
endif()

juce_add_plugin(ObsidianSamples
    COMPANY_NAME             "Emil"
    BUNDLE_ID                "com.emil.obsidiansamples"
    PLUGIN_MANUFACTURER_CODE Emil
    PLUGIN_CODE              Osm1
    FORMATS                  VST3 Standalone
    PRODUCT_NAME             "Obsidian Samples"
    DESCRIPTION              "Find, hear and drag in your samples"
    IS_SYNTH                 TRUE
    NEEDS_MIDI_INPUT         TRUE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES          Instrument Sampler
    ICON_BIG                 ${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png
    COPY_PLUGIN_AFTER_BUILD  FALSE)

juce_add_binary_data(ObsData HEADER_NAME BinaryData.h NAMESPACE BinaryData SOURCES
    Source/Sort.js
    Resources/fonts/Figtree-Medium.ttf
    Resources/fonts/Figtree-SemiBold.ttf
    Resources/fonts/Figtree-Bold.ttf)

set(OBS_ENGINE Source/Library.cpp Source/Prefs.cpp Source/Player.cpp Source/Browse.cpp Source/Updater.cpp)
set_source_files_properties(Source/Updater.cpp PROPERTIES COMPILE_DEFINITIONS OBS_BUILD=${OBS_BUILD})
target_sources(ObsidianSamples PRIVATE ${OBS_ENGINE} Source/Look.cpp Source/MainView.cpp Source/Plugin.cpp Source/Standalone.cpp)
target_include_directories(ObsidianSamples PRIVATE Source)

set(OBS_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_compile_definitions(ObsidianSamples PUBLIC ${OBS_DEFS} JUCE_MODAL_LOOPS_PERMITTED=0 JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 JUCE_ASIO=1 JUCE_WASAPI=1 JUCE_DIRECTSOUND=1)

target_link_libraries(ObsidianSamples
    PRIVATE ObsData obs_stretch juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_javascript
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(OBS_TESTS)
    # what the engine does, checked without a screen
    juce_add_console_app(obs_tests PRODUCT_NAME "obs_tests")
    target_sources(obs_tests PRIVATE tests/Tests.cpp ${OBS_ENGINE})
    target_include_directories(obs_tests PRIVATE Source)
    target_compile_definitions(obs_tests PRIVATE ${OBS_DEFS})
    target_link_libraries(obs_tests PRIVATE ObsData obs_stretch juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_javascript PUBLIC juce::juce_recommended_config_flags)

    # the whole window: pictures of it, and a robot that clicks through everything
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/Source/MainView.cpp)
    juce_add_console_app(obs_screens PRODUCT_NAME "obs_screens")
    target_sources(obs_screens PRIVATE tests/Screens.cpp ${OBS_ENGINE} Source/Look.cpp)
    target_include_directories(obs_screens PRIVATE Source)
    target_compile_definitions(obs_screens PRIVATE ${OBS_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(obs_screens PRIVATE ObsData obs_stretch juce::juce_audio_utils juce::juce_dsp juce::juce_cryptography juce::juce_javascript PUBLIC juce::juce_recommended_config_flags)
    endif()
endif()
