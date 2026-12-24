# Consume the canonical PocketOS source list, not the Arduino main or another runtime.
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
execute_process(COMMAND sh -c "ROOT='${ROOT}'; . \"$ROOT/src/sources.sh\"; printf '%s\\n' $POCKETOS_ALL_SOURCES $POCKETOS_APP_SOURCES" OUTPUT_VARIABLE sources RESULT_VARIABLE status OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "PocketOS source manifest missing")
endif()
string(REPLACE "\n" ";" sources "${sources}")
idf_component_register(SRCS ${sources} "${CMAKE_CURRENT_LIST_DIR}/platform.cpp" INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/.." "${ROOT}/src"
    REQUIRES esp_driver_i2c esp_driver_uart esp_lcd esp_timer esp_system esp_wifi esp_event esp_netif nvs_flash esp_http_client fatfs esp_psram esp_mm esp_driver_usb_serial_jtag sdmmc esp_driver_ppa esp_driver_gpio esp_driver_spi mbedtls bt)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
# The existing compact Core source uses single-line conditional statements.
# Equivalent to the GCC compatibility host gate; keep all other IDF diagnostics.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-misleading-indentation)
# ESP-IDF compiles at -Og unless the project configuration says otherwise.
# Build the shared PocketOS sources for speed; platform.cpp keeps the IDF level.
set_source_files_properties(${sources} PROPERTIES COMPILE_OPTIONS "-O2;-ffp-contract=off")
# The graphics hot paths go one step further.
# The RGB565 packed span writer uses aligned 32-bit stores into 16-bit surfaces.
set_source_files_properties(
    "${ROOT}/src/core/graphics.cpp"
    "${ROOT}/src/apps/launcher/launcher.cpp"
    "${ROOT}/src/silk/silk.cpp"
    PROPERTIES COMPILE_OPTIONS "-O3;-fno-strict-aliasing")
