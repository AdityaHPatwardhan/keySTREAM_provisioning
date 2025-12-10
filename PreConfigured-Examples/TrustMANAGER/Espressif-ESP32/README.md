# ESP32 keySTREAM Provisioning Example

This example demonstrates keySTREAM provisioning on ESP32 with ATECC608 TrustManager connected via I2C.

## Overview

This example integrates the keySTREAM Trusted Agent (KTA) library with ESP32, enabling:
- Device identity verification using ATECC608 attestation certificate
- Key generation and certificate provisioning via keySTREAM service
- Secure storage of certificates in ATECC608 slots
- TLS connection to keySTREAM provisioning service
- Post-provisioning connection to AWS IoT Core

## Prerequisites

1. **ESP-IDF**: Version 5.0 or later
   ```bash
   git clone --recursive https://github.com/espressif/esp-idf.git
   cd esp-idf
   ./install.sh esp32
   . ./export.sh
   ```

2. **Hardware**:
   - ESP32 development board
   - ATECC608 TrustManager module connected via I2C
   - I2C connections: Configure via `idf.py menuconfig` under "Component config -> esp-cryptoauthlib" menu:
     - `ATCA_I2C_SDA_PIN`: I2C SDA pin (default: GPIO 21)
     - `ATCA_I2C_SCL_PIN`: I2C SCL pin (default: GPIO 22)
     - `ATECC608A_TYPE`: Choose chip type (Trust & GO, TrustFlex, or TrustCustom)
     - `ATCA_I2C_ADDRESS`: Set I2C address to **0x70** (required for this example)

3. **keySTREAM Account**:
   - Device Public Profile UID from keySTREAM portal
   - Access to keySTREAM provisioning service

4. **WiFi Network**: SSID and password for device connectivity

## Project Structure

```
PreConfigured-Examples/TrustMANAGER/Espressif-ESP32/
├── CMakeLists.txt              # Root project CMakeLists
├── sdkconfig.defaults          # Default ESP-IDF configuration
├── main/
│   ├── CMakeLists.txt         # Main component CMakeLists
│   ├── main.c                 # Main application code
│   └── Kconfig.projbuild      # Project configuration options
└── components/
    └── kta_provisioning/
        ├── CMakeLists.txt     # KTA component CMakeLists
        ├── idf_component.yml  # Component dependencies
        └── esp32_port/        # ESP32-specific implementations
            ├── k_sal_com_esp32.c      # TLS communication
            └── ktaConfig.h            # ESP32 configuration
```

## Building the Example

1. **Navigate to the example directory**:
   ```bash
   cd /path/to/keySTREAM_provisioning/PreConfigured-Examples/TrustMANAGER/Espressif-ESP32
   ```

2. **Configure the project**:
   ```bash
   idf.py menuconfig
   ```

   Configure:
   - WiFi SSID and password (under "keySTREAM ESP32 Example Configuration")
   - keySTREAM Device Public Profile UID
   - ATECC608 I2C configuration (under "Component Config->esp-cryptoauthlib"):
     - `ATECC608A_TYPE`: Select your ATECC608 chip type
     - `ATCA_I2C_SDA_PIN`: I2C SDA pin (default: 21)
     - `ATCA_I2C_SCL_PIN`: I2C SCL pin (default: 22)
     - `ATCA_I2C_ADDRESS`: Set to **0x70** (required for this example)

3. **Build the project**:
   ```bash
   idf.py build
   ```

4. **Flash and monitor**:
   ```bash
   idf.py flash monitor
   ```

## License

This example follows the same license as the keySTREAM provisioning library.

## Support

For issues related to:
- **ESP-IDF**: See [ESP-IDF documentation](https://docs.espressif.com/projects/esp-idf/en/latest/)
- **keySTREAM**: Contact Kudelski IoT support
- **ATECC608**: See [Microchip documentation](https://www.microchip.com/en-us/product/ATECC608)

