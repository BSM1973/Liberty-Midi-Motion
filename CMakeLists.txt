cmake_minimum_required(VERSION 3.22)
# Pin a backwards-compatible deployment target before compiler detection.
if(CMAKE_HOST_APPLE AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment target")
endif()
project(LibertyMidiMotion VERSION 0.5.63 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
# VST3 hosts such as Live need an audio bus and an ordinary instrument class.
# Keep the separate native MIDI processor AU type and original component identifiers.
function(motion_plugin target)
  target_sources(${target} PRIVATE Source/Plugin.cpp)
  target_compile_definitions(${target} PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(${target} PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)
endfunction()
juce_add_plugin(LibertyMidiMotion
  COMPANY_NAME "Liberty Music Software"
  BUNDLE_ID com.libertymusicsoftware.midimotion
  PLUGIN_MANUFACTURER_CODE Lbms
  PLUGIN_CODE Lmmo
  FORMATS VST3
  PRODUCT_NAME "Liberty MIDI Motion"
  IS_SYNTH TRUE
  IS_MIDI_EFFECT FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE)
motion_plugin(LibertyMidiMotion)
target_compile_definitions(LibertyMidiMotion PRIVATE MOTION_VST3_INSTRUMENT=1)
if(APPLE)
  juce_add_plugin(LibertyMidiMotionNativeAU
    COMPANY_NAME "Liberty Music Software"
    BUNDLE_ID com.libertymusicsoftware.midimotion
    PLUGIN_MANUFACTURER_CODE Lbms
    PLUGIN_CODE Lmmo
    FORMATS AU
    PRODUCT_NAME "Liberty MIDI Motion"
    IS_SYNTH FALSE
    IS_MIDI_EFFECT TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE)
  motion_plugin(LibertyMidiMotionNativeAU)
endif()
enable_testing()
add_executable(MotionTests Tests/MotionTests.cpp)
target_include_directories(MotionTests PRIVATE Source)
add_test(NAME MidiFoundation COMMAND MotionTests)
add_executable(MotionStateMatrix Tests/MotionStateMatrix.cpp)
target_include_directories(MotionStateMatrix PRIVATE Source)
add_test(NAME StateMatrix COMMAND MotionStateMatrix)

juce_add_console_app(MotionUiQA PRODUCT_NAME "Motion UI QA")
target_sources(MotionUiQA PRIVATE Tests/MotionUiQA.cpp)
target_compile_definitions(MotionUiQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionUiQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME NativeGeometry COMMAND MotionUiQA "${CMAKE_BINARY_DIR}/motion-ui-qa")

juce_add_console_app(MotionVst3QA PRODUCT_NAME "Motion VST3 QA")
target_sources(MotionVst3QA PRIVATE Tests/MotionVst3QA.cpp)
target_compile_definitions(MotionVst3QA PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionVst3QA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_dependencies(MotionVst3QA LibertyMidiMotion_VST3)
add_test(NAME NativeVST3 COMMAND MotionVst3QA "${CMAKE_BINARY_DIR}/LibertyMidiMotion_artefacts/$<CONFIG>/VST3/Liberty MIDI Motion.vst3")

juce_add_console_app(MotionArpLoadQA PRODUCT_NAME "Motion ARP Load QA")
target_sources(MotionArpLoadQA PRIVATE Tests/MotionArpLoadQA.cpp)
target_include_directories(MotionArpLoadQA PRIVATE Source)
target_compile_definitions(MotionArpLoadQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionArpLoadQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ArpLoadMatrix COMMAND MotionArpLoadQA "${CMAKE_BINARY_DIR}/motion-ui-qa/arp-load-matrix.csv")

juce_add_console_app(MotionArpReleaseQA PRODUCT_NAME "MotionArpReleaseQA")
target_sources(MotionArpReleaseQA PRIVATE Tests/MotionArpReleaseQA.cpp)
target_include_directories(MotionArpReleaseQA PRIVATE Source)
target_compile_definitions(MotionArpReleaseQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionArpReleaseQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ArpReleaseMatrix COMMAND MotionArpReleaseQA )

juce_add_console_app(MotionSeqDirectionQA PRODUCT_NAME "MotionSeqDirectionQA")
target_sources(MotionSeqDirectionQA PRIVATE Tests/MotionSeqDirectionQA.cpp)
target_include_directories(MotionSeqDirectionQA PRIVATE Source)
target_compile_definitions(MotionSeqDirectionQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionSeqDirectionQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME SeqDirectionMatrix COMMAND MotionSeqDirectionQA )

juce_add_console_app(MotionArpAppendQA PRODUCT_NAME "MotionArpAppendQA")
target_sources(MotionArpAppendQA PRIVATE Tests/MotionArpAppendQA.cpp)
target_include_directories(MotionArpAppendQA PRIVATE Source)
target_compile_definitions(MotionArpAppendQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionArpAppendQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ArpAppendAB COMMAND MotionArpAppendQA "${CMAKE_BINARY_DIR}/motion-ui-qa/arp-append-ab.csv")

juce_add_console_app(MotionSeqProbabilityQA PRODUCT_NAME "MotionSeqProbabilityQA")
target_sources(MotionSeqProbabilityQA PRIVATE Tests/MotionSeqProbabilityQA.cpp)
target_include_directories(MotionSeqProbabilityQA PRIVATE Source)
target_compile_definitions(MotionSeqProbabilityQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionSeqProbabilityQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME SeqProbabilityMatrix COMMAND MotionSeqProbabilityQA "${CMAKE_BINARY_DIR}/motion-ui-qa/seq-probability-matrix.csv")

juce_add_console_app(MotionTransportQA PRODUCT_NAME "MotionTransportQA")
target_sources(MotionTransportQA PRIVATE Tests/MotionTransportQA.cpp)
target_include_directories(MotionTransportQA PRIVATE Source)
target_compile_definitions(MotionTransportQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionTransportQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME TransportMatrix COMMAND MotionTransportQA)

juce_add_console_app(MotionGlobalTimingQA PRODUCT_NAME "MotionGlobalTimingQA")
target_sources(MotionGlobalTimingQA PRIVATE Tests/MotionGlobalTimingQA.cpp)
target_include_directories(MotionGlobalTimingQA PRIVATE Source)
target_compile_definitions(MotionGlobalTimingQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionGlobalTimingQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME GlobalTimingMatrix COMMAND MotionGlobalTimingQA)

juce_add_console_app(MotionArpIdleQA PRODUCT_NAME "MotionArpIdleQA")
target_sources(MotionArpIdleQA PRIVATE Tests/MotionArpIdleQA.cpp)
target_include_directories(MotionArpIdleQA PRIVATE Source)
target_compile_definitions(MotionArpIdleQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionArpIdleQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ArpIdleMatrix COMMAND MotionArpIdleQA)

juce_add_console_app(MotionSeqPartitionQA PRODUCT_NAME "MotionSeqPartitionQA")
target_sources(MotionSeqPartitionQA PRIVATE Tests/MotionSeqPartitionQA.cpp)
target_include_directories(MotionSeqPartitionQA PRIVATE Source)
target_compile_definitions(MotionSeqPartitionQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionSeqPartitionQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME SeqPartitionMatrix COMMAND MotionSeqPartitionQA)

add_executable(MotionChordFoundationQA Tests/MotionChordFoundationQA.cpp)
target_include_directories(MotionChordFoundationQA PRIVATE Source)
add_test(NAME ChordFoundation COMMAND MotionChordFoundationQA)

add_executable(MotionChordSustainQA Tests/MotionChordSustainQA.cpp)
target_include_directories(MotionChordSustainQA PRIVATE Source)
add_test(NAME ChordSustain COMMAND MotionChordSustainQA)

juce_add_console_app(MotionChordMidiQA PRODUCT_NAME "Motion Chord MIDI QA")
target_sources(MotionChordMidiQA PRIVATE Tests/MotionChordMidiQA.cpp)
target_include_directories(MotionChordMidiQA PRIVATE Source)
target_compile_definitions(MotionChordMidiQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionChordMidiQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ChordMidiMatrix COMMAND MotionChordMidiQA)

add_executable(MotionChordProgressionQA Tests/MotionChordProgressionQA.cpp)
target_include_directories(MotionChordProgressionQA PRIVATE Source)
add_test(NAME ChordProgressionMatrix COMMAND MotionChordProgressionQA)

add_executable(MotionChordAdvancedVoicingQA Tests/MotionChordAdvancedVoicingQA.cpp)
target_include_directories(MotionChordAdvancedVoicingQA PRIVATE Source)
add_test(NAME ChordAdvancedVoicing COMMAND MotionChordAdvancedVoicingQA)

juce_add_console_app(MotionProgressionPlayerQA PRODUCT_NAME "Motion Progression Player QA")
target_sources(MotionProgressionPlayerQA PRIVATE Tests/MotionProgressionPlayerQA.cpp)
target_include_directories(MotionProgressionPlayerQA PRIVATE Source)
target_compile_definitions(MotionProgressionPlayerQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionProgressionPlayerQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ProgressionPlayerMatrix COMMAND MotionProgressionPlayerQA)

add_subdirectory(Tests/ChordNextStrum)
add_subdirectory(Tests/ChordNextHumanize)
add_subdirectory(Tests/ChordNextVoiceLeading)
add_subdirectory(Tests/ChordNextChordAutomation)
add_subdirectory(Tests/ChordNextChordCapture)
add_subdirectory(Tests/ChordNextChordTimingConsolidation)

juce_add_console_app(MotionChordArpQA PRODUCT_NAME "Motion Chord Arp QA")
target_sources(MotionChordArpQA PRIVATE Tests/MotionChordArpQA.cpp)
target_compile_definitions(MotionChordArpQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionChordArpQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ChordArpRouting COMMAND MotionChordArpQA)
juce_add_console_app(MotionChordSeqQA PRODUCT_NAME "Motion Chord Seq QA")
target_sources(MotionChordSeqQA PRIVATE Tests/MotionChordSeqQA.cpp)
target_compile_definitions(MotionChordSeqQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionChordSeqQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ChordSeqRouting COMMAND MotionChordSeqQA)

add_executable(MotionChordPresetBankQA Tests/MotionChordPresetBankQA.cpp)
target_include_directories(MotionChordPresetBankQA PRIVATE Source)
add_test(NAME ChordPresetBank COMMAND MotionChordPresetBankQA)
add_subdirectory(Tests/ChordNextChordMidiExport)
add_subdirectory(Tests/ChordNextChordScheduler)
add_subdirectory(Tests/ChordNextLearn)

add_executable(MotionLiveHumanizeQA Tests/MotionLiveHumanizeQA.cpp)
target_include_directories(MotionLiveHumanizeQA PRIVATE Source)
add_test(NAME LiveHumanize COMMAND MotionLiveHumanizeQA)
add_executable(MotionLiveVoiceLeadingQA Tests/MotionLiveVoiceLeadingQA.cpp)
target_include_directories(MotionLiveVoiceLeadingQA PRIVATE Source)
add_test(NAME LiveVoiceLeading COMMAND MotionLiveVoiceLeadingQA)

add_subdirectory(Tests/ChordNextStrumSchedulerBridge)
add_executable(MotionStrumOverlapSafetyQA Tests/MotionStrumOverlapSafetyQA.cpp)
target_include_directories(MotionStrumOverlapSafetyQA PRIVATE Source)
add_test(NAME StrumOverlapSafety COMMAND MotionStrumOverlapSafetyQA)
add_subdirectory(Tests/ChordNextCaptureExportBridge)
juce_add_console_app(MotionCaptureNativeRoundtripQA PRODUCT_NAME "Motion CaptureNativeRoundtrip QA")
target_sources(MotionCaptureNativeRoundtripQA PRIVATE Tests/MotionCaptureNativeRoundtripQA.cpp)
target_include_directories(MotionCaptureNativeRoundtripQA PRIVATE Source)
target_compile_definitions(MotionCaptureNativeRoundtripQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionCaptureNativeRoundtripQA PRIVATE juce::juce_audio_basics juce::juce_recommended_config_flags)
add_test(NAME CaptureNativeRoundtrip COMMAND MotionCaptureNativeRoundtripQA)

juce_add_console_app(MotionStrumNativeAdapterQA PRODUCT_NAME "Motion StrumNativeAdapter QA")
target_sources(MotionStrumNativeAdapterQA PRIVATE Tests/MotionStrumNativeAdapterQA.cpp)
target_include_directories(MotionStrumNativeAdapterQA PRIVATE Source)
target_compile_definitions(MotionStrumNativeAdapterQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionStrumNativeAdapterQA PRIVATE juce::juce_audio_basics juce::juce_recommended_config_flags)
add_test(NAME StrumNativeAdapter COMMAND MotionStrumNativeAdapterQA)

juce_add_console_app(MotionCaptureNativeAdapterQA PRODUCT_NAME "Motion CaptureNativeAdapter QA")
target_sources(MotionCaptureNativeAdapterQA PRIVATE Tests/MotionCaptureNativeAdapterQA.cpp)
target_include_directories(MotionCaptureNativeAdapterQA PRIVATE Source)
target_compile_definitions(MotionCaptureNativeAdapterQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(MotionCaptureNativeAdapterQA PRIVATE juce::juce_audio_basics juce::juce_recommended_config_flags)
add_test(NAME CaptureNativeAdapter COMMAND MotionCaptureNativeAdapterQA)

add_executable(MotionStrumControlsQA Tests/MotionStrumControlsQA.cpp)
target_include_directories(MotionStrumControlsQA PRIVATE Source)
add_test(NAME StrumControls COMMAND MotionStrumControlsQA)
juce_add_console_app(MotionChordLearnNativeQA PRODUCT_NAME "Motion Chord Learn Native QA")
target_sources(MotionChordLearnNativeQA PRIVATE Tests/MotionChordLearnNativeQA.cpp)
target_compile_definitions(MotionChordLearnNativeQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionChordLearnNativeQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ChordLearnNative COMMAND MotionChordLearnNativeQA)

add_executable(MotionChordRealtimeRegressionQA Tests/MotionChordRealtimeRegressionQA.cpp)
target_include_directories(MotionChordRealtimeRegressionQA PRIVATE Source)
add_test(NAME ChordRealtimeRegression COMMAND MotionChordRealtimeRegressionQA)

add_executable(MotionHumanizeDepthQA Tests/MotionHumanizeDepthQA.cpp)
target_include_directories(MotionHumanizeDepthQA PRIVATE Source)
add_test(NAME HumanizeDepth COMMAND MotionHumanizeDepthQA)

add_executable(MotionStrumGateQA Tests/MotionStrumGateQA.cpp)
target_include_directories(MotionStrumGateQA PRIVATE Source)
add_test(NAME StrumGate COMMAND MotionStrumGateQA)

add_executable(MotionLearnRoutePersistenceQA Tests/MotionLearnRoutePersistenceQA.cpp)
target_include_directories(MotionLearnRoutePersistenceQA PRIVATE Source)
add_test(NAME LearnRoutePersistence COMMAND MotionLearnRoutePersistenceQA)

juce_add_console_app(MotionChordLearnProjectQA PRODUCT_NAME "Motion Chord Learn Project QA")
target_sources(MotionChordLearnProjectQA PRIVATE Tests/MotionChordLearnProjectQA.cpp)
target_compile_definitions(MotionChordLearnProjectQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionChordLearnProjectQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ChordLearnProject COMMAND MotionChordLearnProjectQA)

juce_add_console_app(MotionStrumTransitionQA PRODUCT_NAME "MotionStrumTransitionQA")
target_sources(MotionStrumTransitionQA PRIVATE Tests/MotionStrumTransitionQA.cpp)
target_compile_definitions(MotionStrumTransitionQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionStrumTransitionQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME StrumTransitionQA COMMAND MotionStrumTransitionQA)

juce_add_console_app(MotionCaptureLifecycleQA PRODUCT_NAME "MotionCaptureLifecycleQA")
target_sources(MotionCaptureLifecycleQA PRIVATE Tests/MotionCaptureLifecycleQA.cpp)
target_compile_definitions(MotionCaptureLifecycleQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionCaptureLifecycleQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME CaptureLifecycleQA COMMAND MotionCaptureLifecycleQA)

juce_add_console_app(MotionChordCompleteStateQA PRODUCT_NAME "MotionChordCompleteStateQA")
target_sources(MotionChordCompleteStateQA PRIVATE Tests/MotionChordCompleteStateQA.cpp)
target_compile_definitions(MotionChordCompleteStateQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionChordCompleteStateQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME ChordCompleteStateQA COMMAND MotionChordCompleteStateQA)

find_package(Threads REQUIRED)

add_executable(MotionChordLearnConcurrencyQA Tests/MotionChordLearnConcurrencyQA.cpp)
target_include_directories(MotionChordLearnConcurrencyQA PRIVATE Source)
add_test(NAME ChordLearnConcurrencyQA COMMAND MotionChordLearnConcurrencyQA)
target_link_libraries(MotionChordLearnConcurrencyQA PRIVATE Threads::Threads)

add_executable(MotionChordBenchmarkQA Tests/MotionChordBenchmarkQA.cpp)
target_include_directories(MotionChordBenchmarkQA PRIVATE Source)
add_test(NAME ChordBenchmarkQA COMMAND MotionChordBenchmarkQA)

add_executable(MotionChordEnduranceQA Tests/MotionChordEnduranceQA.cpp)
target_include_directories(MotionChordEnduranceQA PRIVATE Source)
add_test(NAME ChordEnduranceQA COMMAND MotionChordEnduranceQA)

add_executable(MotionVoiceLeadingEquivalenceQA Tests/MotionVoiceLeadingEquivalenceQA.cpp)
target_include_directories(MotionVoiceLeadingEquivalenceQA PRIVATE Source)
add_test(NAME VoiceLeadingEquivalenceQA COMMAND MotionVoiceLeadingEquivalenceQA)

juce_add_console_app(MotionHostBufferCompatibilityQA PRODUCT_NAME "MotionHostBufferCompatibilityQA")
target_sources(MotionHostBufferCompatibilityQA PRIVATE Tests/MotionHostBufferCompatibilityQA.cpp)
target_include_directories(MotionHostBufferCompatibilityQA PRIVATE Source)
target_compile_definitions(MotionHostBufferCompatibilityQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionHostBufferCompatibilityQA PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
add_test(NAME HostBufferCompatibilityQA COMMAND MotionHostBufferCompatibilityQA)

juce_add_console_app(MotionCaptureRecoveryQA PRODUCT_NAME "MotionCaptureRecoveryQA")
target_sources(MotionCaptureRecoveryQA PRIVATE Tests/MotionCaptureRecoveryQA.cpp)
target_include_directories(MotionCaptureRecoveryQA PRIVATE Source)
target_compile_definitions(MotionCaptureRecoveryQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionCaptureRecoveryQA PRIVATE juce::juce_audio_basics juce::juce_recommended_config_flags)
add_test(NAME CaptureRecoveryQA COMMAND MotionCaptureRecoveryQA)

juce_add_console_app(MotionCaptureRawMidiQA PRODUCT_NAME "MotionCaptureRawMidiQA")
target_sources(MotionCaptureRawMidiQA PRIVATE Tests/MotionCaptureRawMidiQA.cpp)
target_include_directories(MotionCaptureRawMidiQA PRIVATE Source)
target_compile_definitions(MotionCaptureRawMidiQA PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MotionCaptureRawMidiQA PRIVATE juce::juce_audio_basics juce::juce_recommended_config_flags)
add_test(NAME CaptureRawMidiQA COMMAND MotionCaptureRawMidiQA)

add_executable(MotionVoiceLeadingABQA Tests/MotionVoiceLeadingABQA.cpp)
target_include_directories(MotionVoiceLeadingABQA PRIVATE Source)
add_test(NAME VoiceLeadingABQA COMMAND MotionVoiceLeadingABQA)
