cmake_minimum_required(VERSION 3.22)

project(SHIFTR VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# DSP core: no GUI, no AudioProcessor. Unit-testable headless.
# ---------------------------------------------------------------------------
add_library(SHIFTR_DSP STATIC
    Source/Core/Params.cpp
    Source/DSP/Modules.cpp
    Source/DSP/LayerHost.cpp
    Source/Mod/Shape.cpp
    Source/Mod/StepShapes.cpp
    Source/Mod/Sequencer.cpp
    Source/SC/Sidechain.cpp
)

target_include_directories(SHIFTR_DSP PUBLIC Source)
target_compile_definitions(SHIFTR_DSP PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SHIFTR_DSP
    PUBLIC
        juce::juce_audio_basics
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(SHIFTR
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.shiftr"
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcSh
    FORMATS VST3 Standalone
    PRODUCT_NAME "ACNA SHIFTR"
    PLUGIN_CATEGORY "Fx"
    VST3_CATEGORIES "Fx"
    DESCRIPTION "Motion-shaping multi-effects processor"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

target_sources(SHIFTR PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/Core/State.cpp
    Source/Core/PresetManager.cpp
    Source/UI/Theme.cpp
    Source/UI/Widgets.cpp
    Source/UI/ShapeEditor.cpp
    Source/UI/StepStrip.cpp
    Source/UI/LayerRail.cpp
    Source/UI/ModulePanel.cpp
    Source/UI/SidechainBar.cpp
    Source/UI/TopBar.cpp
    Source/UI/PresetBrowser.cpp
)
target_include_directories(SHIFTR PRIVATE Source)
target_compile_definitions(SHIFTR PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
)
target_link_libraries(SHIFTR
    PRIVATE
        SHIFTR_DSP
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(SHIFTR)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
add_executable(SHIFTR_TESTS Tests/TestMain.cpp)
target_include_directories(SHIFTR_TESTS PRIVATE Source)
target_link_libraries(SHIFTR_TESTS PRIVATE SHIFTR_DSP juce::juce_dsp juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Processor integration test: buses, parameters, automation, state round-trip.
# ---------------------------------------------------------------------------
juce_add_console_app(SHIFTR_PROCESSOR_TEST PRODUCT_NAME "SHIFTR Processor Test")

target_sources(SHIFTR_PROCESSOR_TEST PRIVATE
    Tests/ProcessorTest.cpp
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/Core/State.cpp
    Source/Core/PresetManager.cpp
    Source/UI/Theme.cpp
    Source/UI/Widgets.cpp
    Source/UI/ShapeEditor.cpp
    Source/UI/StepStrip.cpp
    Source/UI/LayerRail.cpp
    Source/UI/ModulePanel.cpp
    Source/UI/SidechainBar.cpp
    Source/UI/TopBar.cpp
    Source/UI/PresetBrowser.cpp
)

target_include_directories(SHIFTR_PROCESSOR_TEST PRIVATE Source)
target_compile_definitions(SHIFTR_PROCESSOR_TEST PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(SHIFTR_PROCESSOR_TEST PRIVATE
    SHIFTR_DSP
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_dsp)