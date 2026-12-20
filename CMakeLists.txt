# PlatformIO root project. The direct ESP-IDF project under src/platform/
# tab5_native remains independent and uses the same component and profiles.
cmake_minimum_required(VERSION 3.16)
set(TAB5_DIR "${CMAKE_CURRENT_LIST_DIR}/src/platform/tab5_native")
if(NOT POCKETOS_TAB5_PROFILE MATCHES "^(default|minimal|camera-ppa|usb-ble|rs485-ppa|usb-ppa)$")
    message(FATAL_ERROR "Select a Tab5 PlatformIO environment (missing or invalid POCKETOS_TAB5_PROFILE)")
endif()
set(IDF_TARGET esp32p4 CACHE STRING "Native Tab5 target")
set(EXTRA_COMPONENT_DIRS "${TAB5_DIR}/main")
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
