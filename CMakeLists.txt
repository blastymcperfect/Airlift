cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
project(Airlift VERSION 0.3.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_DIR is given, otherwise download JUCE 8.0.4
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(AL_FORMATS VST3 AU)
else()
    set(AL_FORMATS VST3)
endif()

juce_add_plugin(Airlift
    COMPANY_NAME "Emersonar"
    COMPANY_WEBSITE "https://github.com/blastymcperfect"
    BUNDLE_ID com.emersonar.airlift
    # Internal IDs: NEVER change these, even when the product is renamed.
    # DAWs find the plug-in in saved sessions by these codes, not by its name.
    PLUGIN_MANUFACTURER_CODE Emsr
    PLUGIN_CODE Arlf
    FORMATS ${AL_FORMATS}
    PRODUCT_NAME "Airlift"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect)

# fonts (Montserrat, JetBrains Mono: SIL Open Font License) and the Emersonar logo
juce_add_binary_data(AirliftData SOURCES
    Resources/Montserrat-Light.ttf Resources/Montserrat-Regular.ttf Resources/Montserrat-SemiBold.ttf Resources/Montserrat-Bold.ttf
    Resources/JetBrainsMono-Regular.ttf Resources/GN_AM_logos_Emersonar.svg)

target_sources(Airlift PRIVATE
    Source/AirliftDSP.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Airlift PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Airlift
    PRIVATE AirliftData juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Offline tests: run the engine on test signals and render the plug-in window to PNG
option(AL_BUILD_TESTS "Build offline test tools" OFF)
if(AL_BUILD_TESTS)
    juce_add_console_app(AirliftTest PRODUCT_NAME "AirliftTest")
    target_sources(AirliftTest PRIVATE Source/AirliftDSP.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp tests/AirliftTest.cpp)
    target_compile_definitions(AirliftTest PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Airlift" JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AirliftTest PRIVATE AirliftData juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()

# NaN/Inf torture test (Emersonar build standard): hosts the built VST3 like a DAW and tries to
# break it. Built only in CI (-DEMSR_TORTURE=ON); never shipped.
option(EMSR_TORTURE "Build the NaN/Inf torture test host" OFF)
if(EMSR_TORTURE)
    juce_add_console_app(EmersonarTorture PRODUCT_NAME "EmersonarTorture")
    target_sources(EmersonarTorture PRIVATE tools/torture/TortureHost.cpp)
    target_compile_definitions(EmersonarTorture PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(EmersonarTorture PRIVATE juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)
endif()
