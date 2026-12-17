#pragma once

#include <Arduino.h>
#include "NavTypes.h"

namespace Route {

// Maximum limits
static constexpr int MAX_TURNS = 50;
static constexpr int MAX_GPX_POINTS = 2000;  // For streaming parser buffer

// Turn with full metadata
struct Turn {
    double lat = 0;
    double lon = 0;
    uint16_t distance_m = 0;      // Distance from previous turn
    uint16_t distance_to_next = 0; // Distance to next turn
    char direction[16] = "straight"; // left, right, straight, uturn, arrive
    char street[32] = "";
    uint16_t bearing = 0;         // Absolute bearing of this turn
    bool is_final = false;
};

// Complete route structure
struct RouteData {
    char name[64] = "Unnamed Route";
    uint32_t created_ms = 0;
    uint16_t turn_count = 0;
    uint32_t total_distance_m = 0;
    uint32_t estimated_time_s = 0;
    Turn turns[MAX_TURNS];
    
    RouteData() {}
    void clear() {
        name[0] = '\0';
        created_ms = 0;
        turn_count = 0;
        total_distance_m = 0;
        estimated_time_s = 0;
        for (int i = 0; i < MAX_TURNS; i++) {
            turns[i] = Turn();
        }
    }
};

// Streaming GPX parser state
struct GpxParserState {
    enum State { IDLE, IN_TRK, IN_TRKSEG, IN_TRKPT } state = IDLE;
    double points[MAX_GPX_POINTS * 2];  // lat, lon pairs
    int point_count = 0;
    double prev_lat = 0, prev_lon = 0;
    bool has_prev = false;
    char current_tag[32];
    char attr_name[32];
    char attr_value[32];
    bool in_tag = false;
    bool in_attr = false;
    
    void reset() {
        state = IDLE;
        point_count = 0;
        has_prev = false;
    }
};

// Parse GPX from string (complete, not streaming)
// Returns number of turns extracted
int parseGPX(const String& gpx_content, RouteData& route);

// Parse JSON route (phone app format or direct)
// Returns true on success
bool parseJSON(const String& json_content, RouteData& route);

// Compute turn directions and distances from raw points
// Uses RDP simplification and turn angle detection
void computeTurns(RouteData& route, double simplify_epsilon = 5.0);

// Save route to JSON string
String toJSON(const RouteData& route);

// Load route from JSON string
bool fromJSON(const String& json, RouteData& route);

} // namespace Route