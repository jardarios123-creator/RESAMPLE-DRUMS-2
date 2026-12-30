cmake_minimum_required(VERSION 3.22)
project(ResampleKicks VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    add_compile_options(/utf-8 /bigobj)
endif()
option(RK_ENGINE_ONLY "Build only portable engine and tests, without JUCE" OFF)
option(RK_NATIVE_TESTS "Build a JUCE host that probes the actual VST3" ON)
include(CTest)
find_package(Threads REQUIRED)
add_library(rkengine STATIC Source/Engine.cpp Source/Analysis.cpp)
target_include_directories(rkengine PUBLIC Source)
target_link_libraries(rkengine PUBLIC Threads::Threads)
if(BUILD_TESTING)
    add_executable(EngineTests Tests/EngineTests.cpp)
    target_link_libraries(EngineTests PRIVATE rkengine)
    add_test(NAME portable_engine COMMAND EngineTests)
endif()
if(RK_ENGINE_ONLY)
    return()
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE
    GIT_PROGRESS FALSE)
FetchContent_MakeAvailable(JUCE)
juce_add_binary_data(RKArtwork SOURCES Assets/Panel.png)
juce_add_plugin(ResampleKicks
    COMPANY_NAME "Resample Kicks"
    BUNDLE_ID "audio.resamplekicks.rk01"
    PLUGIN_MANUFACTURER_CODE Rsmp
    PLUGIN_CODE Rkxs
    FORMATS VST3
    PRODUCT_NAME "Resample Kicks"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum Sampler)

function(rk_sources target)
    target_sources(${target} PRIVATE Source/Processor.cpp Source/Editor.cpp)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_FLAC=1)
    target_link_libraries(${target} PRIVATE rkengine RKArtwork
        juce::juce_audio_processors juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
endfunction()
rk_sources(ResampleKicks)
if(BUILD_TESTING AND RK_NATIVE_TESTS)
    juce_add_console_app(RKProbe PRODUCT_NAME "RKProbe")
    rk_sources(RKProbe)
    target_sources(RKProbe PRIVATE Tests/NativeTests.cpp)
    target_compile_definitions(RKProbe PRIVATE JUCE_PLUGINHOST_VST3=1)
    add_dependencies(RKProbe ResampleKicks_VST3)
    add_test(NAME native_vst3 COMMAND RKProbe
        "${CMAKE_CURRENT_BINARY_DIR}/ResampleKicks_artefacts/$<CONFIG>/VST3/Resample Kicks.vst3")
    set_tests_properties(native_vst3 PROPERTIES TIMEOUT 120)
endif()
