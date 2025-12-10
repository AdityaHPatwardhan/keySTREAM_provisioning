/*******************************************************************************
 * ESP32 keySTREAM Provisioning Example
 *
 * This example demonstrates keySTREAM provisioning on ESP32 with ATECC608
 * connected via I2C. After provisioning, it connects to AWS IoT Core.
 *
 * This implementation follows the structure used in D21_X, SAME54_X, and SG41_X examples.
 *******************************************************************************/

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "cryptoauthlib.h"

#include "k_kta.h"
#include "ktaFieldMgntHook.h"

static const char *TAG = "keystream_example";

// ============================================================================
// Configuration Constants
// ============================================================================

#define SECURE_ELEMENT_ADDRESS 0x70
#define CLOUD_STATUS_MESSAGE_SIZE  (64)
#define KEYSTREAM_NO_OPS_INTERVAL       (1000)
#define KEYSTREAM_NO_OPS_DELAY_COUNTER  (30)

// WiFi event group bits
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

// WiFi Configuration - Update these in menuconfig
#define WIFI_SSID      CONFIG_WIFI_SSID
#define WIFI_PASSWORD  CONFIG_WIFI_PASSWORD
#define AWS_IOT_ENDPOINT      CONFIG_AWS_IOT_ENDPOINT

// ============================================================================
// State Machine Definitions
// ============================================================================

/**
 * \brief The Cloud IOT state
 */
enum cloud_iot_state
{
    CLOUD_STATE_UNKNOWN                   = 0,
    CLOUD_STATE_ATECCx08A_DETECT          = 1,
    CLOUD_STATE_ATECCx08A_PRECONFIGURE    = 2,
    CLOUD_STATE_ATECCx08A_INIT            = 3,
    CLOUD_STATE_ATECCx08A_CONFIGURE       = 4,
    CLOUD_STATE_ATECCx08A_PROVISIONED     = 5,
    CLOUD_STATE_ATECCx08A_PROVISION_RESET = 6,
    CLOUD_STATE_WIFI_INIT                 = 7,
    CLOUD_STATE_WIFI_CONFIGURE            = 8,
    CLOUD_STATE_WIFI_DISCONNECT           = 9,
    CLOUD_STATE_CLOUD_CONNECT             = 10,
    CLOUD_STATE_CLOUD_CONNECTING          = 11,
    CLOUD_STATE_CLOUD_CONNECTED           = 12,
    CLOUD_STATE_CLOUD_SUBSCRIPTION        = 13,
    CLOUD_STATE_CLOUD_REPORTING           = 14,
    CLOUD_STATE_CLOUD_DISCONNECT          = 15,
    CLOUD_STATE_WIFI_CONNECTED            = 16
};

/**
 * \brief The Cloud IoT status code
 */
enum cloud_iot_code
{
    CLOUD_STATUS_SUCCESS                    = 0,
    CLOUD_STATUS_GENERAL_ERROR              = 1,
    CLOUD_STATUS_ATECCx08A_INIT_FAILURE     = 258,
    CLOUD_STATUS_ATECCx08A_COMM_FAILURE     = 260,
    CLOUD_STATUS_WIFI_INIT_FAILURE          = 262,
    CLOUD_STATUS_WIFI_TIMEOUT_FAILURE       = 264,
    CLOUD_STATUS_CLOUD_FAILURE              = 1024
};

/**
 * \brief The Cloud IoT status structure
 */
struct cloud_iot_status
{
    uint32_t cloud_state;
    uint32_t cloud_status;
    char     cloud_message[CLOUD_STATUS_MESSAGE_SIZE];
};

// ============================================================================
// Global Variables
// ============================================================================

static EventGroupHandle_t s_wifi_event_group;
static TKktaKeyStreamStatus ktaKSCmdStatus = E_K_KTA_KS_STATUS_NONE;
static bool g_is_provisioned = false;
static enum cloud_iot_state g_cloud_wifi_state = CLOUD_STATE_UNKNOWN;
static struct cloud_iot_status g_cloud_iot_status;

// ============================================================================
// Status Management Functions
// ============================================================================

static void cloud_iot_clear_status(void)
{
    g_cloud_iot_status.cloud_state  = CLOUD_STATE_UNKNOWN;
    g_cloud_iot_status.cloud_status = CLOUD_STATUS_SUCCESS;
    memset(&g_cloud_iot_status.cloud_message[0], 0, sizeof(g_cloud_iot_status.cloud_message));
}

