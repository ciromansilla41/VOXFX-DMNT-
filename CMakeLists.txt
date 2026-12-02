cmake_minimum_required(VERSION 3.22)
project(Vaiven VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(VAIVEN_FORMATS "VST3;Standalone" CACHE STRING "Formatos a compilar")

juce_add_plugin(Vaiven
    COMPANY_NAME "Vaiven"
    PLUGIN_MANUFACTURER_CODE Vaiv
    PLUGIN_CODE Vchp
    FORMATS ${VAIVEN_FORMATS}
    PRODUCT_NAME "Vaiven"
    VST3_CATEGORIES Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Vaiven PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Vaiven PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Vaiven
    PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

if(VAIVEN_FORMATS MATCHES "Standalone")
    target_link_libraries(Vaiven PRIVATE juce::juce_audio_utils)
endif()

# Test de interfaz/flujo (opcional): cmake -DVAIVEN_BUILD_TESTS=ON
option(VAIVEN_BUILD_TESTS "Compilar tests" OFF)
if(VAIVEN_BUILD_TESTS)
    juce_add_console_app(VaivenUiTest PRODUCT_NAME "VaivenUiTest")
    target_sources(VaivenUiTest PRIVATE tests/ui_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(VaivenUiTest PRIVATE Source)
    target_compile_definitions(VaivenUiTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(VaivenUiTest
        PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_dsp juce::juce_gui_basics
        PUBLIC  juce::juce_recommended_config_flags)
endif()
