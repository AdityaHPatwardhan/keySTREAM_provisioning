/*******************************************************************************
 * ESP32 Implementation of SAL Communication Interface
 *
 * Implements TLS connection to keySTREAM server using ESP-IDF TLS stack
 *******************************************************************************/

#include "k_sal_com.h"
#include "esp_tls.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_err.h"
#include <string.h>
#include <stdlib.h>

static const char *TAG = "k_sal_com_esp32";

// TLS context structure
typedef struct {
    esp_tls_t *tls;
    bool connected;
    uint32_t connect_timeout_ms;  // Connection timeout from salComInit
    uint32_t read_timeout_ms;     // Read timeout from salComInit
} esp32_tls_context_t;

K_SAL_API TKCommStatus salComInit(uint32_t xConnectTimeoutInMs, uint32_t xReadTimeoutInMs, void** xppComInfo)
{
    if (xppComInfo == NULL) {
        return E_K_COMM_STATUS_ERROR;
    }

    esp32_tls_context_t *ctx = (esp32_tls_context_t*)calloc(1, sizeof(esp32_tls_context_t));
    if (ctx == NULL) {
        ESP_LOGE(TAG, "Failed to allocate TLS context");
        return E_K_COMM_STATUS_ERROR;
    }

    ctx->tls = NULL;
    ctx->connected = false;
    ctx->connect_timeout_ms = xConnectTimeoutInMs;
    ctx->read_timeout_ms = xReadTimeoutInMs;
    *xppComInfo = ctx;

    ESP_LOGI(TAG, "SAL COM initialized (connect_timeout=%lu ms, read_timeout=%lu ms)",
             (unsigned long)xConnectTimeoutInMs, (unsigned long)xReadTimeoutInMs);
    return E_K_COMM_STATUS_OK;
}

K_SAL_API TKCommStatus salComConnect(void* xpComInfo, const uint8_t* xpHost, const uint8_t* xpPort)
{
    if (xpComInfo == NULL || xpHost == NULL || xpPort == NULL) {
        return E_K_COMM_STATUS_ERROR;
    }

    esp32_tls_context_t *ctx = (esp32_tls_context_t*)xpComInfo;

    if (ctx->connected) {
        ESP_LOGW(TAG, "Already connected");
        return E_K_COMM_STATUS_OK;
    }

    // Parse port
    int port = atoi((const char*)xpPort);

    // Force port 443 for HTTPS/TLS connections
    // The KTA library may pass port 80, but HTTPS requires port 443
    // Port 80 is for HTTP (non-encrypted), port 443 is for HTTPS (TLS)
    if (port == 0 || port == 80) {
        port = 443; // Use standard HTTPS port
        ESP_LOGI(TAG, "Using HTTPS port 443 for TLS connection");
    }

    // Construct HTTPS URL for esp_tls_conn_http_new_sync
    // Format: "https://hostname:port" or "https://hostname" (defaults to 443)
    char url[256];
    if (port == 443) {
        snprintf(url, sizeof(url), "https://%s", (const char*)xpHost);
    } else {
        snprintf(url, sizeof(url), "https://%s:%d", (const char*)xpHost, port);
    }

    ESP_LOGI(TAG, "Connecting to %s (timeout=%lu ms)", url, (unsigned long)ctx->connect_timeout_ms);

    // Configure TLS
    esp_tls_cfg_t tls_cfg = {0};
    tls_cfg.alpn_protos = NULL;
    tls_cfg.skip_common_name = false;
    tls_cfg.timeout_ms = ctx->connect_timeout_ms;  // Use timeout from salComInit (overridden to 10000ms via C_HTTP_CONNECT_TIMEOUT_IN_MS)
    tls_cfg.clientcert_buf = NULL;
    tls_cfg.clientcert_bytes = 0;
    tls_cfg.clientkey_buf = NULL;
    tls_cfg.clientkey_bytes = 0;

#if KEYSTREAM_USE_EXPLICIT_CA_CERT
    // Option 2: Use explicit CA certificate
    // To enable this option, define KEYSTREAM_USE_EXPLICIT_CA_CERT=1 and KEYSTREAM_CA_CERT
    // in CMakeLists.txt or kta_config_esp32.h
    // Example: KEYSTREAM_CA_CERT should be a null-terminated PEM certificate string
    tls_cfg.crt_bundle_attach = NULL;
    tls_cfg.cacert_buf = (const unsigned char*)KEYSTREAM_CA_CERT;
    tls_cfg.cacert_bytes = sizeof(KEYSTREAM_CA_CERT) - 1;  // Exclude null terminator
    ESP_LOGI(TAG, "Using explicit CA certificate for keySTREAM server");
#else
    // Option 1: Use certificate bundle (default)
    // This uses ESP-IDF's certificate bundle which includes common CA certificates
    tls_cfg.crt_bundle_attach = esp_crt_bundle_attach;  // Use certificate bundle for CA verification
    tls_cfg.cacert_buf = NULL;
    tls_cfg.cacert_bytes = 0;
    ESP_LOGI(TAG, "Using certificate bundle for CA verification");
#endif

    // Initialize TLS handle
    ctx->tls = esp_tls_init();
    if (ctx->tls == NULL) {
        ESP_LOGE(TAG, "Failed to initialize TLS handle");
        return E_K_COMM_STATUS_ERROR;
    }

    // Create TLS connection (blocking) using HTTP URL format
    // esp_tls_conn_http_new_sync parses the URL and extracts hostname/port automatically
    // Returns: 1 on success, -1 on failure, 0 on in progress (shouldn't happen for sync API)
    int ret = esp_tls_conn_http_new_sync(url, &tls_cfg, ctx->tls);
    if (ret != 1) {
        ESP_LOGE(TAG, "Failed to create TLS connection: %d (expected 1 for success)", ret);
        esp_tls_conn_destroy(ctx->tls);
        ctx->tls = NULL;
        return E_K_COMM_STATUS_ERROR;
    }

    // Verify connection by checking socket fd
    int sockfd = -1;
    if (esp_tls_get_conn_sockfd(ctx->tls, &sockfd) != ESP_OK || sockfd < 0) {
        ESP_LOGE(TAG, "TLS connection failed - invalid socket");
        esp_tls_conn_destroy(ctx->tls);
        ctx->tls = NULL;
        return E_K_COMM_STATUS_ERROR;
    }

    ctx->connected = true;
    ESP_LOGI(TAG, "TLS connection established");

    return E_K_COMM_STATUS_OK;
}