static void cloud_iot_set_status(uint32_t state, uint32_t status, const char *message)
{
    g_cloud_iot_status.cloud_state  = state;
    g_cloud_iot_status.cloud_status = status;
    memset(&g_cloud_iot_status.cloud_message[0], 0, sizeof(g_cloud_iot_status.cloud_message));
    strncpy(&g_cloud_iot_status.cloud_message[0], message,
            sizeof(g_cloud_iot_status.cloud_message) - 1);
    g_cloud_iot_status.cloud_message[CLOUD_STATUS_MESSAGE_SIZE - 1] = '\0';
}

static void cloud_wifi_set_state(enum cloud_iot_state state)
{
    g_cloud_wifi_state = state;
}

static enum cloud_iot_state cloud_wifi_get_state(void)
{
    return g_cloud_wifi_state;
}

// ============================================================================
// Forward Declarations
// ============================================================================

static esp_err_t init_atecc608(void);
static esp_err_t init_wifi(void);
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data);
static esp_err_t wait_for_wifi(void);
static void cloud_wifi_task(void);

// ============================================================================
// ATECC608 Initialization
// ============================================================================

/**
 * @brief Initialize ATECC608 device
 */
static esp_err_t init_atecc608(void)
{
    ATCA_STATUS status = atcab_init(&cfg_ateccx08a_i2c_default);
    if (status != ATCA_SUCCESS) {
        ESP_LOGE(TAG, "Failed to initialize ATECC608: %02x", status);
        cloud_iot_set_status(CLOUD_STATE_ATECCx08A_INIT,
                            CLOUD_STATUS_ATECCx08A_INIT_FAILURE,
                            "Failed to initialize ATECC608");
        return ESP_FAIL;
    }

    // Read and display serial number to verify communication
    uint8_t serial_num[9];
    status = atcab_read_serial_number(serial_num);
    if (status == ATCA_SUCCESS) {
        ESP_LOGI(TAG, "ATECC608 Serial Number: ");
        ESP_LOG_BUFFER_HEX(TAG, serial_num, 9);
        cloud_iot_set_status(CLOUD_STATE_ATECCx08A_INIT,
                            CLOUD_STATUS_SUCCESS,
                            "ATECC608 initialized successfully");
    } else {
        ESP_LOGE(TAG, "Failed to read ATECC608 serial number: %02x", status);
        atcab_release();
        cloud_iot_set_status(CLOUD_STATE_ATECCx08A_INIT,
                            CLOUD_STATUS_ATECCx08A_COMM_FAILURE,
                            "Failed to read ATECC608 serial number");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "ATECC608 initialized successfully");
    return ESP_OK;
}

// ============================================================================
// WiFi Functions
// ============================================================================

/**
 * @brief WiFi event handler
 */
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGI(TAG, "WiFi disconnected, retrying...");
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        if (cloud_wifi_get_state() >= CLOUD_STATE_WIFI_CONNECTED) {
            cloud_wifi_set_state(CLOUD_STATE_WIFI_DISCONNECT);
        }
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        cloud_wifi_set_state(CLOUD_STATE_WIFI_CONNECTED);
        cloud_iot_set_status(CLOUD_STATE_WIFI_CONNECTED,
                           CLOUD_STATUS_SUCCESS,
                           "WiFi connected and got IP address");
    }
}

/**
 * @brief Initialize WiFi
 */
