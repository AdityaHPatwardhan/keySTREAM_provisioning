# KTA Provisioning Component CMakeLists.txt
# References source files from kta_lib/kta_provisioning without copying them

# Get the path to kta_lib relative to the component directory
# Component is at: keySTREAM_provisioning/PreConfigured-Examples/TrustMANAGER/Espressif-ESP32/components/kta_provisioning
# kta_lib is at: keySTREAM_provisioning/kta_lib/kta_provisioning
# So from component, go up 5 levels to keySTREAM_provisioning, then into kta_lib
# Path: kta_provisioning -> components -> Espressif-ESP32 -> TrustMANAGER -> PreConfigured-Examples -> keySTREAM_provisioning
get_filename_component(COMPONENT_DIR "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
# Step-by-step path resolution
get_filename_component(LEVEL1 "${COMPONENT_DIR}/.." ABSOLUTE)           # components
get_filename_component(LEVEL2 "${LEVEL1}/.." ABSOLUTE)                  # Espressif-ESP32
get_filename_component(LEVEL3 "${LEVEL2}/.." ABSOLUTE)                  # TrustMANAGER
get_filename_component(LEVEL4 "${LEVEL3}/.." ABSOLUTE)                  # PreConfigured-Examples
get_filename_component(KTA_LIB_BASE "${LEVEL4}/.." ABSOLUTE)            # keySTREAM_provisioning
get_filename_component(KTA_LIB_DIR "${KTA_LIB_BASE}/kta_lib/kta_provisioning" ABSOLUTE)

# Verify kta_lib exists
if(NOT EXISTS "${KTA_LIB_DIR}")
    message(FATAL_ERROR "kta_lib directory not found at ${KTA_LIB_DIR}")
    message(FATAL_ERROR "Component dir: ${COMPONENT_DIR}")
    message(FATAL_ERROR "Level 1 (components): ${LEVEL1}")
    message(FATAL_ERROR "Level 2 (Espressif-ESP32): ${LEVEL2}")
    message(FATAL_ERROR "Level 3 (TrustMANAGER): ${LEVEL3}")
    message(FATAL_ERROR "Level 4 (PreConfigured-Examples): ${LEVEL4}")
    message(FATAL_ERROR "KTA lib base: ${KTA_LIB_BASE}")
    message(FATAL_ERROR "Expected: ${KTA_LIB_BASE}/kta_lib/kta_provisioning")
    message(FATAL_ERROR "Please ensure kta_lib/kta_provisioning exists in the keySTREAM_provisioning directory")
endif()

# Register component with source files from kta_lib
idf_component_register(
    SRCS
        # Hook files
        "${KTA_LIB_DIR}/ktaFieldMgntHook.c"
        "${KTA_LIB_DIR}/cust_def_device.c"
        "${KTA_LIB_DIR}/cust_def_signer.c"

        # Common log module
        "${KTA_LIB_DIR}/COMMON/logmodule/KTALog.c"

        # Communication stack
        "${KTA_LIB_DIR}/COMMSTACK/http/comm_if.c"
        "${KTA_LIB_DIR}/COMMSTACK/http/http.c"
        # k_sal_com.c is excluded - we use ESP32 implementation instead

        # ESP32-specific implementations (override stubs only)
        "esp32_port/k_sal_com_esp32.c"
        # Note: k_sal_storage.c, k_sal_crypto.c, and k_sal_object.c use ATECC608
        # which works perfectly for ESP32. We only override k_sal_com.c for TLS.
        # k_sal_rot functions are implemented in k_sal_crypto.c and work with ATECC608

        # KTA Manager
        "${KTA_LIB_DIR}/SOURCE/kta/ktamgr/ktamgr.c"

        # KTA Modules
        "${KTA_LIB_DIR}/SOURCE/kta/modules/acthandler/acthandler.c"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/reghandler/reghandler.c"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/cmdhandler/cmdhandler.c"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/config/config.c"

        # KTA Common
        "${KTA_LIB_DIR}/SOURCE/kta/common/version/version.c"
        "${KTA_LIB_DIR}/SOURCE/kta/common/icpp_parser/icpp_parser.c"
        "${KTA_LIB_DIR}/SOURCE/kta/common/general/general.c"
        "${KTA_LIB_DIR}/SOURCE/kta/common/crypto/crypto.c"

        # SAL API (storage, object, crypto, rot)
        # These use ATECC608 and work with ESP32 via cryptoauthlib
        "${KTA_LIB_DIR}/SOURCE/salapi/k_sal_storage.c"
        "${KTA_LIB_DIR}/SOURCE/salapi/k_sal_object.c"
        "${KTA_LIB_DIR}/SOURCE/salapi/k_sal_crypto.c"
        "${KTA_LIB_DIR}/SOURCE/salapi/k_sal_log.c"
        # Note: salRot* functions (KeyAgreement, HkdfExtractAndExpand, KeyDerivation)
        # are implemented in k_sal_crypto.c and use ATECC608 hardware

    INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/esp32_port"  # Must be first so ktaConfig.h is found
        "${KTA_LIB_DIR}"  # For cust_def_device.h and cust_def_signer.h
        "${KTA_LIB_DIR}/SOURCE/include"
        "${KTA_LIB_DIR}/COMMSTACK/http/include"
        "${KTA_LIB_DIR}/COMMON/logmodule/include"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/acthandler/include"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/reghandler/include"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/cmdhandler/include"
        "${KTA_LIB_DIR}/SOURCE/kta/modules/config/include"
        "${KTA_LIB_DIR}/SOURCE/kta/common/version/include"
        "${KTA_LIB_DIR}/SOURCE/kta/common/icpp_parser/include"
        "${KTA_LIB_DIR}/SOURCE/kta/common/general/include"
        "${KTA_LIB_DIR}/SOURCE/kta/common/crypto/include"
        "${KTA_LIB_DIR}/SOURCE/salapi/include"

    PRIV_INCLUDE_DIRS
        "${CMAKE_CURRENT_SOURCE_DIR}/esp32_port"
        # Add atcacert subdirectory so atcacert.h can be included directly
        # (esp-cryptoauthlib exposes cryptoauthlib/lib/, but KTA code includes atcacert.h directly)
        # LEVEL2 is Espressif-ESP32 (project root)
        "${LEVEL2}/managed_components/espressif__esp-cryptoauthlib/cryptoauthlib/lib/atcacert"

    EXCLUDE_SRCS
        "${KTA_LIB_DIR}/COMMSTACK/http/k_sal_com.c"

    PRIV_REQUIRES
        driver
        esp-tls
        mbedtls
        nvs_flash
        esp_wifi
        esp_http_client
        esp_netif
        esp_event
        freertos
        esp-cryptoauthlib  # Required for ATECC608 support

    REQUIRES
        esp_common
)

# Add compile definitions
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    NETWORK_STACK_AVAILABLE
    OBJECT_MANAGEMENT_FEATURE
    DEVICE_PROVIDES_CHIP_CERT
    # Override the default URI path - must be defined before comm_if.h is included
    # Default is "/lp1" but working endpoint uses "/customer/microchip/lpui/fleetmanagement"
    C_K_COMM__SERVER_URI="/customer/microchip/lpui/fleetmanagement"
    # Override HTTP connect timeout (as suggested by keySTREAM support team)
    # Increase from 5000ms to 10000ms to help identify socket connection timeout issues
    # Note: Original definition uses (5000u), override provides 10000u which will be used as (10000u)
    C_HTTP_CONNECT_TIMEOUT_IN_MS=10000u
    # Note: LOG_KTA_ENABLE is defined in kta_config_esp32.h to enable DEBUG logs
    # Comment out that line in kta_config_esp32.h to disable debug logs
)

# Suppress warnings from KTA library
target_compile_options(${COMPONENT_LIB} PRIVATE
    -Wno-pointer-sign
    -Wno-maybe-uninitialized
    -Wno-unused-variable
    -Wno-unused-function
    -Wno-format-truncation
    -Wno-type-limits
)

# Suppress redefinition errors for specific files that include headers with macro redefinitions
# comm_if.h defines C_K_COMM__SERVER_URI and http.c defines C_HTTP_CONNECT_TIMEOUT_IN_MS
# without guards, so when we override them via command-line, we get redefinition warnings.
# We disable -Werror for files that include comm_if.h to allow the redefinition.
# Also suppress unterminated string initialization warning in KTALog.c
set_source_files_properties(
    "${KTA_LIB_DIR}/COMMSTACK/http/comm_if.c"
    "${KTA_LIB_DIR}/COMMSTACK/http/http.c"
    "${KTA_LIB_DIR}/ktaFieldMgntHook.c"
    "${KTA_LIB_DIR}/COMMON/logmodule/KTALog.c"
    PROPERTIES COMPILE_FLAGS "-Wno-error"
)

