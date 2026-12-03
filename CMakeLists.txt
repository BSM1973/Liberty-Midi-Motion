cmake_minimum_required(VERSION 3.22)
# Pin a backwards-compatible deployment target before compiler detection.
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment target")
endif()
project(LibertyMidiMotion VERSION 0.4.4 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(LibertyMidiMotion
  COMPANY_NAME "Liberty Music Software"
  BUNDLE_ID com.libertymusicsoftware.midimotion
  PLUGIN_MANUFACTURER_CODE Lbms
  PLUGIN_CODE Lmmo
  FORMATS ${formats}
  PRODUCT_NAME "Liberty MIDI Motion"
  IS_SYNTH FALSE
  IS_MIDI_EFFECT TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(LibertyMidiMotion PRIVATE Source/Plugin.cpp)
target_compile_definitions(LibertyMidiMotion PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(LibertyMidiMotion PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
enable_testing()
add_executable(MotionTests Tests/MotionTests.cpp)
target_include_directories(MotionTests PRIVATE Source)
add_test(NAME MidiFoundation COMMAND MotionTests)

juce_add_console_app(MotionUiQA PRODUCT_NAME "Motion UI QA")
target_sources(MotionUiQA PRIVATE Tests/MotionUiQA.cpp)
target_compile_definitions(MotionUiQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionUiQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME NativeGeometry COMMAND MotionUiQA "${CMAKE_BINARY_DIR}/motion-ui-qa")
