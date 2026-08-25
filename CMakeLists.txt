cmake_minimum_required(VERSION 3.22)

project(Downmix VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(JUCE_PATH "$ENV{JUCE_PATH}" CACHE PATH "Path to the JUCE source tree")

# Reuse the workspace-level JUCE checkout when this repository is kept under
# vst/src. A standalone clone falls back to the pinned upstream release below.
if (NOT JUCE_PATH)
    set(downmix_workspace_juce
        "${CMAKE_CURRENT_SOURCE_DIR}/../../JUCE-8.0.12")

    if (EXISTS "${downmix_workspace_juce}/CMakeLists.txt")
        set(JUCE_PATH "${downmix_workspace_juce}")
    endif()
endif()

if (JUCE_PATH)
    if (NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
        message(FATAL_ERROR "JUCE_PATH does not point to a JUCE source tree: ${JUCE_PATH}")
    endif()

    add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    find_package(JUCE CONFIG QUIET)

    if (NOT TARGET juce::juce_core)
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.12
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()
endif()

juce_add_plugin(Downmix
    VERSION 1.0.0
    COMPANY_NAME "RusAD"
    COMPANY_WEBSITE "https://github.com/RusAD32"
    BUNDLE_ID "org.rusad.Downmix"
    PLUGIN_MANUFACTURER_CODE RsAD
    PLUGIN_CODE DnMx
    FORMATS VST3 Standalone
    PRODUCT_NAME "Downmix"
    DESCRIPTION "Simple 5.1 to stereo downmix"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    VST3_CATEGORIES Fx)

juce_generate_juce_header(Downmix)

juce_add_binary_data(DownmixResources
    NAMESPACE BinaryData
    SOURCES
        Resources/RusADLogo.svg)

configure_file(
    Resources/moduleinfo.json.in
    "${CMAKE_CURRENT_BINARY_DIR}/Downmix-moduleinfo.json"
    @ONLY)

target_sources(Downmix PRIVATE
    Source/ChannelOrders.h
    Source/GlobalSettings.h
    Source/GlobalSettings.cpp
    Source/ParameterIds.h
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp)

target_include_directories(Downmix PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(Downmix PUBLIC
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Downmix
    PRIVATE
        DownmixResources
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_custom_command(TARGET Downmix_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:Downmix_VST3>/../Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/Downmix-moduleinfo.json"
        "$<TARGET_FILE_DIR:Downmix_VST3>/../Resources/moduleinfo.json"
    VERBATIM)

# The development bundles are ad-hoc signed locally. Distribution signing and
# notarisation are deliberately left for the release stage.
if (APPLE)
    add_custom_command(TARGET Downmix_VST3 POST_BUILD
        COMMAND /usr/bin/codesign --force --deep --sign -
            "$<TARGET_BUNDLE_DIR:Downmix_VST3>"
        VERBATIM)

    add_custom_command(TARGET Downmix_Standalone POST_BUILD
        COMMAND /usr/bin/codesign --force --deep --sign -
            "$<TARGET_BUNDLE_DIR:Downmix_Standalone>"
        VERBATIM)
endif()

option(DOWNMIX_BUILD_TESTS "Build the Downmix processor tests" ON)
set(DOWNMIX_PLUGINVAL_EXECUTABLE "" CACHE FILEPATH
    "Optional pluginval executable used by the DownmixPluginval target")
option(DOWNMIX_PLUGINVAL_SKIP_GUI_TESTS
    "Skip pluginval tests that require an interactive desktop" OFF)

if (DOWNMIX_PLUGINVAL_EXECUTABLE)
    if (NOT EXISTS "${DOWNMIX_PLUGINVAL_EXECUTABLE}")
        message(FATAL_ERROR
            "DOWNMIX_PLUGINVAL_EXECUTABLE does not exist: ${DOWNMIX_PLUGINVAL_EXECUTABLE}")
    endif()

    set(downmix_pluginval_output "${CMAKE_CURRENT_BINARY_DIR}/pluginval-results")
    get_target_property(downmix_pluginval_target
        Downmix_VST3 JUCE_PLUGIN_ARTEFACT_FILE)

    if (NOT downmix_pluginval_target)
        message(FATAL_ERROR "JUCE_PLUGIN_ARTEFACT_FILE is not set for Downmix_VST3")
    endif()

    set(downmix_pluginval_arguments
        --strictness-level 5
        --validate-in-process)

    if (DOWNMIX_PLUGINVAL_SKIP_GUI_TESTS)
        list(APPEND downmix_pluginval_arguments --skip-gui-tests)
    endif()

    add_custom_target(DownmixPluginval
        COMMAND ${CMAKE_COMMAND} -E make_directory "${downmix_pluginval_output}"
        COMMAND "${DOWNMIX_PLUGINVAL_EXECUTABLE}"
            ${downmix_pluginval_arguments}
            --output-dir "${downmix_pluginval_output}"
            "${downmix_pluginval_target}"
        DEPENDS Downmix_VST3
        USES_TERMINAL
        VERBATIM)
endif()

if (DOWNMIX_BUILD_TESTS)
    enable_testing()

    add_executable(DownmixTests)

    target_sources(DownmixTests PRIVATE
        Tests/ProcessorTests.cpp)

    target_include_directories(DownmixTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
        "${CMAKE_CURRENT_BINARY_DIR}/Downmix_artefacts/JuceLibraryCode"
        "${JUCE_MODULES_DIR}")

    target_compile_definitions(DownmixTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(DownmixTests PRIVATE
        Downmix
        DownmixResources
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_test(NAME Downmix.Processor COMMAND DownmixTests)
    set_tests_properties(Downmix.Processor PROPERTIES TIMEOUT 60)

    add_executable(DownmixBenchmark)

    target_sources(DownmixBenchmark PRIVATE
        Tests/PerformanceBenchmark.cpp)

    target_include_directories(DownmixBenchmark PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source"
        "${CMAKE_CURRENT_BINARY_DIR}/Downmix_artefacts/JuceLibraryCode"
        "${JUCE_MODULES_DIR}")

    target_compile_definitions(DownmixBenchmark PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(DownmixBenchmark PRIVATE
        Downmix
        DownmixResources
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    if (WIN32 OR UNIX)
        add_executable(DownmixVST3FactoryTests)

        target_sources(DownmixVST3FactoryTests PRIVATE
            Tests/VST3FactoryTests.cpp
            "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK/pluginterfaces/base/coreiids.cpp"
            "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK/public.sdk/source/vst/vstinitiids.cpp")

        # Keep this a plain VST3 SDK client. Loading JUCE into both the test
        # process and the plug-in creates independent JUCE global state.
        target_include_directories(DownmixVST3FactoryTests SYSTEM PRIVATE
            "${JUCE_MODULES_DIR}/juce_audio_processors_headless/format_types/VST3_SDK")
        target_compile_features(DownmixVST3FactoryTests PRIVATE cxx_std_20)
        target_link_libraries(DownmixVST3FactoryTests PRIVATE
            juce::juce_recommended_warning_flags)

        if (APPLE)
            target_link_libraries(DownmixVST3FactoryTests PRIVATE
                "-framework CoreFoundation")
        elseif (UNIX)
            target_link_libraries(DownmixVST3FactoryTests PRIVATE
                ${CMAKE_DL_LIBS})
        endif()

        add_dependencies(DownmixVST3FactoryTests Downmix_VST3)

        add_test(NAME Downmix.VST3Factory
            COMMAND DownmixVST3FactoryTests "$<TARGET_FILE:Downmix_VST3>")
        set_tests_properties(Downmix.VST3Factory PROPERTIES TIMEOUT 60)
    endif()
endif()
