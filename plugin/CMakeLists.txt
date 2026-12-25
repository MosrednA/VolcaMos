# Windows has VST3 only; macOS adds Audio Unit for Logic and GarageBand.
if (APPLE)
    set(volcamos_formats VST3 AU)
else()
    set(volcamos_formats VST3)
endif()

# Manufacturer code, plugin code and bundle id are permanent once a build has
# been used in a DAW project.
juce_add_plugin(VolcaMos
    COMPANY_NAME                MosrednA
    BUNDLE_ID                   com.mosredna.volcamos
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    MsrA
    PLUGIN_CODE                 Vmos
    FORMATS                     ${volcamos_formats}
    AU_MAIN_TYPE                kAudioUnitType_MusicEffect
    PRODUCT_NAME                "VolcaMos"
    VST3_CATEGORIES             Fx Tools
)

# Dela Gothic One (cut down to Latin) and Barlow, both under the SIL Open Font License (fonts/OFL-*.txt).
juce_add_binary_data(VolcaMos_fonts
    HEADER_NAME Fonts.h
    NAMESPACE   fonts
    SOURCES     fonts/DelaGothicOne-Latin.ttf fonts/Barlow-Medium.ttf fonts/Barlow-SemiBold.ttf
)

target_sources(VolcaMos PRIVATE
    Library.cpp
    Processor.cpp
    ui/Browser.cpp
    ui/Controls.cpp
    ui/Editor.cpp
    ui/Panel.cpp
    ui/Print.cpp
    ui/Theme.cpp
)
target_link_libraries(VolcaMos
    PRIVATE
        VolcaMos_fonts
        volcamos_core
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
target_compile_definitions(VolcaMos
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)
if (MSVC)
    target_compile_options(VolcaMos PRIVATE /MP)
endif()

# Tools and tests that run the plugin's own code without a host.
function(volcamos_use_plugin target)
    target_link_libraries(${target} PRIVATE VolcaMos volcamos_core)
    target_include_directories(${target} PRIVATE $<TARGET_PROPERTY:VolcaMos,INCLUDE_DIRECTORIES>)
    target_compile_definitions(${target} PRIVATE $<TARGET_PROPERTY:VolcaMos,COMPILE_DEFINITIONS>)
endfunction()

add_executable(VolcaMos_snapshot tools/snapshot.cpp)
volcamos_use_plugin(VolcaMos_snapshot)

if (BUILD_TESTING)
    add_executable(volcamos_plugin_tests tests/plugin_tests.cpp)
    volcamos_use_plugin(volcamos_plugin_tests)
    target_link_libraries(volcamos_plugin_tests PRIVATE Catch2::Catch2)
    target_compile_options(volcamos_plugin_tests PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    add_test(NAME volcamos_plugin_tests COMMAND volcamos_plugin_tests)

    # Loads the built VST3 the way a DAW does and reads the MIDI that comes out.
    juce_add_console_app(volcamos_host_test)
    target_sources(volcamos_host_test PRIVATE tests/host_test.cpp)
    target_link_libraries(volcamos_host_test PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
    target_compile_definitions(volcamos_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    add_test(NAME volcamos_host_test COMMAND volcamos_host_test "$<TARGET_FILE:VolcaMos_VST3>")
    if (PLUGINVAL_EXECUTABLE)
        add_test(NAME VolcaMos_pluginval COMMAND "${PLUGINVAL_EXECUTABLE}" --validate-in-process --strictness-level 8 "$<TARGET_FILE:VolcaMos_VST3>")
    endif()
endif()
