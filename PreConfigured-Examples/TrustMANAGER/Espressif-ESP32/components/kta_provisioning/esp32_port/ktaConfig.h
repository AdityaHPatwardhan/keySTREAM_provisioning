/*******************************************************************************
 * ESP32-specific ktaConfig.h
 *
 * This file provides the ktaConfig.h that the KTA library expects.
 * It includes ESP32-specific configuration.
 *******************************************************************************/

#ifndef K_KTA_CONFIG_H
#define K_KTA_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

// Include ESP32-specific configuration first
#include "kta_config_esp32.h"

// Include the template if it exists (for reference, but we override everything)
// The .ftl file is a template, so we define everything here instead

// Ensure all required macros are defined
#ifndef C_KTA_APP__KEYSTREAM_HOST_COAP_URL
#define C_KTA_APP__KEYSTREAM_HOST_COAP_URL       (const uint8_t*)"icpp.mss.iot.kudelski.com"
#endif

#ifndef C_KTA_APP__KEYSTREAM_HOST_HTTP_URL
#define C_KTA_APP__KEYSTREAM_HOST_HTTP_URL       (const uint8_t*)"icph.mss.iot.kudelski.com"
#endif

#ifndef C_KTA_APP__DEVICE_PUBLIC_UID
// Device Public Profile UID from menuconfig
// Format must match template: ("string") - Kconfig string values are already quoted
#define C_KTA_APP__DEVICE_PUBLIC_UID             (CONFIG_KEYSTREAM_DEVICE_PUBLIC_PROFILE_UID)
#endif

#ifndef C_KTA_APP__L1_SEG_SEED
#define C_KTA_APP__L1_SEG_SEED              {0x2b, 0x2b, 0x42, 0x6e, 0x10, 0x35, 0xad, 0x6b, 0x73, 0xf0, 0x56, 0x1d, 0xc4, 0xe0, 0x54, 0x72}
#endif

#ifndef C_KTA_APP__LOG
#include "esp_log.h"
#define C_KTA_APP__LOG(fmt, ...) ESP_LOGI("KTA", fmt, ##__VA_ARGS__)
#endif

#ifdef __cplusplus
}
#endif

#endif // K_KTA_CONFIG_H

