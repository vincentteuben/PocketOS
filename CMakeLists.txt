# PlatformIO root project. The direct ESP-IDF project under src/platform/
# tab5_native remains independent and uses the same component and profiles.
cmake_minimum_required(VERSION 3.16)
set(TAB5_DIR "${CMAKE_CURRENT_LIST_DIR}/src/platform/tab5_native")
if(NOT POCKETOS_TAB5_PROFILE MATCHES "^(default|minimal|camera-ppa|camera-ppa-offline|usb-ble|rs485-ppa|usb-ppa)$")
    message(FATAL_ERROR "Select a Tab5 PlatformIO environment (missing or invalid POCKETOS_TAB5_PROFILE)")
endif()
set(IDF_TARGET esp32p4 CACHE STRING "Native Tab5 target")
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/src")
# The native sdkconfig uses partitions.csv relative to its own project.
# Only this path differs when the project root is the repository root.
set(SDKCONFIG_DEFAULTS "${TAB5_DIR}/sdkconfig.defaults;${TAB5_DIR}/profiles/${POCKETOS_TAB5_PROFILE}.defaults;${CMAKE_CURRENT_LIST_DIR}/sdkconfig.pio.defaults")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(pocketos_tab5_native)
# pioarduino 55.03.37 get_app_flags() sorts individual CMake flag tokens.
# Preserve ESP-Hosted's forced config include as one GCC option: otherwise
# the header is sorted away from -include and treated as a second input.
# This changes flag spelling only, not the SDK/driver or the direct-IDF build.
if(NOT TARGET eh_host_config)
    message(FATAL_ERROR "Pinned ESP-Hosted config target not found")
endif()
get_target_property(host_options eh_host_config INTERFACE_COMPILE_OPTIONS)
string(REPLACE "SHELL:-include eh_host_port_master_config.h"
               "-includeeh_host_port_master_config.h"
               pio_host_options "${host_options}")
if(pio_host_options STREQUAL host_options)
    message(FATAL_ERROR "Pinned ESP-Hosted forced include option not found")
endif()
set_property(TARGET eh_host_config PROPERTY INTERFACE_COMPILE_OPTIONS "${pio_host_options}")
if(NOT (IDF_VERSION_MAJOR EQUAL 5 AND IDF_VERSION_MINOR EQUAL 5 AND IDF_VERSION_PATCH EQUAL 2))
    message(FATAL_ERROR "PocketOS Tab5 requires ESP-IDF 5.5.2")
endif()
# Validate resolved Kconfig (not just INI defaults) before compilation.
execute_process(COMMAND "${PYTHON}" "${TAB5_DIR}/check-profile.py"
                "${POCKETOS_TAB5_PROFILE}" "${SDKCONFIG}"
                RESULT_VARIABLE profile_result)
if(NOT profile_result EQUAL 0)
    message(FATAL_ERROR "Resolved PlatformIO profile mismatch; clean generated sdkconfig and rebuild")
endif()
if(NOT CONFIG_PARTITION_TABLE_CUSTOM OR NOT CONFIG_PARTITION_TABLE_CUSTOM_FILENAME STREQUAL "src/platform/tab5_native/partitions.csv")
    message(FATAL_ERROR "PlatformIO must use the native 16MB factory partition table")
endif()

# PlatformIO consumes CMake's codemodel but does not execute ESP-IPA's Ninja
# custom command. Run the exact upstream generator during configuration.
# Use the actual registered sensor JSON list, never a placeholder or empty
# tuning table on a camera-enabled build.
idf_component_get_property(ipa_dir espressif__esp_ipa COMPONENT_DIR)
idf_component_get_property(ipa_lib espressif__esp_ipa COMPONENT_LIB)
get_target_property(ipa_build_dir "${ipa_lib}" BINARY_DIR)
idf_build_get_property(ipa_config_files ESP_IPA_JSON_CONFIG_FILE_PATH)
idf_build_get_property(ipa_python PYTHON)
set(ipa_config_args)
set(ipa_config_absolute)
foreach(config_file IN LISTS ipa_config_files)
    get_filename_component(config_absolute "${config_file}" ABSOLUTE
                           BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
    if(NOT EXISTS "${config_absolute}")
        message(FATAL_ERROR "Missing camera IPA configuration: ${config_absolute}")
    endif()
    list(APPEND ipa_config_absolute "${config_absolute}")
endforeach()
if(ipa_config_absolute)
    list(JOIN ipa_config_absolute " " ipa_config_inputs)
    list(APPEND ipa_config_args -i "${ipa_config_inputs}")
endif()
if(CONFIG_POCKETOS_TAB5_CAMERA AND NOT ipa_config_absolute)
    message(FATAL_ERROR "Camera profile has no registered IPA sensor configuration")
endif()
set(ipa_config_output "${ipa_build_dir}/esp_video_ipa_config.c")
file(MAKE_DIRECTORY "${ipa_build_dir}")
execute_process(COMMAND "${ipa_python}" -B "${ipa_dir}/tools/config/esp_ipa_config.py"
                        ${ipa_config_args} -o "${ipa_config_output}"
                        -v "${CONFIG_ESP_IPA_CONFIG_PARAM_VERSION}"
                RESULT_VARIABLE ipa_result)
if(NOT ipa_result EQUAL 0 OR NOT EXISTS "${ipa_config_output}")
    message(FATAL_ERROR "Camera IPA configuration generation failed")
endif()
