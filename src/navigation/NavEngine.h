#pragma once

#include <Arduino.h>
#include "NavTypes.h"
#include "Route.h"

namespace NavEngine {

// Navigation state machine
enum State {
    STATE_IDLE = 0,        // No route loaded
    STATE_LOADED,          // Route loaded, waiting for GPS fix
    STATE_ACTIVE,          // Actively navigating
    STATE_ARRIVED,         // Destination reached
    STATE_OFF_ROUTE,       // Off route, recalculating
    STATE_PAUSED           // Navigation paused
};

// Turn warning thresholds (configurable)
struct Config {
    uint16_t warn_distance_m = 100;   // Early warning (yellow)
    uint16_t now_distance_m = 20;     // Turn now (red)
    uint16_t off_route_threshold_m = 50; // Off-route detection
    bool auto_start = true;           // Auto-start when GPS fix acquired
    bool metric_units = true;         // Metric vs imperial
};

// Turn info for display
struct TurnInfo {
    uint8_t index = 0;                // Current turn index (0-based)
    uint8_t total = 0;                // Total turns
    uint16_t distance_m = 0;          // Distance to turn
    uint16_t distance_to_dest_m = 0;  // Distance to destination
    uint32_t eta_seconds = 0;         // ETA to destination
    char direction[16] = "straight";  // left, right, straight, uturn, arrive
    char street[32] = "";             // Street name
    uint16_t bearing = 0;             // Bearing to turn
    bool is_final = false;            // Is arrival
    uint8_t warn_level = 0;           // 0=none, 1=warn, 2=now
};

// Navigation status (combines NavStatus with engine state)
struct Status {
    State state = STATE_IDLE;
    bool gps_fix = false;
    double gps_lat = 0, gps_lon = 0;
    uint8_t gps_sats = 0;
    float gps_speed = 0;          // m/s
    float gps_course = 0;         // degrees
    TurnInfo turn;
    uint32_t last_update_ms = 0;
    bool off_route = false;
    double off_route_distance = 0;
};

class Engine {
public:
    Engine();
    
    void begin(const Config& cfg);
    void setRoute(const Route::RouteData& route);
    void clearRoute();
    
    // Main update - call with GPS position
    void update(double lat, double lon, float speed, float course, uint8_t sats, bool fix);
    
    // Get current status
    const Status& getStatus() const { return _status; }
    
    // Manual control
    void start();
    void stop();
    void pause();
    void resume();
    void nextTurn();      // Manual advance (for testing)
    void prevTurn();      // Manual back (for testing)
    
    // Config
    void setConfig(const Config& cfg) { _config = cfg; }
    const Config& getConfig() const { return _config; }
    
    // Callbacks
    using TurnCallback = void(*)(const TurnInfo&, uint8_t warn_level);
    using ArrivalCallback = void(*)();
    using OffRouteCallback = void(*)(double distance_m);
    using StateChangeCallback = void(*)(State old_state, State new_state);
    
    void onTurn(TurnCallback cb) { _turn_cb = cb; }
    void onArrival(ArrivalCallback cb) { _arrival_cb = cb; }
    void onOffRoute(OffRouteCallback cb) { _off_route_cb = cb; }
    void onStateChange(StateChangeCallback cb) { _state_cb = cb; }

private:
    Config _config;
    Status _status;
    Route::RouteData _route;
    bool _initialized = false;
    
    TurnCallback _turn_cb = nullptr;
    ArrivalCallback _arrival_cb = nullptr;
    OffRouteCallback _off_route_cb = nullptr;
    StateChangeCallback _state_cb = nullptr;
    
    // Internal methods
    void setState(State new_state);
    void updateTurnInfo();
    void checkTurn(double lat, double lon);
    void checkArrival(double lat, double lon);
    void checkOffRoute(double lat, double lon);
    void advanceTurn();
    void recalculateTurnInfo();
};

} // namespace NavEngine