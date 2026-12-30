# SPDX-License-Identifier: GPL-3.0-or-later
# TommyLowEnd - a bass's low end: its shape, a compressor, and room for the kick drum, VST3 for Windows 11.
# Part of TommyFX's repository. Build: pwsh -File ..\..\..\common\build.ps1 effects\TommyFX\TommyLowEnd
cmake_minimum_required(VERSION 3.25)
project(TommyLowEnd VERSION 0.1.0 LANGUAGES C CXX RC)
include(../../../common/cmake/TommyInstrument.cmake) # JUCE, the compiler's options; the shell itself is for instruments

# Airwindows PurestSquish (MIT), from TommyFX's engine folder, unchanged (../CREDITS.md)
set(SQUISH ../engine/airwindows/PurestSquish/PurestSquish.cpp ../engine/airwindows/PurestSquish/PurestSquishProc.cpp)
add_library(airwindows STATIC ${SQUISH})
set_source_files_properties(${SQUISH} PROPERTIES
  COMPILE_DEFINITIONS "createEffectInstance=aw_create_PurestSquish")
tommy_engine_options(airwindows)
target_compile_options(airwindows PRIVATE /w)
target_compile_definitions(airwindows PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_include_directories(airwindows PUBLIC ../engine/shim ../engine/airwindows/PurestSquish)

juce_add_binary_data(TommyAssets SOURCES "${TOMMY_COMMON}/assets/fonts/Inter-Regular.ttf"
  "${TOMMY_COMMON}/assets/fonts/Inter-Medium.ttf" "${TOMMY_COMMON}/assets/fonts/Inter-SemiBold.ttf")
juce_add_plugin(TommyLowEnd PRODUCT_NAME "Wlowend" COMPANY_NAME "Aweussom" BUNDLE_ID "com.aweussom.TommyLowEnd"
  PLUGIN_MANUFACTURER_CODE Awsm PLUGIN_CODE TmLe FORMATS VST3 VST3_CATEGORIES Fx Dynamics
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE)

add_library(Effect INTERFACE)
target_sources(Effect INTERFACE source/PluginProcessor.cpp source/PluginEditor.cpp "${TOMMY_COMMON}/source/LookAndFeel.cpp")
target_include_directories(Effect INTERFACE source "${TOMMY_COMMON}/source")
target_compile_options(Effect INTERFACE /utf-8 /Zc:__cplusplus /Zc:preprocessor /bigobj /arch:AVX2)
target_compile_definitions(Effect INTERFACE _USE_MATH_DEFINES NOMINMAX JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Effect INTERFACE airwindows TommyAssets juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
  juce::juce_recommended_config_flags)
target_link_libraries(TommyLowEnd PRIVATE Effect)
# the parameter table for hosts that build their own panel (JJazzLab): Contents/Resources, beside moduleinfo.json; copied on every build
add_custom_target(parameter_table ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/TommyLowEnd_artefacts/$<CONFIG>/VST3/Wlowend.vst3/Contents/Resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/docs/TommyLowEnd-parameters.tsv"
    "${CMAKE_CURRENT_BINARY_DIR}/TommyLowEnd_artefacts/$<CONFIG>/VST3/Wlowend.vst3/Contents/Resources/Wlowend-parameters.tsv"
  VERBATIM)
add_dependencies(TommyLowEnd_VST3 parameter_table)

include(FetchContent)
FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.8.1 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)
add_executable(Tests tests/LowEndTests.cpp "${TOMMY_COMMON}/tests/Main.cpp")
target_link_libraries(Tests PRIVATE Effect Catch2::Catch2)
target_compile_definitions(Tests PRIVATE JucePlugin_Name="Wlowend" JUCE_STANDALONE_APPLICATION=0 JUCE_MODAL_LOOPS_PERMITTED=1)
