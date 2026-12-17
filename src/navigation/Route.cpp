#include "Route.h"
#include "Geo.h"
#include <ArduinoJson.h>

namespace Route {

// Parse GPX content and extract turns
int parseGPX(const String& gpx_content, RouteData& route) {
    route.clear();
    strlcpy(route.name, "GPX Route", sizeof(route.name));
    route.created_ms = millis();
    
    // Simple string-based parsing (not full XML)
    // Find all <trkpt lat="..." lon="..."> elements
    int pos = 0;
    int point_count = 0;
    double points[2000];  // lat, lon pairs
    
    while (true) {
        int trkpt_start = gpx_content.indexOf("<trkpt", pos);
        if (trkpt_start < 0) break;
        
        int lat_start = gpx_content.indexOf("lat=\"", trkpt_start);
        int lon_start = gpx_content.indexOf("lon=\"", trkpt_start);
        if (lat_start < 0 || lon_start < 0) break;
        
        lat_start += 5;
        lon_start += 5;
        
        int lat_end = gpx_content.indexOf("\"", lat_start);
        int lon_end = gpx_content.indexOf("\"", lon_start);
        if (lat_end < 0 || lon_end < 0) break;
        
        double lat = gpx_content.substring(lat_start, lat_end).toDouble();
        double lon = gpx_content.substring(lon_start, lon_end).toDouble();
        
        if (point_count < 1000) {
            points[point_count * 2] = lat;
            points[point_count * 2 + 1] = lon;
            point_count++;
        }
        
        pos = trkpt_start + 6;
    }
    
    if (point_count < 2) return 0;
    
    // Simplify with RDP
    double simplified[2000];
    for (int i = 0; i < point_count * 2; i++) simplified[i] = points[i];
    int simple_count = Geo::rdpSimplify(simplified, point_count, 5.0);  // 5m epsilon
    
    // Compute turns from simplified points
    route.turn_count = 0;
    route.total_distance_m = 0;
    
    for (int i = 1; i < simple_count - 1 && route.turn_count < MAX_TURNS; i++) {
        double lat1 = simplified[(i - 1) * 2];
        double lon1 = simplified[(i - 1) * 2 + 1];
        double lat2 = simplified[i * 2];
        double lon2 = simplified[i * 2 + 1];
        double lat3 = simplified[(i + 1) * 2];
        double lon3 = simplified[(i + 1) * 2 + 1];
        
        // Distance from prev to this point
        double dist = Geo::distance(lat1, lon1, lat2, lon2);
        
        // Turn angle
        double angle = Geo::turnAngle(lat1, lon1, lat2, lon2, lat3, lon3);
        
        // Only create turn if significant angle change (>15 deg)
        if (fabs(angle) > 15.0) {
            Turn& t = route.turns[route.turn_count];
            t.lat = simplified[i * 2];
            t.lon = simplified[i * 2 + 1];
            t.distance_m = (uint16_t)dist;
            t.bearing = (uint16_t)Geo::bearing(simplified[(i - 1) * 2], simplified[(i - 1) * 2 + 1], 
                                                simplified[i * 2], simplified[i * 2 + 1]);
            
            // Determine turn direction
            const char* turn_dir = Geo::bearingToTurn(angle);
            const char* simple_dir = Geo::simplifyTurn(turn_dir);
            strlcpy(t.direction, simple_dir, sizeof(t.direction));
            
            snprintf(t.street, sizeof(t.street), "Turn %d", route.turn_count + 1);
            t.is_final = false;
            
            route.total_distance_m += t.distance_m;
            route.turn_count++;
        }
    }
    
    // Add final arrival point
    if (route.turn_count > 0 && route.turn_count < MAX_TURNS) {
        Turn& t = route.turns[route.turn_count];
        int last_idx = simple_count - 1;
        t.lat = simplified[last_idx * 2];
        t.lon = simplified[last_idx * 2 + 1];
        t.distance_m = 0;
        t.bearing = 0;
        strlcpy(t.direction, "arrive", sizeof(t.direction));
        strlcpy(t.street, "Destination", sizeof(t.street));
        t.is_final = true;
        route.turn_count++;
    }
    
    // Estimate time (assume 5 m/s average = 18 km/h)
    route.estimated_time_s = route.total_distance_m / 5;
    
    return route.turn_count;
}

// Parse JSON route (phone app format or direct)
bool parseJSON(const String& json_content, RouteData& route) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json_content);
    if (err) {
        Serial.printf("[Route] JSON parse error: %s\n", err.c_str());
        return false;
    }
    
    route.clear();
    
    // Check if it's our route format (has "cmd" and "data") or direct route format
    if (doc["cmd"] == "route" && doc["data"]) {
        return parseJSON(doc["data"].as<String>(), route);
    }
    
    // Direct route format
    const char* name = doc["name"];
    if (name) strlcpy(route.name, name, sizeof(route.name));
    else strlcpy(route.name, "Unnamed Route", sizeof(route.name));
    
    route.created_ms = millis();
    
    JsonArray turns = doc["turns"].as<JsonArray>();
    if (!turns) return false;
    
    route.turn_count = 0;
    route.total_distance_m = 0;
    
    for (JsonVariant turn : turns) {
        if (route.turn_count >= MAX_TURNS) break;
        
        Turn& t = route.turns[route.turn_count];
        t.lat = turn["lat"] | 0.0;
        t.lon = turn["lon"] | 0.0;
        t.distance_m = turn["dist"] | 0;
        
        const char* dir = turn["dir"];
        if (dir) strlcpy(t.direction, dir, sizeof(t.direction));
        else strlcpy(t.direction, "straight", sizeof(t.direction));
        
        const char* street = turn["street"];
        if (street) strlcpy(t.street, street, sizeof(t.street));
        else {
            snprintf(t.street, sizeof(t.street), "Turn %d", route.turn_count + 1);
        }
        
        t.bearing = turn["bearing"] | 0;
        t.is_final = (strcmp(t.direction, "arrive") == 0);
        
        route.total_distance_m += t.distance_m;
        route.turn_count++;
    }
    
    // Estimate time (assume 5 m/s average = 18 km/h)
    route.estimated_time_s = route.total_distance_m / 5;
    
    return route.turn_count > 0;
}

