/**
 * @file Position.h
 * @brief Position and navigation data structures
 * Pure C++ - no Arduino dependencies for host unit testing
 */

#ifndef POSITION_H
#define POSITION_H

#include <cstdint>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Earth radius in meters
constexpr double EARTH_RADIUS_M = 6371000.0;

// Convert degrees to radians (avoid conflict with Arduino macros)
constexpr double GEO_DEG_TO_RAD = M_PI / 180.0;
constexpr double GEO_RAD_TO_DEG = 180.0 / M_PI;

struct Position {
    double lat = 0.0;      // Latitude in degrees
    double lon = 0.0;      // Longitude in degrees
    
    Position() = default;
    Position(double lat_, double lon_) : lat(lat_), lon(lon_) {}
    
    bool isValid() const {
        return lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0;
    }
    
    bool operator==(const Position& other) const {
        return lat == other.lat && lon == other.lon;
    }
};

struct NavigationData {
    Position currentPos;
    Position targetPos;
    Position nextWaypoint;
    float bearingToTarget = 0.0f;       // Degrees 0-360, true north
    float distanceToTarget = 0.0f;      // Meters
    float crossTrackDistance = 0.0f;    // Meters (positive = right of track)
    float heading = 0.0f;               // Current heading degrees 0-360
    float speed = 0.0f;                 // m/s
    uint32_t nextWaypointIndex = 0;
    uint32_t totalWaypoints = 0;
    float routeProgress = 0.0f;         // 0.0 to 1.0
    bool offRoute = false;
    bool hasValidFix = false;
    uint32_t lastFixAge = 0;            // ms since last position update
};

// Geo math functions (pure C++, no Arduino)
namespace Geo {

// Haversine distance between two positions in meters
inline double haversineDistance(const Position& a, const Position& b) {
    double lat1 = a.lat * GEO_DEG_TO_RAD;
    double lon1 = a.lon * GEO_DEG_TO_RAD;
    double lat2 = b.lat * GEO_DEG_TO_RAD;
    double lon2 = b.lon * GEO_DEG_TO_RAD;
    
    double dLat = lat2 - lat1;
    double dLon = lon2 - lon1;
    
    double sin_dLat = sin(dLat * 0.5);
    double sin_dLon = sin(dLon * 0.5);
    
    double h = sin_dLat * sin_dLat + cos(lat1) * cos(lat2) * sin_dLon * sin_dLon;
    return 2.0 * EARTH_RADIUS_M * asin(sqrt(h));
}

// Initial bearing from a to b in degrees (0-360, true north)
inline double bearing(const Position& a, const Position& b) {
    double lat1 = a.lat * GEO_DEG_TO_RAD;
    double lon1 = a.lon * GEO_DEG_TO_RAD;
    double lat2 = b.lat * GEO_DEG_TO_RAD;
    double lon2 = b.lon * GEO_DEG_TO_RAD;
    
    double dLon = lon2 - lon1;
    
    double y = sin(dLon) * cos(lat2);
    double x = cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dLon);
    
    double brng = atan2(y, x) * GEO_RAD_TO_DEG;
    if (brng < 0) brng += 360.0;
    return brng;
}

// Destination point given start, bearing (deg), distance (m)
inline Position destination(const Position& start, double bearingDeg, double distanceM) {
    double lat1 = start.lat * GEO_DEG_TO_RAD;
    double lon1 = start.lon * GEO_DEG_TO_RAD;
    double brng = bearingDeg * GEO_DEG_TO_RAD;
    double angularDist = distanceM / EARTH_RADIUS_M;
    
    double lat2 = asin(sin(lat1) * cos(angularDist) + 
                       cos(lat1) * sin(angularDist) * cos(brng));
    double lon2 = lon1 + atan2(sin(brng) * sin(angularDist) * cos(lat1),
                               cos(angularDist) - sin(lat1) * sin(lat2));
    
    return Position(lat2 * GEO_RAD_TO_DEG, lon2 * GEO_RAD_TO_DEG);
}

// Cross-track distance from point to great-circle path (start->end)
// Positive = right of track, negative = left
inline double crossTrackDistance(const Position& point, const Position& trackStart, const Position& trackEnd) {
    double d13 = haversineDistance(trackStart, point);
    double brng13 = bearing(trackStart, point);
    double brng12 = bearing(trackStart, trackEnd);
    
    double dxt = asin(sin(d13 / EARTH_RADIUS_M) * sin((brng13 - brng12) * GEO_DEG_TO_RAD)) * EARTH_RADIUS_M;
    return dxt;
}

// Along-track distance from start to closest point on track
inline double alongTrackDistance(const Position& point, const Position& trackStart, const Position& trackEnd) {
    double d13 = haversineDistance(trackStart, point);
    double dxt = crossTrackDistance(point, trackStart, trackEnd);
    
    double dat = acos(cos(d13 / EARTH_RADIUS_M) / cos(dxt / EARTH_RADIUS_M)) * EARTH_RADIUS_M;
    return dat;
}

// Normalize angle to 0-360
inline float normalizeAngle(float angle) {
    while (angle < 0) angle += 360.0f;
    while (angle >= 360.0f) angle -= 360.0f;
    return angle;
}

// Shortest angular difference (target - current), result in -180 to +180
inline float angleDiff(float target, float current) {
    float diff = target - current;
    while (diff <= -180.0f) diff += 360.0f;
    while (diff > 180.0f) diff -= 360.0f;
    return diff;
}

// Low-pass filter for angles with wrap handling
inline float angleLerp(float current, float target, float alpha) {
    float diff = angleDiff(target, current);
    return normalizeAngle(current + diff * alpha);
}

// Format distance for display
inline void formatDistance(float meters, char* buffer, size_t size, bool useMetric = true) {
    if (useMetric) {
        if (meters >= 1000.0f) {
            snprintf(buffer, size, "%.1f km", meters / 1000.0f);
        } else {
            snprintf(buffer, size, "%.0f m", meters);
        }
    } else {
        float miles = meters / 1609.344f;
        if (miles >= 1.0f) {
            snprintf(buffer, size, "%.1f mi", miles);
        } else {
            float feet = meters * 3.28084f;
            snprintf(buffer, size, "%.0f ft", feet);
        }
    }
}

// Format speed for display
inline void formatSpeed(float ms, char* buffer, size_t size, bool useMetric = true) {
    if (useMetric) {
        snprintf(buffer, size, "%.1f km/h", ms * 3.6f);
    } else {
        snprintf(buffer, size, "%.1f mph", ms * 2.23694f);
    }
}

// Cardinal direction from heading
inline const char* cardinalDirection(float heading) {
    static const char* dirs[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    int idx = (int)((heading + 22.5f) / 45.0f) % 8;
    return dirs[idx];
}

} // namespace Geo

#endif // POSITION_H