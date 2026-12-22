# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Anthony Charretier
cmake_minimum_required(VERSION 3.22)
project(GRMGuitar VERSION 0.8.2 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GRMG_BUILD_PLUGIN "Build the JUCE plugin (downloads JUCE)" ON)
option(GRMG_BUILD_TESTS "Build the tests and the offline renderer" OFF)
option(GRMG_PORTABLE_CPU "Disable x86-64-v3 / AVX2 requirements for older CPUs" OFF)
# Link-time optimisation makes every link generate the code of the whole plugin and JUCE again: worth it for a
# release, too slow for a development build that links a dozen tests against the plugin.
if(GRMG_BUILD_TESTS)
    set(GRMG_LTO_DEFAULT OFF)
else()
    set(GRMG_LTO_DEFAULT ON)
endif()
option(GRMG_LTO "Link-time optimisation of the plugin (release builds)" ${GRMG_LTO_DEFAULT})

include(FetchContent)
FetchContent_Declare(cppgrm
    GIT_REPOSITORY https://github.com/innermost47/cppgrm.git
    GIT_TAG        main
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(cppgrm)

add_library(grm_core ALIAS cppgrm)


if(GRMG_BUILD_TESTS)
    enable_testing()
    add_executable(test_core tests/test_core.cpp)
    target_link_libraries(test_core PRIVATE grm_core)
    add_test(NAME grm_core_matches_python COMMAND test_core)
    add_executable(test_physics tests/test_physics.cpp)
    target_link_libraries(test_physics PRIVATE grm_core)
    add_test(NAME guitar_physics_matches_python COMMAND test_physics)
    add_executable(test_play tests/test_play.cpp)
    target_link_libraries(test_play PRIVATE grm_core)
    add_test(NAME guitar_playing COMMAND test_play)
    add_executable(test_amp tests/test_amp.cpp)
    target_link_libraries(test_amp PRIVATE grm_core)
    add_test(NAME guitar_amplifier COMMAND test_amp)
    add_executable(render_offline tests/render_offline.cpp)
    target_link_libraries(render_offline PRIVATE grm_core)
    add_executable(test_pickup tests/test_pickup.cpp)
    target_link_libraries(test_pickup PRIVATE grm_core)
    add_test(NAME guitar_magnetic_pickup COMMAND test_pickup)
    add_executable(test_fretted_intonation tests/test_fretted_intonation.cpp)
    target_link_libraries(test_fretted_intonation PRIVATE grm_core)
    add_test(NAME guitar_fretted_intonation COMMAND test_fretted_intonation)
    add_executable(test_guitar_circuit tests/test_guitar_circuit.cpp)
    target_link_libraries(test_guitar_circuit PRIVATE grm_core)
    add_test(NAME guitar_circuit COMMAND test_guitar_circuit)
    add_executable(test_strings tests/test_strings.cpp)
    target_link_libraries(test_strings PRIVATE grm_core)
    add_test(NAME guitar_string_sets COMMAND test_strings)
    add_executable(test_live_playing tests/test_live_playing.cpp)
    target_link_libraries(test_live_playing PRIVATE grm_core)
    add_test(NAME guitar_live_playing COMMAND test_live_playing)
    add_executable(test_hand_contact tests/test_hand_contact.cpp)
    target_link_libraries(test_hand_contact PRIVATE grm_core)
    add_test(NAME guitar_hand_contact COMMAND test_hand_contact)
    add_executable(test_feel_lanes tests/test_feel_lanes.cpp)
    target_link_libraries(test_feel_lanes PRIVATE grm_core)
    add_test(NAME guitar_feel_lanes COMMAND test_feel_lanes)
    add_executable(test_articulations tests/test_articulations.cpp)
    target_link_libraries(test_articulations PRIVATE grm_core)
    add_test(NAME guitar_articulations COMMAND test_articulations)
    add_executable(test_performance_stability tests/test_performance_stability.cpp)
    target_link_libraries(test_performance_stability PRIVATE grm_core)
    add_test(NAME guitar_performance_stability COMMAND test_performance_stability)
    add_executable(test_harmonics tests/test_harmonics.cpp)
    target_link_libraries(test_harmonics PRIVATE grm_core)
    add_test(NAME guitar_harmonics COMMAND test_harmonics)
    add_executable(test_tabs tests/test_tabs.cpp)
    target_link_libraries(test_tabs PRIVATE grm_core)
    add_test(NAME tab_import_export COMMAND test_tabs)
    add_executable(test_gp_read tests/test_gp_read.cpp)
    target_link_libraries(test_gp_read PRIVATE grm_core)
    target_compile_definitions(test_gp_read PRIVATE GRMG_TAB_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/tabs")
    add_test(NAME gp_read COMMAND test_gp_read)
    add_executable(test_live_expression tests/test_live_expression.cpp)
    target_link_libraries(test_live_expression PRIVATE grm_core)
    add_test(NAME guitar_live_expression COMMAND test_live_expression)
    add_executable(test_punch tests/test_punch.cpp)
    target_link_libraries(test_punch PRIVATE grm_core)
    add_test(NAME output_punch COMMAND test_punch)
    add_executable(timbre_probe tests/timbre_probe.cpp)
    target_link_libraries(timbre_probe PRIVATE grm_core)
    add_test(NAME timbre_probe_runs COMMAND timbre_probe ${CMAKE_BINARY_DIR}/timbre_probe_out)
endif()

if(GRMG_BUILD_PLUGIN)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)

    FetchContent_Declare(
        clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG main
    )
    FetchContent_MakeAvailable(clap-juce-extensions)

    set(PROJECT_VENDOR "InnerMost47")
    set(GRMG_FORMATS VST3 Standalone)

    if(APPLE)
        list(APPEND GRMG_FORMATS AU)
    elseif(UNIX AND NOT APPLE)
        list(APPEND GRMG_FORMATS LV2)
    endif()

    juce_add_plugin(GRMGuitar
        COMPANY_NAME ${PROJECT_VENDOR}
        BUNDLE_ID "com.innermost47.grm-guitar"
        PLUGIN_MANUFACTURER_CODE Grmc
        PLUGIN_CODE Grmg
        FORMATS ${GRMG_FORMATS}
        LV2URI "https://github.com/innermost47/grm-guitar-vst"
        LV2_SHARED_LIBRARY_NAME "grm_guitar"
        PRODUCT_NAME "GRM Guitar"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)

    clap_juce_extensions_plugin(TARGET GRMGuitar
        CLAP_ID "com.innermost47.grm-guitar"
        CLAP_FEATURES "instrument" "synthesizer"
    )

    juce_add_binary_data(GRMGuitarBinaryData
        SOURCES
            assets/fonts/michroma.ttf
            assets/fonts/noto-bold.ttf
            assets/fonts/noto-italic.ttf
            assets/fonts/noto-regular.ttf
            assets/images/grm-equations.svg
            assets/presets/acoustic-dadgad-church.grmpreset
            assets/presets/acoustic-dreadnought-studio.grmpreset
            assets/presets/acoustic-fingerstyle-cedar.grmpreset
            assets/presets/acoustic-hard-strum.grmpreset
            assets/presets/acoustic-old-parlour.grmpreset
            assets/presets/acoustic-piezo-stage.grmpreset
            assets/presets/electric-british-crunch.grmpreset
            assets/presets/electric-clean-single-coil.grmpreset
            assets/presets/electric-djent.grmpreset
            assets/presets/electric-djent-gsharp.grmpreset
            assets/presets/electric-lead-neck.grmpreset
            assets/presets/electric-metal-drop-d.grmpreset
            assets/presets/electric-overdrive-blues.grmpreset
            assets/presets/electric-punk.grmpreset
            assets/icons/arpeggio.svg
            assets/icons/arrow-clockwise.svg
            assets/icons/arrow-counter-clockwise.svg
            assets/icons/arrows-clockwise.svg
            assets/icons/bend.svg
            assets/icons/caret-down.svg
            assets/icons/caret-left.svg
            assets/icons/caret-right.svg
            assets/icons/caret-up.svg
            assets/icons/clipboard.svg
            assets/icons/copy-simple.svg
            assets/icons/copy.svg
            assets/icons/crosshair.svg
            assets/icons/eraser.svg
            assets/icons/export.svg
            assets/icons/file-plus.svg
            assets/icons/floppy-disk.svg
            assets/icons/ghost.svg
            assets/icons/harmonic.svg
            assets/icons/headphones.svg
            assets/icons/legato.svg
            assets/icons/tap.svg
            assets/icons/minus.svg
            assets/icons/music-notes.svg
            assets/icons/pick.svg
            assets/icons/pinch-harmonic.svg
            assets/icons/play.svg
            assets/icons/preview-strings.svg
            assets/icons/preview-attack.svg
            assets/icons/preview-body.svg
            assets/icons/preview-sensor.svg
            assets/icons/preview-amp.svg
            assets/icons/preview-room.svg
            assets/icons/preview-player.svg
            assets/icons/preview-playback.svg
            assets/icons/preview-speaker.svg
            assets/icons/plus.svg
            assets/icons/slide.svg
            assets/icons/speaker-slash.svg
            assets/icons/stop.svg
            assets/icons/strum.svg
            assets/icons/tablature.svg
            assets/icons/steps-clone.svg
            assets/icons/steps-vary.svg
            assets/icons/steps-gesture.svg
            assets/icons/loop.svg
            assets/icons/corners-out.svg
            assets/icons/trash.svg
            assets/icons/vibrato.svg
    )

    target_sources(GRMGuitar PRIVATE
        plugin/PluginProcessor.cpp
        plugin/GuitarTrack.cpp
        plugin/history/EditHistory.cpp
        plugin/history/PatternEdit.cpp
        plugin/history/ParameterEdit.cpp
        plugin/history/ParameterRecorder.cpp
        plugin/history/PresetNameEdit.cpp
        plugin/history/StructureEdit.cpp
        plugin/history/StructureStep.cpp
        plugin/PluginEditor.cpp
        plugin/solver/SolverThread.cpp
        plugin/style/CustomLookAndFeel.cpp
        plugin/style/IconLibrary.cpp
        plugin/style/Assets.cpp
        plugin/widgets/IconButton.cpp
        plugin/widgets/EquationsPanel.cpp
        plugin/widgets/Modal.cpp
        plugin/services/UpdateChecker.cpp
        plugin/services/GuitarTuning.cpp
        plugin/services/PresetLibrary.cpp
        plugin/services/TablatureFile.cpp
        plugin/widgets/PresetBar.cpp
        plugin/widgets/TensionView.cpp
        plugin/widgets/VuMeter.cpp
        plugin/widgets/SideTabs.cpp
        plugin/widgets/StepLane.cpp
        plugin/widgets/GesturePanel.cpp
        plugin/widgets/StepSelection.cpp
        plugin/widgets/TimeGrid.cpp
        plugin/widgets/ToolPalette.cpp
        plugin/views/MixerView.cpp
        plugin/views/MasterStrip.cpp
        plugin/views/TransportBar.cpp
        plugin/views/NeckView.cpp
        plugin/views/NetworksView.cpp
        plugin/views/ParamPanel.cpp
        plugin/views/RollView.cpp
        plugin/views/ArticulationMarks.cpp
        )

    target_include_directories(GRMGuitar PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin/history
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin/solver
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin/views
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin/style
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin/widgets
        ${CMAKE_CURRENT_SOURCE_DIR}/plugin/services)

    target_compile_definitions(GRMGuitar PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_compile_options(GRMGuitar PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang>:
            $<$<CONFIG:Release>:
                -O3
                -ffast-math
                -fno-finite-math-only
                -fno-math-errno
                -fno-trapping-math
            >
        >
        $<$<CXX_COMPILER_ID:MSVC>:
            $<$<CONFIG:Release>:
                /O2
                /fp:fast
            >
        >)

    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
        if(NOT GRMG_PORTABLE_CPU)
            target_compile_options(GRMGuitar PRIVATE
                $<$<CXX_COMPILER_ID:GNU,Clang>:
                    -march=x86-64-v3
                >
                $<$<CXX_COMPILER_ID:MSVC>:
                    /arch:AVX2
                >)
        endif()
    endif()

    target_link_libraries(GRMGuitar
        PRIVATE
            grm_core
            GRMGuitarBinaryData
            juce::juce_audio_utils
            juce::juce_dsp
            juce::juce_audio_formats
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    if(GRMG_LTO)
        target_link_libraries(GRMGuitar PUBLIC juce::juce_recommended_lto_flags)
    endif()

    if(GRMG_BUILD_TESTS)
        # a test built against the plugin's code (editor, processor, look and feel, binary data)
        function(grmg_add_plugin_test name)
            add_executable(${name} tests/${name}.cpp)
            target_link_libraries(${name} PRIVATE GRMGuitar GRMGuitarBinaryData grm_core
                juce::juce_audio_formats juce::juce_recommended_config_flags)
            target_compile_definitions(${name} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        endfunction()

        grmg_add_plugin_test(plugin_host_test)
        grmg_add_plugin_test(plugin_cpu_test)
        grmg_add_plugin_test(editor_snapshot)
        target_compile_definitions(editor_snapshot PRIVATE GRMG_TAB_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/tabs")
        grmg_add_plugin_test(app_screenshot)
        grmg_add_plugin_test(test_standalone_window)
        add_test(NAME standalone_window COMMAND test_standalone_window)
        grmg_add_plugin_test(test_icons)
        add_test(NAME interface_icons COMMAND test_icons)
        grmg_add_plugin_test(test_modal)
        add_test(NAME interface_dialogs COMMAND test_modal)
        grmg_add_plugin_test(test_presets)
        add_test(NAME interface_presets COMMAND test_presets)
        grmg_add_plugin_test(test_tuning)
        add_test(NAME guitar_free_tuning COMMAND test_tuning)
        grmg_add_plugin_test(test_host_resume)
        add_test(NAME host_play_stop_play COMMAND test_host_resume)
        grmg_add_plugin_test(test_feel_editing)
        add_test(NAME interface_feel_editing COMMAND test_feel_editing)
        grmg_add_plugin_test(test_roll_tools)
        add_test(NAME interface_roll_tools COMMAND test_roll_tools)
        grmg_add_plugin_test(test_note_overlap)
        add_test(NAME interface_note_overlap COMMAND test_note_overlap)
        grmg_add_plugin_test(test_global_undo)
        add_test(NAME interface_global_undo COMMAND test_global_undo)
        grmg_add_plugin_test(test_parameter_undo)
        add_test(NAME interface_parameter_undo COMMAND test_parameter_undo)
        grmg_add_plugin_test(test_structure_undo)
        add_test(NAME interface_structure_undo COMMAND test_structure_undo)
        grmg_add_plugin_test(test_guitars)
        add_test(NAME guitar_tracks COMMAND test_guitars)
        grmg_add_plugin_test(test_tab_open)
        target_compile_definitions(test_tab_open PRIVATE GRMG_TAB_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/tabs")
        add_test(NAME tab_open COMMAND test_tab_open)
    endif()
endif()