// Compute turns from raw points (used after RDP simplification)
void computeTurns(RouteData& route, double simplify_epsilon) {
    // This is called after points are already in turns array
    // Recompute distances and directions
    route.total_distance_m = 0;
    
    for (int i = 0; i < route.turn_count; i++) {
        route.total_distance_m += route.turns[i].distance_m;
    }
    
    route.estimated_time_s = route.total_distance_m / 5;
}

// Convert route to JSON string
String toJSON(const RouteData& route) {
    JsonDocument doc;
    doc["name"] = route.name;
    doc["created"] = route.created_ms;
    doc["total_distance"] = route.total_distance_m;
    doc["estimated_time"] = route.estimated_time_s;
    
    JsonArray turns = doc["turns"].to<JsonArray>();
    for (int i = 0; i < route.turn_count; i++) {
        const Turn& t = route.turns[i];
        JsonObject turn_obj = turns.add<JsonObject>();
        turn_obj["lat"] = t.lat;
        turn_obj["lon"] = t.lon;
        turn_obj["dist"] = t.distance_m;
        turn_obj["dir"] = t.direction;
        turn_obj["street"] = t.street;
        turn_obj["bearing"] = t.bearing;
        turn_obj["final"] = t.is_final;
    }
    
    String output;
    serializeJson(doc, output);
    return output;
}

// Load route from JSON string
bool fromJSON(const String& json, RouteData& route) {
    return parseJSON(json, route);
}

} // namespace Route