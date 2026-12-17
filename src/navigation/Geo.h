#pragma once

#include <Arduino.h>
#include <math.h>

namespace Geo {

// Earth radius in meters
static constexpr double EARTH_RADIUS = 6371000.0;
// Use Arduino's DEG_TO_RAD and RAD_TO_DEG macros

// Haversine distance between two points (meters)
inline double distance(double lat1, double lon1, double lat2, double lon2) {
    double dlat = (lat2 - lat1) * DEG_TO_RAD;
    double dlon = (lon2 - lon1) * DEG_TO_RAD;
    
    double a = sin(dlat * 0.5) * sin(dlat * 0.5) +
               cos(lat1 * DEG_TO_RAD) * cos(lat2 * DEG_TO_RAD) *
               sin(dlon * 0.5) * sin(dlon * 0.5);
    
    double c = 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
    return EARTH_RADIUS * c;
}

// Initial bearing from point 1 to point 2 (degrees, 0-359)
inline double bearing(double lat1, double lon1, double lat2, double lon2) {
    double dlon = (lon2 - lon1) * DEG_TO_RAD;
    
    double y = sin(dlon) * cos(lat2 * DEG_TO_RAD);
    double x = cos(lat1 * DEG_TO_RAD) * sin(lat2 * DEG_TO_RAD) -
               sin(lat1 * DEG_TO_RAD) * cos(lat2 * DEG_TO_RAD) * cos(dlon);
    
    double brng = atan2(y, x) * RAD_TO_DEG;
    if (brng < 0) brng += 360.0;
    return brng;
}

// Convert bearing to cardinal direction string
inline const char* bearingToDir(double brng) {
    if (brng >= 337.5 || brng < 22.5) return "N";
    if (brng >= 22.5 && brng < 67.5) return "NE";
    if (brng >= 67.5 && brng < 112.5) return "E";
    if (brng >= 112.5 && brng < 157.5) return "SE";
    if (brng >= 157.5 && brng < 202.5) return "S";
    if (brng >= 202.5 && brng < 247.5) return "SW";
    if (brng >= 247.5 && brng < 292.5) return "W";
    if (brng >= 292.5 && brng < 337.5) return "NW";
    return "N";
}

// Convert bearing to turn direction (for navigation)
inline const char* bearingToTurn(double brng) {
    // Relative to forward (0° = straight)
    // Normalize to -180 to +180
    if (brng > 180) brng -= 360;
    
    if (brng >= -22.5 && brng < 22.5) return "straight";
    if (brng >= 22.5 && brng < 67.5) return "slight_right";
    if (brng >= 67.5 && brng < 112.5) return "right";
    if (brng >= 112.5 && brng < 157.5) return "sharp_right";
    if (brng >= 157.5 || brng < -157.5) return "uturn";
    if (brng >= -157.5 && brng < -112.5) return "sharp_left";
    if (brng >= -112.5 && brng < -67.5) return "left";
    if (brng >= -67.5 && brng < -22.5) return "slight_left";
    return "straight";
}

// Simplified turn direction for Beeline-style display
inline const char* simplifyTurn(const char* turn) {
    if (strcmp(turn, "slight_right") == 0 || strcmp(turn, "right") == 0 || strcmp(turn, "sharp_right") == 0) return "right";
    if (strcmp(turn, "slight_left") == 0 || strcmp(turn, "left") == 0 || strcmp(turn, "sharp_left") == 0) return "left";
    if (strcmp(turn, "uturn") == 0) return "uturn";
    return "straight";
}

// Ramer-Douglas-Peucker simplification
// Points array: {lat1, lon1, lat2, lon2, ...}
// Returns number of points in simplified array (written back to same array)
inline int rdpSimplify(double* points, int num_points, double epsilon) {
    if (num_points <= 2) return num_points;
    
    // Find point with max distance from line (start to end)
    double max_dist = 0;
    int max_idx = 0;
    
    double lat1 = points[0];
    double lon1 = points[1];
    double lat2 = points[(num_points - 1) * 2];
    double lon2 = points[(num_points - 1) * 2 + 1];
    
    for (int i = 1; i < num_points - 1; i++) {
        double lat = points[i * 2];
        double lon = points[i * 2 + 1];
        
        // Distance from point to line segment
        double area = fabs((lon2 - lon1) * lat - (lat2 - lat1) * lon + lat2 * lon1 - lon2 * lat1);
        double len = sqrt((lat2 - lat1) * (lat2 - lat1) + (lon2 - lon1) * (lon2 - lon1));
        double dist = (len > 0) ? area / len : 0;
        
        if (dist > max_dist) {
            max_dist = dist;
            max_idx = i;
        }
    }
    
    if (max_dist > epsilon) {
        // Recursively simplify both segments
        int left_count = rdpSimplify(points, max_idx + 1, epsilon);
        int right_count = rdpSimplify(points + max_idx * 2, num_points - max_idx, epsilon);
        
        // Combine (avoid duplicating the pivot point)
        return left_count + right_count - 1;
    } else {
        // All points can be replaced by line segment
        points[2] = points[(num_points - 1) * 2];
        points[3] = points[(num_points - 1) * 2 + 1];
        return 2;
    }
}

// Compute turn angle between three points (degrees, -180 to +180)
inline double turnAngle(double lat1, double lon1, double lat2, double lon2, double lat3, double lon3) {
    double brng1 = bearing(lat1, lon1, lat2, lon2);
    double brng2 = bearing(lat2, lon2, lat3, lon3);
    
    double diff = brng2 - brng1;
    if (diff > 180) diff -= 360;
    if (diff < -180) diff += 360;
    
    return diff;
}

} // namespace Geo