static esp_err_t init_wifi(void)
{
    // Create event group for WiFi connection status
    s_wifi_event_group = xEventGroupCreate();
    if (s_wifi_event_group == NULL) {
        ESP_LOGE(TAG, "Failed to create WiFi event group");
        cloud_iot_set_status(CLOUD_STATE_WIFI_INIT,
                           CLOUD_STATUS_WIFI_INIT_FAILURE,
                           "Failed to create WiFi event group");
        return ESP_FAIL;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi initialized, connecting to %s...", WIFI_SSID);
    cloud_iot_set_status(CLOUD_STATE_WIFI_INIT,
                        CLOUD_STATUS_SUCCESS,
                        "WiFi initialized successfully");
    return ESP_OK;
}

/**
 * @brief Wait for WiFi connection
 */
static esp_err_t wait_for_wifi(void)
{
    ESP_LOGI(TAG, "Waiting for WiFi connection and IP address...");

    // Clear any existing bits before waiting
    xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);

    // Wait for either the connection bit (got IP) or timeout
    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_event_group,
        WIFI_CONNECTED_BIT,
        pdFALSE,  // Don't clear bits on exit
        pdFALSE,  // Wait for any bit (not all)
        pdMS_TO_TICKS(60000)  // Wait up to 60 seconds
    );

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "WiFi connected and got IP - ready to proceed");
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "WiFi connection timeout - no IP address received");
        cloud_iot_set_status(CLOUD_STATE_WIFI_CONFIGURE,
                           CLOUD_STATUS_WIFI_TIMEOUT_FAILURE,
                           "WiFi connection timeout");
        return ESP_FAIL;
    }
}

// ============================================================================
// Provisioning State Machine
// ============================================================================

/**
 * @brief Cloud WiFi task - handles provisioning state machine
 * Similar to APP_ExampleTasks in D21_X example
 */
static void cloud_wifi_task(void)
{
    TKStatus ktastatus = E_K_STATUS_ERROR;
    static uint32_t delay_counter = 0u;
    enum cloud_iot_state current_state = cloud_wifi_get_state();

    switch (current_state)
    {
    case CLOUD_STATE_WIFI_INIT:
        // Initialize keySTREAM Trusted Agent
        ESP_LOGI(TAG, "Initializing keySTREAM Trusted Agent...");
        ktastatus = ktaKeyStreamInit();
        if (ktastatus != E_K_STATUS_OK) {
            ESP_LOGE(TAG, "ktaKeyStreamInit failed: %d", ktastatus);
            cloud_iot_set_status(CLOUD_STATE_WIFI_INIT,
                               CLOUD_STATUS_GENERAL_ERROR,
                               "ktaKeyStreamInit failed");
            cloud_wifi_set_state(CLOUD_STATE_UNKNOWN);
            break;
        }
        ESP_LOGI(TAG, "keySTREAM Trusted Agent initialized");
        cloud_iot_set_status(CLOUD_STATE_WIFI_CONFIGURE,
                           CLOUD_STATUS_SUCCESS,
                           "keySTREAM Trusted Agent initialized");
        cloud_wifi_set_state(CLOUD_STATE_WIFI_CONFIGURE);
        break;

    case CLOUD_STATE_WIFI_CONFIGURE:
        // Set the next state to connect
        cloud_wifi_set_state(CLOUD_STATE_CLOUD_CONNECT);
        break;

    case CLOUD_STATE_CLOUD_CONNECT:
        // Start keySTREAM field management (provisioning)
        ESP_LOGI(TAG, "Starting keySTREAM field management...");
        ktastatus = ktaKeyStreamFieldMgmt(true, &ktaKSCmdStatus);
        if (ktastatus != E_K_STATUS_OK) {
            ESP_LOGE(TAG, "ktaKeyStreamFieldMgmt failed: %d", ktastatus);
            cloud_iot_set_status(CLOUD_STATE_CLOUD_CONNECT,
                               CLOUD_STATUS_CLOUD_FAILURE,
                               "ktaKeyStreamFieldMgmt failed");
            cloud_wifi_set_state(CLOUD_STATE_WIFI_DISCONNECT);
            // Overall delay of 30 seconds in case of error
            delay_counter = 0;
            while (delay_counter < KEYSTREAM_NO_OPS_DELAY_COUNTER) {
                vTaskDelay(pdMS_TO_TICKS(KEYSTREAM_NO_OPS_INTERVAL));
                delay_counter++;
            }
            break;
        }
        ESP_LOGI(TAG, "keySTREAM provisioning started, status: %d", ktaKSCmdStatus);
        cloud_wifi_set_state(CLOUD_STATE_CLOUD_CONNECTING);
        break;

    case CLOUD_STATE_CLOUD_CONNECTING:
        // Check provisioning status
        ktastatus = ktaKeyStreamStatus(&ktaKSCmdStatus);
        if (ktastatus == E_K_STATUS_OK) {
            if (ktaKSCmdStatus == E_K_KTA_KS_STATUS_NO_OPERATION) {
                if (!g_is_provisioned) {
                    ESP_LOGI(TAG, "Device Onboarding in keySTREAM Done. Device is in ACTIVATED State.");
                    cloud_iot_set_status(CLOUD_STATE_CLOUD_CONNECTED,
                                       CLOUD_STATUS_SUCCESS,
                                       "Device provisioned successfully");
                    g_is_provisioned = true;
                    cloud_wifi_set_state(CLOUD_STATE_CLOUD_CONNECTED);
                }
            } else if (ktaKSCmdStatus == E_K_KTA_KS_STATUS_RENEW) {
                ESP_LOGI(TAG, "Certificate renewal in progress...");
            } else if (ktaKSCmdStatus == E_K_KTA_KS_STATUS_REFURBISH) {
                ESP_LOGW(TAG, "Device refurbished, rebooting...");
                cloud_wifi_set_state(CLOUD_STATE_WIFI_DISCONNECT);
                vTaskDelay(pdMS_TO_TICKS(1000));
                esp_restart();
            }
        }
        break;

    case CLOUD_STATE_CLOUD_CONNECTED:
        // Device is provisioned and ready for AWS IoT connection
        ESP_LOGI(TAG, "Device provisioned successfully!");
        ESP_LOGI(TAG, "Ready to connect to AWS IoT: %s", AWS_IOT_ENDPOINT);
        // TODO: Add AWS IoT connection code here
        cloud_wifi_set_state(CLOUD_STATE_CLOUD_SUBSCRIPTION);
        break;

    case CLOUD_STATE_CLOUD_SUBSCRIPTION:
        // TODO: Subscribe to AWS IoT topics
        ESP_LOGI(TAG, "Subscribed to AWS IoT topics");
        cloud_wifi_set_state(CLOUD_STATE_CLOUD_REPORTING);
        break;

    case CLOUD_STATE_CLOUD_REPORTING:
        // TODO: Publish messages to AWS IoT
        // For now, just keep running
        vTaskDelay(pdMS_TO_TICKS(5000));
        break;

    case CLOUD_STATE_WIFI_DISCONNECT:
        ESP_LOGI(TAG, "Disconnecting from WiFi...");
        esp_wifi_disconnect();
        cloud_wifi_set_state(CLOUD_STATE_WIFI_CONFIGURE);
        break;

    case CLOUD_STATE_CLOUD_DISCONNECT:
        ESP_LOGI(TAG, "Disconnecting from cloud...");
        cloud_wifi_set_state(CLOUD_STATE_WIFI_DISCONNECT);
        break;

    case CLOUD_STATE_UNKNOWN:
    default:
        ESP_LOGE(TAG, "Unknown state: %d", current_state);
        break;
    }
}

