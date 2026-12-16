cmake_minimum_required(VERSION 3.22)

# Universal Binary (Apple Silicon + Intel), macOS 11+
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(DR00L_STR1NG VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokaler Pfad (-DJUCE_DIR=...) oder automatisch von GitHub
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)

endif()

juce_add_plugin(DR00LSTR1NG
    PRODUCT_NAME "DR00L STR1NG"
    COMPANY_NAME "B3L3KTRON"
    BUNDLE_ID "com.b3l3ktron.dr00lstr1ng"
    PLUGIN_MANUFACTURER_CODE B3LK
    PLUGIN_CODE Dr0l
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE)

target_sources(DR00LSTR1NG PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(DR00LSTR1NG PRIVATE Source)

# Plugin-Hosting für den FX-Bus (VST3 überall, AU auf macOS)
set(DROOL_HOST_DEFS JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_LV2=0 $<$<PLATFORM_ID:Darwin>:JUCE_PLUGINHOST_AU=1>)

target_compile_definitions(DR00LSTR1NG PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    ${DROOL_HOST_DEFS})

target_link_libraries(DR00LSTR1NG
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Offline-Render-Test (optional: -DDROOL_TESTS=ON) ---
option(DROOL_TESTS "Build offline render test" OFF)
if(DROOL_TESTS)
    juce_add_console_app(DroolRenderTest PRODUCT_NAME "DroolRenderTest")
    target_sources(DroolRenderTest PRIVATE
        tests/RenderTest.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_compile_definitions(DroolRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 ${DROOL_HOST_DEFS})
    target_link_libraries(DroolRenderTest PRIVATE
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
    juce_add_console_app(DroolSnapshot PRODUCT_NAME "DroolSnapshot")
    target_sources(DroolSnapshot PRIVATE tests/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(DroolSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 ${DROOL_HOST_DEFS})
    target_link_libraries(DroolSnapshot PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
    juce_add_console_app(DroolVideo PRODUCT_NAME "DroolVideo")
    target_sources(DroolVideo PRIVATE tests/Video.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(DroolVideo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 ${DROOL_HOST_DEFS})
    target_link_libraries(DroolVideo PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
endif()
