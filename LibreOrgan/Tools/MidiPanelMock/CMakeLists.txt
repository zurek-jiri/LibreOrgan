# The MIDI panel mock: a stand-in for a hardware stop panel (tabs with displays and lamps, momentary
# buttons, text and number displays, value bars) to try LibreOrgan's and Hauptwerk's two-way MIDI on.
# For our own tests only - never part of a release, never built by CI.
cmake_minimum_required(VERSION 3.22)
project(MidiPanelMock VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(MOCK_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../JUCE" CACHE PATH "The JUCE folder")
add_subdirectory("${MOCK_JUCE_DIR}" juce)

juce_add_gui_app(MidiPanelMock PRODUCT_NAME "MidiPanelMock")
juce_generate_juce_header(MidiPanelMock)
target_sources(MidiPanelMock PRIVATE Main.cpp)
target_compile_definitions(MidiPanelMock PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MidiPanelMock,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MidiPanelMock,JUCE_VERSION>")
target_link_libraries(MidiPanelMock PRIVATE
    juce::juce_gui_basics
    juce::juce_audio_devices
    juce::juce_recommended_config_flags)
