#include "NavEngine.h"
#include "Geo.h"
#include <math.h>

namespace NavEngine {

Engine::Engine() {}

void Engine::begin(const Config& cfg) {
    _config = cfg;
    _status.state = STATE_IDLE;
    _status.turn.index = 0;
    _status.turn.total = 0;
    _status.turn.distance_m = 0;
    _status.turn.distance_to_dest_m = 0;
    _status.turn.eta_seconds = 0;
    _status.turn.direction[0] = '\0';
    _status.turn.street[0] = '\0';
    _status.turn.bearing = 0;
    _status.turn.is_final = false;
    _status.turn.warn_level = 0;
    _status.gps_fix = false;
    _status.off_route = false;
    _initialized = true;
    Serial.println("[NavEngine] Initialized");
}

void Engine::setRoute(const Route::RouteData& route) {
    _route = route;
    _status.turn.total = route.turn_count;
    _status.turn.index = 0;
    _status.turn.distance_to_dest_m = route.total_distance_m;
    _status.turn.eta_seconds = route.estimated_time_s;
    _status.off_route = false;
    _status.off_route_distance = 0;
    
    if (route.turn_count > 0) {
        const Route::Turn& t = route.turns[0];
        _status.turn.distance_m = t.distance_m;
        strlcpy(_status.turn.direction, t.direction, sizeof(_status.turn.direction));
        strlcpy(_status.turn.street, t.street, sizeof(_status.turn.street));
        _status.turn.bearing = t.bearing;
        _status.turn.is_final = t.is_final;
    }
    
    if (_status.state == STATE_IDLE) {
        setState(STATE_LOADED);
    } else if (_status.state == STATE_ACTIVE) {
        // Recalculate current turn info
        recalculateTurnInfo();
    }
    
    Serial.printf("[NavEngine] Route set: %s (%d turns, %dm)\n", _route.name, _route.turn_count, _route.total_distance_m);
}

void Engine::clearRoute() {
    _route.clear();
    _status.turn.total = 0;
    _status.turn.index = 0;
    _status.turn.distance_m = 0;
    _status.turn.distance_to_dest_m = 0;
    _status.turn.eta_seconds = 0;
    _status.turn.direction[0] = '\0';
    _status.turn.street[0] = '\0';
    _status.turn.bearing = 0;
    _status.turn.is_final = false;
    _status.turn.warn_level = 0;
    _status.turn.index = 0;
    _status.off_route = false;
    _status.off_route_distance = 0;
    
    if (_status.state != STATE_IDLE) {
        setState(STATE_IDLE);
    }
}

void Engine::setState(State new_state) {
    if (_status.state == new_state) return;
    
    State old = _status.state;
    _status.state = new_state;
    
    Serial.printf("[NavEngine] State: %d -> %d\n", old, new_state);
    
    if (_state_cb) _state_cb(old, new_state);
    
    // Handle state-specific actions
    switch (new_state) {
        case STATE_ARRIVED:
            if (_arrival_cb) _arrival_cb();
            break;
        case STATE_OFF_ROUTE:
            if (_off_route_cb) _off_route_cb(_status.off_route_distance);
            break;
        default:
            break;
    }
}

void Engine::start() {
    if (_status.state == STATE_LOADED || _status.state == STATE_PAUSED) {
        if (_route.turn_count > 0) {
            setState(STATE_ACTIVE);
            _status.last_update_ms = millis();
            Serial.println("[NavEngine] Navigation started");
        }
    }
}

void Engine::stop() {
    if (_status.state == STATE_ACTIVE || _status.state == STATE_PAUSED || _status.state == STATE_OFF_ROUTE) {
        setState(STATE_LOADED);
        Serial.println("[NavEngine] Navigation stopped");
    }
}

void Engine::pause() {
    if (_status.state == STATE_ACTIVE) {
        setState(STATE_PAUSED);
        Serial.println("[NavEngine] Navigation paused");
    }
}

void Engine::resume() {
    if (_status.state == STATE_PAUSED) {
        setState(STATE_ACTIVE);
        _status.last_update_ms = millis();
        Serial.println("[NavEngine] Navigation resumed");
    }
}

void Engine::nextTurn() {
    if (_status.state == STATE_ACTIVE && _status.turn.index < _status.turn.total - 1) {
        _status.turn.index++;
        recalculateTurnInfo();
        Serial.printf("[NavEngine] Manual next turn: %d\n", _status.turn.index);
    }
}

void Engine::prevTurn() {
    if (_status.turn.index > 0) {
        _status.turn.index--;
        recalculateTurnInfo();
        Serial.printf("[NavEngine] Manual prev turn: %d\n", _status.turn.index);
    }
}

void Engine::update(double lat, double lon, float speed, float course, uint8_t sats, bool fix) {
    if (!_initialized) return;
    
    _status.gps_lat = lat;
    _status.gps_lon = lon;
    _status.gps_speed = speed;
    _status.gps_course = course;
    _status.gps_sats = sats;
    _status.gps_fix = fix;
    _status.last_update_ms = millis();
    
    // Auto-start if configured
    if (_config.auto_start && _status.state == STATE_LOADED && fix) {
        start();
    }
    
    if (_status.state != STATE_ACTIVE) return;
    
    // Update turn info
    checkTurn(lat, lon);
    checkArrival(lat, lon);
    checkOffRoute(lat, lon);
    updateTurnInfo();
}

void Engine::recalculateTurnInfo() {
    if (_status.turn.index >= _route.turn_count) return;
    
    const Route::Turn& t = _route.turns[_status.turn.index];
    _status.turn.index = _status.turn.index;
    _status.turn.total = _route.turn_count;
    strlcpy(_status.turn.direction, t.direction, sizeof(_status.turn.direction));
    strlcpy(_status.turn.street, t.street, sizeof(_status.turn.street));
    _status.turn.bearing = t.bearing;
    _status.turn.is_final = t.is_final;
    _status.turn.distance_m = t.distance_m;
    
    // Calculate distance to destination
    uint32_t dist = 0;
    for (int i = _status.turn.index; i < _route.turn_count; i++) {
        dist += _route.turns[i].distance_m;
    }
    _status.turn.distance_to_dest_m = dist;
    _status.turn.eta_seconds = dist / 5;  // Assume 5 m/s
    
    // Update warn level
    if (_status.turn.distance_m <= _config.now_distance_m) {
        _status.turn.warn_level = 2;  // Turn NOW (red)
    } else if (_status.turn.distance_m <= _config.warn_distance_m) {
        _status.turn.warn_level = 1;  // Warning (yellow)
    } else {
        _status.turn.warn_level = 0;  // Normal (green)
    }
}

void Engine::checkTurn(double lat, double lon) {
    if (_status.turn.index >= _route.turn_count) return;
    
    const Route::Turn& current_turn = _route.turns[_status.turn.index];
    double dist_to_turn = Geo::distance(lat, lon, current_turn.lat, current_turn.lon);
    
    _status.turn.distance_m = (uint16_t)dist_to_turn;
    
    // Update warn level
    if (dist_to_turn <= _config.now_distance_m) {
        if (_status.turn.warn_level != 2) {
            _status.turn.warn_level = 2;
            if (_turn_cb) _turn_cb(_status.turn, 2);
        }
    } else if (dist_to_turn <= _config.warn_distance_m) {
        if (_status.turn.warn_level != 1) {
            _status.turn.warn_level = 1;
            if (_turn_cb) _turn_cb(_status.turn, 1);
        }
    }
    
    // Check if we've passed the turn (within 10m and passed it)
    if (dist_to_turn < 10) {
        // Check if we're past the turn by comparing bearing
        double bearing_to_turn = Geo::bearing(_status.gps_lat, _status.gps_lon, current_turn.lat, current_turn.lon);
        double course_diff = fabs(_status.gps_course - current_turn.bearing);
        if (course_diff > 180) course_diff = 360 - course_diff;
        
        // If we're close and heading away from turn, we passed it
        if (dist_to_turn < 15 && course_diff > 90) {
            advanceTurn();
        }
    }
}

void Engine::advanceTurn() {
    if (_status.turn.index < _route.turn_count - 1) {
        _status.turn.index++;
        recalculateTurnInfo();
        
        if (_turn_cb) _turn_cb(_status.turn, _status.turn.warn_level);
        
        Serial.printf("[NavEngine] Turn advanced to %d/%d: %s on %s\n", 
            _status.turn.index + 1, _status.turn.total, 
            _status.turn.direction, _status.turn.street);
    } else {
        // Last turn completed - check for arrival
        checkArrival(_status.gps_lat, _status.gps_lon);
    }
}

void Engine::checkArrival(double lat, double lon) {
    if (_status.turn.index >= _route.turn_count - 1) {
        const Route::Turn& final_turn = _route.turns[_route.turn_count - 1];
        if (final_turn.is_final) {
            double dist = Geo::distance(lat, lon, final_turn.lat, final_turn.lon);
            if (dist < 20) {  // Within 20m of destination
                setState(STATE_ARRIVED);
                Serial.println("[NavEngine] ARRIVED at destination!");
            }
        }
    }
}

void Engine::checkOffRoute(double lat, double lon) {
    if (_status.turn.index >= _route.turn_count) return;
    
    // Simple off-route detection: distance to current turn bearing line
    // For now, just check if we're far from the expected turn
    const Route::Turn& current_turn = _route.turns[_status.turn.index];
    double dist_to_turn = Geo::distance(lat, lon, current_turn.lat, current_turn.lon);
    
    // If we're getting further from turn instead of closer, might be off route
    static double last_dist = 0;
    if (last_dist > 0 && dist_to_turn > last_dist + 50) {  // Getting further by 50m+
        _status.off_route_distance = dist_to_turn - last_dist;
        if (_status.off_route_distance > _config.off_route_threshold_m) {
            if (!_status.off_route) {
                _status.off_route = true;
                setState(STATE_OFF_ROUTE);
                Serial.printf("[NavEngine] OFF ROUTE: %.0fm from expected turn\n", _status.off_route_distance);
            }
        }
    }
    last_dist = dist_to_turn;
    
    // Clear off-route if we get back on track
    if (_status.off_route && dist_to_turn < _config.off_route_threshold_m) {
        _status.off_route = false;
        _status.off_route_distance = 0;
        if (_status.state == STATE_OFF_ROUTE) {
            setState(STATE_ACTIVE);
            Serial.println("[NavEngine] Back on route");
        }
    }
}

void Engine::updateTurnInfo() {
    if (_status.turn.index < _route.turn_count) {
        // Calculate distance to destination
        uint32_t dist = 0;
        for (int i = _status.turn.index; i < _route.turn_count; i++) {
            dist += _route.turns[i].distance_m;
        }
        _status.turn.distance_to_dest_m = dist;
        _status.turn.eta_seconds = dist / 5;  // Assume 5 m/s
    }
}

} // namespace NavEngine