cmake_minimum_required(VERSION 3.22)

project(KlopBeatPuller VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Shared core sources (BPM + key detection + download job). JUCE modules are
# INTERFACE libraries that compile into each consumer, so these files are
# added to every target directly instead of going through a static lib.
set(KLOP_CORE_SOURCES
    Source/BpmDetector.cpp
    Source/KeyDetector.cpp
    Source/BeatAligner.cpp
    Source/BeatFetcher.cpp
    Source/ToolLocator.cpp
)

set(KLOP_COMMON_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1
)

# ---------------------------------------------------------------------------
# The plugin (VST3 + a Standalone exe that is handy for quick testing)
# ---------------------------------------------------------------------------
juce_add_plugin(KlopBeatPuller
    COMPANY_NAME             "Klop"
    PRODUCT_NAME             "Klop Beat Puller"
    PLUGIN_MANUFACTURER_CODE Klop
    PLUGIN_CODE              Kbp1
    FORMATS                  VST3 Standalone
    IS_SYNTH                 TRUE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        TRUE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD  FALSE
    VST3_CATEGORIES          Instrument Sampler
)

target_sources(KlopBeatPuller PRIVATE
    ${KLOP_CORE_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PixelArt.cpp
    Source/PixelLookAndFeel.cpp
)
target_include_directories(KlopBeatPuller PRIVATE Source)
target_compile_definitions(KlopBeatPuller PUBLIC
    ${KLOP_COMMON_DEFS}
    JUCE_VST3_CAN_REPLACE_VST2=0
)
target_link_libraries(KlopBeatPuller
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# Console tools: synthetic-loop tests and a file-analysis CLI
# ---------------------------------------------------------------------------
foreach(tool BpmTests BpmCli)
    juce_add_console_app(${tool} PRODUCT_NAME "${tool}")
    target_sources(${tool} PRIVATE ${KLOP_CORE_SOURCES})
    target_include_directories(${tool} PRIVATE Source)
    target_compile_definitions(${tool} PRIVATE ${KLOP_COMMON_DEFS})
    target_link_libraries(${tool}
        PRIVATE
            juce::juce_audio_formats
            juce::juce_dsp
            juce::juce_events
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
endforeach()
target_sources(BpmTests PRIVATE Tests/BpmTests.cpp)
target_sources(BpmCli   PRIVATE Tools/BpmCli.cpp)

# UI snapshot: renders the editor to PNG without a DAW
juce_add_gui_app(UiSnapshot PRODUCT_NAME "UiSnapshot")
target_sources(UiSnapshot PRIVATE
    ${KLOP_CORE_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PixelArt.cpp
    Source/PixelLookAndFeel.cpp
    Tools/UiSnapshot.cpp
)
target_include_directories(UiSnapshot PRIVATE Source)
target_compile_definitions(UiSnapshot PRIVATE
    ${KLOP_COMMON_DEFS}
    JUCE_STANDALONE_APPLICATION=1
    JucePlugin_Name="Klop Beat Puller"
)
target_link_libraries(UiSnapshot
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
set_target_properties(UiSnapshot PROPERTIES WIN32_EXECUTABLE FALSE)

# GitHub banner generator: renders assets/banner.png (2560x840) and assets/social-preview.png (1280x640)
juce_add_gui_app(BannerGen PRODUCT_NAME "BannerGen")
target_sources(BannerGen PRIVATE
    ${KLOP_CORE_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PixelArt.cpp
    Source/PixelLookAndFeel.cpp
    Tools/GenerateBanners.cpp
)
target_include_directories(BannerGen PRIVATE Source)
target_compile_definitions(BannerGen PRIVATE
    ${KLOP_COMMON_DEFS}
    JUCE_STANDALONE_APPLICATION=1
    JucePlugin_Name="Klop Beat Puller"
)
target_link_libraries(BannerGen
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
set_target_properties(BannerGen PROPERTIES WIN32_EXECUTABLE FALSE)

enable_testing()
add_test(NAME bpm_tests COMMAND BpmTests)
