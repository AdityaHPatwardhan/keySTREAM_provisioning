/*******************************************************************************
 * ESP32-specific configuration for keySTREAM Trusted Agent
 *
 * This file provides ESP32-specific configuration overrides.
 * It should be included before ktaConfig.h.ftl or used to generate ktaConfig.h
 *******************************************************************************/

#ifndef KTA_CONFIG_ESP32_H
#define KTA_CONFIG_ESP32_H

#include "sdkconfig.h"

#ifdef __cplusplus
extern "C" {
#endif

// Include the base config template
// Note: The actual ktaConfig.h should be generated from ktaConfig.h.ftl
// For now, we define the necessary macros here

// Enable network stack
#ifndef NETWORK_STACK_AVAILABLE
#define NETWORK_STACK_AVAILABLE
#endif

// Enable object management
#ifndef OBJECT_MANAGEMENT_FEATURE
#define OBJECT_MANAGEMENT_FEATURE
#endif

// Enable chip certificate support
#ifndef DEVICE_PROVIDES_CHIP_CERT
#define DEVICE_PROVIDES_CHIP_CERT
#endif

// keySTREAM URLs
#define C_KTA_APP__KEYSTREAM_HOST_COAP_URL       (const uint8_t*)"icpp.mss.iot.kudelski.com"
#define C_KTA_APP__KEYSTREAM_HOST_HTTP_URL       (const uint8_t*)"icph.mss.iot.kudelski.com"

// Note: C_K_COMM__SERVER_URI and C_HTTP_CONNECT_TIMEOUT_IN_MS are now defined
// via command-line compile definitions in CMakeLists.txt to override the defaults
// in comm_if.h and http.c. The redefinition warnings are suppressed via compiler flags.

// Device Public Profile UID - should be set via menuconfig
// Default empty string - user must configure this
// Note: This must be a string literal, not a variable
#ifndef CONFIG_KEYSTREAM_DEVICE_PUBLIC_PROFILE_UID
#define CONFIG_KEYSTREAM_DEVICE_PUBLIC_PROFILE_UID ""
#endif
// Convert Kconfig string to proper format (string literal)
#define C_KTA_APP__DEVICE_PUBLIC_UID             (CONFIG_KEYSTREAM_DEVICE_PUBLIC_PROFILE_UID)

// L1 Segmentation Seed
#define C_KTA_APP__L1_SEG_SEED              {0x2b, 0x2b, 0x42, 0x6e, 0x10, 0x35, 0xad, 0x6b, 0x73, 0xf0, 0x56, 0x1d, 0xc4, 0xe0, 0x54, 0x72}

// Logging - use ESP-IDF logging
#include "esp_log.h"
#undef C_KTA_APP__LOG
#define C_KTA_APP__LOG(fmt, ...) ESP_LOGI("KTA", fmt, ##__VA_ARGS__)

// Enable debug logs for troubleshooting (as suggested by keySTREAM support team)
// This must be defined before KTALog.h is included
// To disable debug logs, comment out the line below or set to C_KTA_LOG_LEVEL_INFO
#ifndef LOG_KTA_ENABLE
#define LOG_KTA_ENABLE C_KTA_LOG_LEVEL_DEBUG
#endif

#ifdef __cplusplus
}
#endif

#endif // KTA_CONFIG_ESP32_H
