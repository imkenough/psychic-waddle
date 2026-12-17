#include "Config.h"

bool Config::begin() {
    if (!_prefs.begin(NAMESPACE, false)) {
        Serial.println("[Config] Failed to open preferences");
        return false;
    }
    return load();
}

bool Config::load() {
    size_t len = _prefs.getBytesLength(KEY);
    if (len == sizeof(AppConfig)) {
        _prefs.getBytes(KEY, &_cfg, sizeof(AppConfig));
        if (_cfg.config_version == 1) {
            Serial.println("[Config] Loaded from NVS");
            return true;
        }
    }
    Serial.println("[Config] No valid config, using defaults");
    factoryReset();
    return save();
}

bool Config::save() {
    _cfg.config_version = 1;
    bool ok = _prefs.putBytes(KEY, &_cfg, sizeof(AppConfig));
    if (ok) {
        Serial.println("[Config] Saved to NVS");
    } else {
        Serial.println("[Config] Save failed!");
    }
    return ok;
}

void Config::factoryReset() {
    _cfg = AppConfig(); // zero-init with defaults
    save();
}

void Config::printTo(Stream& out) const {
    out.println("=== Config ===");
    out.printf("  Brightness: %d\n", _cfg.display.brightness);
    out.printf("  Rotation: %d\n", _cfg.display.rotation);
    out.printf("  BLE Name: %s\n", _cfg.comm.ble_name);
    out.printf("  WiFi SSID: %s\n", _cfg.comm.wifi_ssid[0] ? _cfg.comm.wifi_ssid : "(none)");
    out.printf("  AP Mode: %s\n", _cfg.comm.wifi_ap_mode ? "ON" : "OFF");
    out.printf("  AP SSID: %s\n", _cfg.comm.wifi_ap_ssid);
    out.printf("  Metric Units: %s\n", _cfg.nav.metric_units ? "YES" : "NO");
    out.printf("  Turn Warn: %dm\n", _cfg.nav.turn_warn_dist);
    out.printf("  Turn Now: %dm\n", _cfg.nav.turn_now_dist);
    out.printf("  Auto Start: %s\n", _cfg.nav.auto_start_nav ? "YES" : "NO");
}