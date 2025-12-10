idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES
        kta_provisioning
        driver
        esp-tls
        nvs_flash
        esp_wifi
        esp_netif
        esp_event
        freertos
        esp_common
        esp-cryptoauthlib  # Required for cryptoauthlib.h and ATECC608 support
)

