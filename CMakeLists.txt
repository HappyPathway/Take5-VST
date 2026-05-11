cmake_minimum_required(VERSION 3.22)
project(Take5Plugin VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── Fetch JUCE ──────────────────────────────────────────────────────────────
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ── Plugin target ────────────────────────────────────────────────────────────
juce_add_plugin(Take5Plugin
    PLUGIN_MANUFACTURER_CODE Djar
    PLUGIN_CODE T5pl
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Take 5 Controller"
    COMPANY_NAME "djaboxx"
    BUNDLE_ID "com.djaboxx.take5controller"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_add_binary_data(Take5Assets SOURCES
    panel.png
)

target_sources(Take5Plugin PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/midi/UsbMidiManager.cpp
    src/midi/NrpnSender.cpp
)

target_include_directories(Take5Plugin PRIVATE src)

target_compile_definitions(Take5Plugin PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(Take5Plugin
    PRIVATE
        Take5Assets
        juce::juce_audio_utils
        juce::juce_audio_plugin_client
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
