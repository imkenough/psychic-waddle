#pragma once

#include <Arduino.h>
#include <Preferences.h>

struct DisplayConfig {
    uint8_t brightness = 200;        // 0-255
    uint8_t rotation = 1;            // 0-3
    bool inverted = false;
};

struct CommConfig {
    char ble_name[32] = "NavDisplay";
    char wifi_ssid[32] = "";
    char wifi_pass[64] = "";
    bool wifi_ap_mode = true;
    char wifi_ap_ssid[32] = "NavDisplay-AP";
    char wifi_ap_pass[64] = "navigate123";
};

struct NavConfig {
    bool metric_units = true;        // true = meters/km, false = feet/miles
    uint16_t turn_warn_dist = 100;   // meters
    uint16_t turn_now_dist = 20;     // meters
    bool auto_start_nav = true;
};

struct AppConfig {
    DisplayConfig display;
    CommConfig comm;
    NavConfig nav;
    uint32_t config_version = 1;
};

using ConfigAppConfig = AppConfig; // Public alias

class Config {
public:
    static Config& instance() {
        static Config inst;
        return inst;
    }

    bool begin();
    bool load();
    bool save();
    void factoryReset();
    void printTo(Stream& out) const;

    AppConfig& get() { return _cfg; }
    const AppConfig& get() const { return _cfg; }

    // Individual setters with auto-save
    void setBrightness(uint8_t v) { _cfg.display.brightness = v; save(); }
    void setRotation(uint8_t v) { _cfg.display.rotation = v & 3; save(); }
    void setUnitsMetric(bool v) { _cfg.nav.metric_units = v; save(); }
    void setBLEName(const char* name) { strlcpy(_cfg.comm.ble_name, name, sizeof(_cfg.comm.ble_name)); save(); }
    void setWiFiCreds(const char* ssid, const char* pass) {
        strlcpy(_cfg.comm.wifi_ssid, ssid, sizeof(_cfg.comm.wifi_ssid));
        strlcpy(_cfg.comm.wifi_pass, pass, sizeof(_cfg.comm.wifi_pass));
        _cfg.comm.wifi_ap_mode = false;
        save();
    }

private:
    Config() = default;
    Preferences _prefs;
    AppConfig _cfg;
    static constexpr const char* NAMESPACE = "navcfg";
    static constexpr const char* KEY = "config";
};