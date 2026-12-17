#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// BLE Service UUID (Nordic UART compatible base)
#define NAV_SERVICE_UUID        "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NAV_RX_CHAR_UUID        "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"  // Phone -> Device (Write)
#define NAV_TX_CHAR_UUID        "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"  // Device -> Phone (Notify)

namespace Protocol {

// Message types
enum CmdType {
    CMD_NONE = 0,
    CMD_ROUTE,        // {"cmd":"route","data":{...}}
    CMD_NAV_START,    // {"cmd":"nav_start"}
    CMD_NAV_STOP,     // {"cmd":"nav_stop"}
    CMD_CONFIG,       // {"cmd":"config","key":"...","val":"..."}
    CMD_PING,         // {"cmd":"ping"}
    CMD_REBOOT        // {"cmd":"reboot"}
};

enum EventType {
    EVT_NONE = 0,
    EVT_CONNECTED,        // {"evt":"connected","ble":true}
    EVT_DISCONNECTED,     // {"evt":"disconnected"}
    EVT_ROUTE_LOADED,     // {"evt":"route_loaded","name":"...","turns":5}
    EVT_ROUTE_CLEARED,    // {"evt":"route_cleared"}
    EVT_NAV_STARTED,      // {"evt":"nav_started"}
    EVT_NAV_STOPPED,      // {"evt":"nav_stopped"}
    EVT_TURN_UPDATE,      // {"evt":"turn_update","idx":2,"dist":120,"dir":"left","street":"Main St"}
    EVT_ARRIVED,          // {"evt":"arrived"}
    EVT_OFF_ROUTE,        // {"evt":"off_route","dist":50}
    EVT_BATTERY,          // {"evt":"battery","pct":87}
    EVT_GPS_FIX,          // {"evt":"gps_fix","lat":0.0,"lon":0.0,"sats":8}
    EVT_ERROR,            // {"evt":"error","msg":"..."}
    EVT_PONG              // {"evt":"pong"}
};

// Protocol helpers
bool parseCommand(const char* json, JsonDocument& doc, CmdType& cmd_type);
String buildEvent(EventType type, const JsonVariant& data = JsonVariant());

// Route data structure (matches phone app JSON)
struct RouteData {
    char name[64];
    uint8_t turn_count;
    struct Turn {
        double lat, lon;
        uint16_t distance_m;
        char direction[16];
        char street[32];
    } turns[50];  // Max 50 turns
};

// Parse route from JSON
bool parseRoute(const JsonVariant& data, RouteData& route);

// Config keys
static constexpr const char* CFG_UNITS = "units";
static constexpr const char* CFG_BRIGHTNESS = "brightness";
static constexpr const char* CFG_BLE_NAME = "ble_name";
static constexpr const char* CFG_WIFI_SSID = "wifi_ssid";
static constexpr const char* CFG_WIFI_PASS = "wifi_pass";
static constexpr const char* CFG_TURN_WARN = "turn_warn";
static constexpr const char* CFG_TURN_NOW = "turn_now";
static constexpr const char* CFG_AUTO_START = "auto_start";

} // namespace Protocol