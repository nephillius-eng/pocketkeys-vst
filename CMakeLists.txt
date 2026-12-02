cmake_minimum_required(VERSION 3.22)
project(PocketKeysVST VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
endif()

# JUCE 8 (AGPLv3 / commercial). Expected at third_party/JUCE (git clone --depth 1 --branch 8.0.4 ...).
add_subdirectory(third_party/JUCE)

# The phone app's sample library, packed by tools/pack_samples.py
juce_add_binary_data(PKBank SOURCES Resources/pocketkeys.pkbank)

set(PK_SOURCES
  Source/SampleBank.cpp
  Source/SamplerEngine.cpp
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

set(PK_DEFS
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_USE_MP3AUDIOFORMAT=1)

juce_add_plugin(PocketKeys
  COMPANY_NAME "PocketKeys"
  BUNDLE_ID com.pocketkeys.vst
  PLUGIN_MANUFACTURER_CODE Pkys
  PLUGIN_CODE Pkk1
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Sampler
  FORMATS VST3 Standalone
  PRODUCT_NAME "PocketKeys")
target_sources(PocketKeys PRIVATE ${PK_SOURCES})
target_compile_definitions(PocketKeys PUBLIC ${PK_DEFS})
target_link_libraries(PocketKeys
  PRIVATE PKBank juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Offline engine test (no DAW needed)
juce_add_console_app(PKRenderTest PRODUCT_NAME "PKRenderTest")
target_sources(PKRenderTest PRIVATE Tests/RenderTest.cpp ${PK_SOURCES})
target_compile_definitions(PKRenderTest PRIVATE ${PK_DEFS} JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(PKRenderTest PRIVATE PKBank juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

# Loads the BUILT .vst3 through JUCE's VST3 host code (the same path a DAW uses) and plays notes.
juce_add_console_app(PKHostTest PRODUCT_NAME "PKHostTest")
target_sources(PKHostTest PRIVATE Tests/HostTest.cpp)
target_compile_definitions(PKHostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(PKHostTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
