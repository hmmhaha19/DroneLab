cmake_minimum_required(VERSION 3.22)

project(DroneLab VERSION 0.1.0)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# Same source code, two plugin builds: synth (instrument) and FX (effect)
function(drone_target NAME SYNTH CODE)
    juce_add_plugin(${NAME}
        COMPANY_NAME "Local"
        IS_SYNTH ${SYNTH}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        PLUGIN_MANUFACTURER_CODE Locl
        PLUGIN_CODE ${CODE}
        FORMATS VST3 Standalone
        PRODUCT_NAME "${NAME}"
        COPY_PLUGIN_AFTER_BUILD TRUE)

    target_sources(${NAME} PRIVATE
        Source/Algorithm.h
        Source/Algorithms.h
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
        Source/Handschrift.h
        Source/Dsp.h
        Source/WaveBank.h)

    target_compile_features(${NAME} PRIVATE cxx_std_17)

    target_compile_definitions(${NAME} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(${NAME}
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

drone_target(DroneLab   TRUE  Drln)
drone_target(DroneLabFX FALSE Drlf)
target_compile_definitions(DroneLabFX PUBLIC DRONELAB_FX=1)
