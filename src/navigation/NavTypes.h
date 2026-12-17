#pragma once

#include <Arduino.h>

struct TurnData {
    char direction[16];      // "left", "right", "straight", "uturn", "arrive"
    char street_name[32];
    uint16_t distance_m;     // meters to turn
    uint16_t bearing_deg;    // 0-359, direction of turn
    bool is_final = false;

    TurnData() {
        direction[0] = '\0';
        street_name[0] = '\0';
        distance_m = 0;
        bearing_deg = 0;
        is_final = false;
    }
};

struct NavStatus {
    bool gps_fix = false;
    uint8_t gps_sats = 0;
    float gps_hdop = 99.9;
    bool ble_connected = false;
    bool wifi_connected = false;
    uint8_t battery_pct = 100;
    uint8_t current_turn = 0;
    uint8_t total_turns = 0;
    uint16_t dist_to_dest_m = 0;
    uint32_t eta_seconds = 0;
    TurnData next_turn;
    TurnData following_turn;

    NavStatus() {}
};