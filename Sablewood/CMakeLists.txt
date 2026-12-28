cmake_minimum_required(VERSION 3.22)
project(SablewoodKeys VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "")

# JUCE is downloaded automatically. To use your own copy: -DJUCE_DIR_LOCAL=/path/to/JUCE
if(JUCE_DIR_LOCAL)
  add_subdirectory(${JUCE_DIR_LOCAL} JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
  set(FORMATS VST3 AU Standalone)
elseif(WIN32)
  set(FORMATS VST3 Standalone)
else()
  set(FORMATS VST3)
endif()

juce_add_plugin(SablewoodKeys
  COMPANY_NAME "Sablewood" BUNDLE_ID com.sablewood.keys
  PLUGIN_MANUFACTURER_CODE Sblw PLUGIN_CODE Sbk1
  FORMATS ${FORMATS} PRODUCT_NAME "Sablewood Keys"
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
  VST3_CATEGORIES Instrument Piano AU_MAIN_TYPE kAudioUnitType_MusicDevice)
target_sources(SablewoodKeys PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_definitions(SablewoodKeys PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0)
target_link_libraries(SablewoodKeys PRIVATE juce::juce_audio_processors juce::juce_gui_basics
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
if(APPLE OR WIN32)
  target_link_libraries(SablewoodKeys PRIVATE juce::juce_audio_utils)
endif()

add_executable(EngineTest EXCLUDE_FROM_ALL Tests/EngineTest.cpp)