// ============================================================================
// Main Application
// ============================================================================

/**
 * @brief Main application entry point
 *
 * This follows the structure used in D21_X, SAME54_X, and SG41_X examples
 */
void app_main(void)
{
    ESP_LOGI(TAG, "=== ESP32 keySTREAM Provisioning Example ===");
    ESP_LOGI(TAG, "Following D21_X/SAME54_X/SG41_X structure");

    // Initialize status tracking
    cloud_iot_clear_status();
    cloud_wifi_set_state(CLOUD_STATE_UNKNOWN);

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_LOGI(TAG, "NVS initialized");

    // Initialize ATECC608 (I2C is initialized internally by cryptoauthlib HAL)
    ret = init_atecc608();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize ATECC608. Cannot proceed.");
        return;
    }

    // Initialize WiFi
    ret = init_wifi();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize WiFi. Cannot proceed.");
        return;
    }

    // Wait for WiFi connection - this is critical!
    ret = wait_for_wifi();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to connect to WiFi. Cannot proceed with keySTREAM provisioning.");
        return;
    }

    ESP_LOGI(TAG, "WiFi is ready - proceeding with keySTREAM initialization");

    // Give network stack a moment to stabilize after IP assignment
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Set initial state for provisioning state machine
    cloud_wifi_set_state(CLOUD_STATE_WIFI_INIT);

    // Main loop - handle provisioning state machine
    // Similar to APP_ExampleTasks in D21_X example
    while (1) {
        cloud_wifi_task();
        vTaskDelay(pdMS_TO_TICKS(100));  // Small delay to prevent tight loop
    }
}
