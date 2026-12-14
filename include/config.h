#pragma once

/**
 * @file config.h
 * @brief Compile-time configuration for MotoNav firmware
 * 
 * All hardware pins, thresholds, and feature flags are defined here.
 * Modify this file to adapt to different hardware or requirements.
 */

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// Display Configuration
// ============================================================================
// Rotation: 0 = portrait (240x320), 1 = landscape (320x240), 2 = inverted portrait, 3 = inverted landscape
#define DISPLAY_ROTATION        0

// Display dimensions (after rotation applied)
#if DISPLAY_ROTATION == 0 || DISPLAY_ROTATION == 2
    #define DISPLAY_WIDTH       240
    #define DISPLAY_HEIGHT      320
#else
    #define DISPLAY_WIDTH       320
    #define DISPLAY_HEIGHT      240
#endif

// Color format: TFT_RGB or TFT_BGR (try TFT_BGR if colors look wrong)
#define DISPLAY_RGB_ORDER       TFT_RGB

// Invert colors if needed
#define DISPLAY_INVERT_COLORS   true

// SPI frequency (Hz) - 40MHz default, fallback to 27MHz if unstable
#define DISPLAY_SPI_FREQ        40000000

// ============================================================================
// Pin Definitions (DO NOT CHANGE - Hardware Fixed)
// ============================================================================
#define PIN_TFT_MOSI            6
#define PIN_TFT_SCLK            4
#define PIN_TFT_CS              10
#define PIN_TFT_DC              7
#define PIN_TFT_RST             20
#define PIN_TFT_MISO            5
#define PIN_TFT_LED             255  // Not used (hardwired to 3.3V)

#define PIN_ONBOARD_LED         8
#define PIN_BOOT_BUTTON         9

// ============================================================================
// Navigation Configuration
// ============================================================================
// Off-route threshold in meters
#define OFF_ROUTE_THRESHOLD_M   50

// Waypoint advance hysteresis in meters (prevents oscillation at waypoint)
#define WAYPOINT_HYSTERESIS_M   10

// Minimum speed for course-over-ground heading (m/s)
#define MIN_SPEED_FOR_COG       2.0f

// Heading low-pass filter alpha (0.0 = no filtering, 1.0 = no smoothing)
#define HEADING_FILTER_ALPHA    0.15f

// Cross-track distance update interval (ms)
#define NAV_UPDATE_INTERVAL_MS  200

// ============================================================================
// UI Configuration
// ============================================================================
// Target FPS for main screen
#define TARGET_FPS              20

// Button debounce time (ms)
#define BUTTON_DEBOUNCE_MS      50

// Long press duration (ms)
#define BUTTON_LONG_PRESS_MS    1000

// Screen switch interval for auto-cycle (0 = disabled)
#define AUTO_CYCLE_INTERVAL_MS  0

// ============================================================================
// WiFi Configuration
// ============================================================================
#define WIFI_AP_SSID_PREFIX     "MotoNav-"
#define WIFI_AP_PASSWORD_LEN    8
#define WIFI_AP_CHANNEL         1
#define WIFI_AP_MAX_CONNECTIONS 4
#define WIFI_AP_TIMEOUT_MS      300000  // 5 minutes, then auto-off

// ============================================================================
// BLE Configuration
// ============================================================================
#define BLE_DEVICE_NAME         "MotoNav"
#define BLE_MTU_SIZE            247  // Max for ESP32-C3
#define BLE_ADV_INTERVAL_MS     100
#define BLE_RECONNECT_DELAY_MS  5000

// ============================================================================
// Storage Configuration
// ============================================================================
#define MAX_ROUTES              10
#define MAX_ROUTE_POINTS        500
#define ROUTE_NAME_MAX_LEN      32
#define SETTINGS_NAMESPACE      "motnav"

// ============================================================================
// Simulator Configuration (for testing without GPS/phone)
// ============================================================================
#define SIM_DEFAULT_SPEED_MS    5.0f  // 18 km/h
#define SIM_UPDATE_INTERVAL_MS  100

// ============================================================================
// System Configuration
// ============================================================================
#define FIRMWARE_VERSION        "0.1.0"
#define SERIAL_BAUD             115200
#define WATCHDOG_TIMEOUT_MS     8000
#define HEAP_LOG_INTERVAL_MS    30000

// ============================================================================
// Feature Flags
// ============================================================================
#define ENABLE_WIFI_UPLOAD      1
#define ENABLE_BLE              1
#define ENABLE_SIMULATOR        1
#define ENABLE_UNIT_TESTS       1

// ============================================================================
// Debug Configuration
// ============================================================================
#define DEBUG_DISPLAY_INIT      1
#define DEBUG_NAV               1
#define DEBUG_BLE               1
#define DEBUG_WIFI              1
#define DEBUG_STORAGE           1

#endif // CONFIG_H