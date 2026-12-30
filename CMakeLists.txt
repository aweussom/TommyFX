# SPDX-License-Identifier: GPL-3.0-or-later
# TommyFX - effects for one track, VST3 for Windows 11. Build: pwsh -File ..\..\common\build.ps1 effects\TommyFX
cmake_minimum_required(VERSION 3.25)
project(TommyFX VERSION 0.1.0 LANGUAGES C CXX RC)
include(../../common/cmake/TommyInstrument.cmake) # JUCE, the compiler's options; the shell itself is for instruments

# Airwindows (MIT), unchanged but for one line (CREDITS.md). Each defines the same global names, so createEffectInstance gets the plug-in's
# name in its own files; the classes themselves have different names.
set(AIRWINDOWS kCathedral5 kGuitarHall2 Verbity2 kPlate140 kPlate240 kPlateA kWoodRoom ButterComp2 Galactic3)
add_library(airwindows STATIC)
foreach(n IN LISTS AIRWINDOWS)
  set(files "engine/airwindows/${n}/${n}.cpp" "engine/airwindows/${n}/${n}Proc.cpp")
  target_sources(airwindows PRIVATE ${files})
  set_source_files_properties(${files} PROPERTIES COMPILE_DEFINITIONS "createEffectInstance=aw_create_${n}" INCLUDE_DIRECTORIES
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/airwindows/${n}")
  configure_file(source/AirwindowsCopy.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/airwindows/${n}Copy.cpp" @ONLY)
  target_sources(airwindows PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/airwindows/${n}Copy.cpp")
  set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/airwindows/${n}Copy.cpp" PROPERTIES INCLUDE_DIRECTORIES
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/airwindows/${n}")
endforeach()
tommy_engine_options(airwindows)
target_compile_options(airwindows PRIVATE /w)
target_compile_definitions(airwindows PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS NOMINMAX)
target_include_directories(airwindows PUBLIC engine/shim)

# Neural Amp Modeler's core (MIT; Eigen MPL-2.0, nlohmann json MIT), pinned. The models are never part of the plug-in.
include(FetchContent)
FetchContent_Declare(nam GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
  GIT_TAG 98e6836298529c130241c3a54fc990a2c841f3ec GIT_SUBMODULES Dependencies/eigen Dependencies/nlohmann)
FetchContent_GetProperties(nam)
if(NOT nam_POPULATED)
  FetchContent_Populate(nam)
endif()
file(GLOB NAM_SOURCES "${nam_SOURCE_DIR}/NAM/*.cpp" "${nam_SOURCE_DIR}/NAM/wavenet/*.cpp" "${nam_SOURCE_DIR}/NAM/standard/a2/*.cpp")
# objects, not a library: each model type registers itself in a static initializer, which a linker drops from a library
add_library(nam OBJECT ${NAM_SOURCES})
target_include_directories(nam PUBLIC "${nam_SOURCE_DIR}" "${nam_SOURCE_DIR}/Dependencies/eigen" "${nam_SOURCE_DIR}/Dependencies/nlohmann" "${nam_SOURCE_DIR}/NAM")
target_compile_definitions(nam PUBLIC NAM_SAMPLE_FLOAT NOMINMAX _USE_MATH_DEFINES)
target_compile_options(nam PRIVATE /w /utf-8 /bigobj /arch:AVX2)
set(NAM_EXAMPLES "${nam_SOURCE_DIR}/example_models")

juce_add_binary_data(TommyAssets SOURCES "${TOMMY_COMMON}/assets/fonts/Inter-Regular.ttf"
  "${TOMMY_COMMON}/assets/fonts/Inter-Medium.ttf" "${TOMMY_COMMON}/assets/fonts/Inter-SemiBold.ttf")
juce_add_plugin(TommyFX PRODUCT_NAME "Wfx" COMPANY_NAME "Aweussom" BUNDLE_ID "com.aweussom.TommyFX"
  PLUGIN_MANUFACTURER_CODE Awsm PLUGIN_CODE TmFx FORMATS VST3 VST3_CATEGORIES Fx
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE)

add_library(Effect INTERFACE)
target_sources(Effect INTERFACE source/PluginProcessor.cpp source/PluginEditor.cpp source/Amp.cpp $<TARGET_OBJECTS:nam> "${TOMMY_COMMON}/source/LookAndFeel.cpp")
target_include_directories(Effect INTERFACE source "${TOMMY_COMMON}/source")
target_compile_options(Effect INTERFACE /utf-8 /Zc:__cplusplus /Zc:preprocessor /bigobj /arch:AVX2)
target_compile_definitions(Effect INTERFACE _USE_MATH_DEFINES NOMINMAX JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Effect INTERFACE airwindows nam TommyAssets juce::juce_audio_utils juce::juce_dsp juce::juce_audio_processors juce::juce_gui_basics
  juce::juce_recommended_config_flags)
target_link_libraries(TommyFX PRIVATE Effect)
# the parameter table for hosts that build their own panel (JJazzLab): Contents/Resources, beside moduleinfo.json; copied on every build
add_custom_target(parameter_table ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/TommyFX_artefacts/$<CONFIG>/VST3/Wfx.vst3/Contents/Resources"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/docs/TommyFX-parameters.tsv"
    "${CMAKE_CURRENT_BINARY_DIR}/TommyFX_artefacts/$<CONFIG>/VST3/Wfx.vst3/Contents/Resources/Wfx-parameters.tsv"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/docs/TommyFX-presets.tsv"
    "${CMAKE_CURRENT_BINARY_DIR}/TommyFX_artefacts/$<CONFIG>/VST3/Wfx.vst3/Contents/Resources/Wfx-presets.tsv" VERBATIM)
add_dependencies(TommyFX_VST3 parameter_table)
# The NAM objects again, straight into the plug-in: juce_add_plugin puts Effect's sources into a static library (TommyFX), and the
# linker takes from it only what something refers to. Nothing refers to container.obj, whose static initializer registers
# SlimmableContainer (what the trainer writes since 0.7): every model trained here failed to load in the plug-in while the
# tests, which link the objects directly, loaded them (2026-12-21).
target_sources(TommyFX_VST3 PRIVATE $<TARGET_OBJECTS:nam>)

FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.8.1 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)
add_executable(Tests tests/FxTests.cpp "${TOMMY_COMMON}/tests/Main.cpp")
target_link_libraries(Tests PRIVATE Effect Catch2::Catch2)
target_compile_definitions(Tests PRIVATE NAM_EXAMPLES="${NAM_EXAMPLES}" JucePlugin_Name="Wfx" JUCE_STANDALONE_APPLICATION=0 JUCE_MODAL_LOOPS_PERMITTED=1)