K_SAL_API TKCommStatus salComWrite(void* xpComInfo, const uint8_t* xpBuffer, size_t xBufferLen)
{
    if (xpComInfo == NULL || xpBuffer == NULL || xBufferLen == 0) {
        return E_K_COMM_STATUS_ERROR;
    }

    esp32_tls_context_t *ctx = (esp32_tls_context_t*)xpComInfo;

    if (!ctx->connected || ctx->tls == NULL) {
        ESP_LOGE(TAG, "Not connected");
        return E_K_COMM_STATUS_ERROR;
    }

    int ret = esp_tls_conn_write(ctx->tls, xpBuffer, xBufferLen);

    if (ret < 0) {
        ESP_LOGE(TAG, "Write failed: %d", ret);
        return E_K_COMM_STATUS_ERROR;
    }

    if (ret != (int)xBufferLen) {
        ESP_LOGW(TAG, "Partial write: %d/%d", ret, xBufferLen);
    }

    return E_K_COMM_STATUS_OK;
}

K_SAL_API TKCommStatus salComRead(void* xpComInfo, uint8_t* xpBuffer, size_t* xpBufferLen)
{
    if (xpComInfo == NULL || xpBuffer == NULL || xpBufferLen == NULL || *xpBufferLen == 0) {
        return E_K_COMM_STATUS_ERROR;
    }

    esp32_tls_context_t *ctx = (esp32_tls_context_t*)xpComInfo;

    if (!ctx->connected || ctx->tls == NULL) {
        ESP_LOGE(TAG, "Not connected");
        return E_K_COMM_STATUS_ERROR;
    }

    int ret = esp_tls_conn_read(ctx->tls, xpBuffer, *xpBufferLen);

    if (ret < 0) {
        if (ret != ESP_TLS_ERR_SSL_WANT_READ && ret != ESP_TLS_ERR_SSL_WANT_WRITE) {
            ESP_LOGE(TAG, "Read failed: %d", ret);
            return E_K_COMM_STATUS_ERROR;
        }
        // WANT_READ/WANT_WRITE are not errors, just need to retry
        *xpBufferLen = 0;
        return E_K_COMM_STATUS_OK;
    }

    if (ret == 0) {
        ESP_LOGD(TAG, "Connection closed by server");
        *xpBufferLen = 0;
        return E_K_COMM_STATUS_OK;
    }

    *xpBufferLen = ret;
    return E_K_COMM_STATUS_OK;
}

K_SAL_API TKCommStatus salComTerm(void* xpComInfo)
{
    if (xpComInfo == NULL) {
        return E_K_COMM_STATUS_ERROR;
    }

    esp32_tls_context_t *ctx = (esp32_tls_context_t*)xpComInfo;

    if (ctx->tls != NULL) {
        esp_tls_conn_destroy(ctx->tls);
        ctx->tls = NULL;
    }

    ctx->connected = false;
    free(ctx);

    ESP_LOGI(TAG, "SAL COM terminated");
    return E_K_COMM_STATUS_OK;
}

