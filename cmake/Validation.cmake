# Keep the Steinberg host separate from the SDK headers bundled with JUCE.
set(DOWNMIX_VST3_VALIDATOR "" CACHE FILEPATH "Prebuilt Steinberg VST3 SDK validator")
option(DOWNMIX_BUILD_VALIDATOR "Build the pinned Steinberg validator for native tests" OFF)
set(DOWNMIX_PLUGINVAL_EXECUTABLE "" CACHE FILEPATH "Tracktion pluginval executable")
option(DOWNMIX_PLUGINVAL_SKIP_GUI_TESTS "Local headless diagnostic only" OFF)

# Both CTest and the standalone targets must scan the actual packaged bundle.
function(add_bundle_check name executable)
    set(bundle "$<TARGET_GENEX_EVAL:Downmix_VST3,$<TARGET_PROPERTY:Downmix_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
    add_custom_target(Downmix${name}
        COMMAND "${executable}" ${ARGN} "${bundle}"
        DEPENDS Downmix_VST3
        USES_TERMINAL VERBATIM)
    if (DOWNMIX_BUILD_TESTS)
        add_test(NAME Downmix.${name} COMMAND "${executable}" ${ARGN} "${bundle}")
        set_tests_properties(Downmix.${name} PROPERTIES
            LABELS "VST3;external" RUN_SERIAL TRUE TIMEOUT 600)
    endif()
endfunction()

if (DOWNMIX_BUILD_VALIDATOR)
    if (DOWNMIX_VST3_VALIDATOR OR CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Build the validator natively or supply DOWNMIX_VST3_VALIDATOR, not both")
    endif()
    include(ExternalProject)
    set(sdk_build "${CMAKE_CURRENT_BINARY_DIR}/sdk-build")
    set(validator "${sdk_build}/bin/Release/validator${CMAKE_EXECUTABLE_SUFFIX}")
    if (WIN32 AND NOT CMAKE_CONFIGURATION_TYPES)
        set(validator "${sdk_build}/bin/validator.exe")
    endif()
    ExternalProject_Add(SteinbergValidator
        PREFIX "${CMAKE_CURRENT_BINARY_DIR}/sdk"
        GIT_REPOSITORY https://github.com/steinbergmedia/vst3sdk.git
        GIT_TAG 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96 # 3.8.1 build 84
        GIT_SUBMODULES base cmake pluginterfaces public.sdk
        GIT_SUBMODULES_RECURSE FALSE
        UPDATE_DISCONNECTED TRUE
        BINARY_DIR "${sdk_build}"
        CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release -DSMTG_ENABLE_VSTGUI_SUPPORT=OFF
                   -DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=OFF -DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF
        BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --target validator --parallel 4
        BUILD_BYPRODUCTS "${validator}"
        INSTALL_COMMAND "")
    add_dependencies(Downmix_VST3 SteinbergValidator)
    add_bundle_check(Steinberg "${validator}" -e)
elseif (DOWNMIX_VST3_VALIDATOR)
    if (NOT EXISTS "${DOWNMIX_VST3_VALIDATOR}" OR IS_DIRECTORY "${DOWNMIX_VST3_VALIDATOR}")
        message(FATAL_ERROR "Invalid DOWNMIX_VST3_VALIDATOR: ${DOWNMIX_VST3_VALIDATOR}")
    endif()
    add_bundle_check(Steinberg "${DOWNMIX_VST3_VALIDATOR}" -e)
endif()

if (DOWNMIX_PLUGINVAL_EXECUTABLE)
    if (NOT EXISTS "${DOWNMIX_PLUGINVAL_EXECUTABLE}" OR IS_DIRECTORY "${DOWNMIX_PLUGINVAL_EXECUTABLE}")
        message(FATAL_ERROR "Invalid DOWNMIX_PLUGINVAL_EXECUTABLE: ${DOWNMIX_PLUGINVAL_EXECUTABLE}")
    endif()
    set(pluginval_args --strictness-level 10 --timeout-ms 120000 --random-seed 1234)
    if (DOWNMIX_PLUGINVAL_SKIP_GUI_TESTS)
        list(APPEND pluginval_args --skip-gui-tests)
    endif()
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pluginval-results")
    add_bundle_check(Pluginval "${DOWNMIX_PLUGINVAL_EXECUTABLE}" ${pluginval_args}
        --output-dir "${CMAKE_CURRENT_BINARY_DIR}/pluginval-results" --validate)
endif()
