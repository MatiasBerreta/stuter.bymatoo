cmake_minimum_required(VERSION 3.22)

project(STUTER_BYMATOO VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Runtime de MSVC estático: anda en cualquier PC con Windows sin instalar nada más.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(STUTER_BUILD_TESTS "Compila las pruebas (motor, plugin y captura de la interfaz)" OFF)

set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(MSVC)
    add_compile_options(/utf-8 /bigobj)
endif()

set(STUTER_VERSION 1.0.0)

juce_add_plugin(StuterByMatoo
    VERSION ${STUTER_VERSION}
    COMPANY_NAME "Matoo"
    COMPANY_WEBSITE "https://github.com/MatiasBerreta"
    PLUGIN_MANUFACTURER_CODE Mato
    PLUGIN_CODE Stut
    PRODUCT_NAME "STUTER_BYMATOO"
    PLUGIN_NAME "STUTER.byMatoo"
    BUNDLE_ID "com.matoo.stuterbymatoo"
    FORMATS VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(STUTER_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
set(STUTER_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
                JUCE_USE_MP3AUDIOFORMAT=1)

target_sources(StuterByMatoo PRIVATE ${STUTER_SOURCES})
target_compile_definitions(StuterByMatoo PUBLIC ${STUTER_DEFS})
target_link_libraries(StuterByMatoo
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

if(STUTER_BUILD_TESTS)
    juce_add_console_app(StuterTest PRODUCT_NAME "StuterTest")
    target_sources(StuterTest PRIVATE Tests/StuterTest.cpp ${STUTER_SOURCES})
    target_compile_definitions(StuterTest PRIVATE ${STUTER_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="STUTER.byMatoo" JucePlugin_VersionString="${STUTER_VERSION}")
    target_link_libraries(StuterTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
