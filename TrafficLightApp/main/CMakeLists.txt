set(WIFI_ENV_FILE "${CMAKE_CURRENT_LIST_DIR}/../.env")
if(NOT EXISTS "${WIFI_ENV_FILE}")
    message(FATAL_ERROR "Missing ${WIFI_ENV_FILE}; add WIFI_SSID and WIFI_PASS.")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${WIFI_ENV_FILE}")

file(STRINGS "${WIFI_ENV_FILE}" WIFI_ENV_LINES ENCODING UTF-8)
foreach(line IN LISTS WIFI_ENV_LINES)
    if("${line}" STREQUAL "" OR "${line}" MATCHES "^#")
        continue()
    elseif("${line}" MATCHES "^WIFI_SSID=(.*)$")
        set(WIFI_SSID "${CMAKE_MATCH_1}")
    elseif("${line}" MATCHES "^WIFI_PASS=(.*)$")
        set(WIFI_PASS "${CMAKE_MATCH_1}")
    else()
        message(FATAL_ERROR "Unsupported line in .env: ${line}")
    endif()
endforeach()

if(NOT DEFINED WIFI_SSID OR "${WIFI_SSID}" STREQUAL "")
    message(FATAL_ERROR "Set a non-empty WIFI_SSID in .env.")
endif()
if(NOT DEFINED WIFI_PASS)
    message(FATAL_ERROR "Add WIFI_PASS=... to .env (it may be empty for an open network).")
endif()

function(escape_c_string input output)
    string(REPLACE "\\" "\\\\" escaped "${input}")
    string(REPLACE "\"" "\\\"" escaped "${escaped}")
    string(REPLACE "\r" "\\r" escaped "${escaped}")
    string(REPLACE "\n" "\\n" escaped "${escaped}")
    set(${output} "${escaped}" PARENT_SCOPE)
endfunction()

escape_c_string("${WIFI_SSID}" WIFI_SSID_C)
escape_c_string("${WIFI_PASS}" WIFI_PASS_C)
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/wifi_config.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/wifi_config.h"
    @ONLY
)

idf_component_register(
    SRCS "TrafficLightApp.c" "wifi.c"
    INCLUDE_DIRS "." "${CMAKE_CURRENT_BINARY_DIR}"
    REQUIRES esp_driver_gpio esp_event esp_netif esp_wifi mqtt nvs_flash
)
