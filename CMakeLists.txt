cmake_minimum_required(VERSION 3.22)
project(StarPitch VERSION 0.2.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_Declare(rubberband GIT_REPOSITORY https://github.com/breakfastquay/rubberband.git GIT_TAG v4.0.0 GIT_SHALLOW TRUE SOURCE_SUBDIR none)
FetchContent_MakeAvailable(JUCE rubberband)

juce_add_plugin(StarPitch
    COMPANY_NAME "StarSoftwares"
    PLUGIN_MANUFACTURER_CODE Strs
    PLUGIN_CODE Stpc
    FORMATS VST3 AU
    PRODUCT_NAME "StarPitch"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_WEB_BROWSER TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)

juce_add_binary_data(StarPitchUI SOURCES ui/index.html)

set(RB_SINGLE ${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp)
set_source_files_properties(${RB_SINGLE} PROPERTIES COMPILE_FLAGS "-w")

target_sources(StarPitch PRIVATE Source/PluginProcessor.cpp ${RB_SINGLE})
target_include_directories(StarPitch PRIVATE ${rubberband_SOURCE_DIR})
target_compile_definitions(StarPitch PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(StarPitch PRIVATE
    StarPitchUI
    juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra
    "-framework Accelerate"
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
