/**
 * @file Simulator.cpp
 * @brief Simulator implementation
 */

#include <Arduino.h>
#include "Simulator.h"
#include <math.h>

Simulator::Simulator() {
    generateTestRoute();
}

void Simulator::begin() {
    if (!route.empty()) {
        simPosition = route[0];
        nextWaypointIndex = 1;
        running = true;
        lastUpdate = millis();
        updatePositionData();
    }
}

void Simulator::generateTestRoute() {
    route.clear();
    
    // Base position (San Francisco area for testing)
    double baseLat = 37.7749;
    double baseLon = -122.4194;
    
    // Create a ~1km square loop
    // 0.009 degrees ~= 1km at this latitude
    const double offset = 0.0045;  // ~500m per side
    
    route.emplace_back(baseLat + offset, baseLon - offset);  // NW
    route.emplace_back(baseLat + offset, baseLon + offset);  // NE
    route.emplace_back(baseLat - offset, baseLon + offset);  // SE
    route.emplace_back(baseLat - offset, baseLon - offset);  // SW
    route.emplace_back(baseLat + offset, baseLon - offset);  // Back to NW (close loop)
}

Position Simulator::getTargetWaypoint() const {
    if (nextWaypointIndex < route.size()) {
        return route[nextWaypointIndex];
    }
    return route.empty() ? Position() : route.back();
}

void Simulator::update(uint32_t now) {
    if (!running || route.empty()) return;
    
    uint32_t dt = now - lastUpdate;
    if (dt == 0) return;
    
    lastUpdate = now;
    advanceSimulation(dt);
    updatePositionData();
}

void Simulator::advanceSimulation(uint32_t dtMs) {
    if (nextWaypointIndex >= route.size()) {
        // Loop back to start
        nextWaypointIndex = 1;
        simPosition = route[0];
    }
    
    Position target = route[nextWaypointIndex];
    float distanceToTarget = Geo::haversineDistance(simPosition, target);
    
    // Target speed (m/s)
    float targetSpeed = SIM_DEFAULT_SPEED_MS * speedMultiplier;
    simSpeed = targetSpeed;
    
    // Distance to travel this frame
    float travelDist = targetSpeed * (dtMs / 1000.0f);
    
    if (travelDist >= distanceToTarget) {
        // Reached waypoint
        simPosition = target;
        nextWaypointIndex++;
        
        if (nextWaypointIndex >= route.size()) {
            nextWaypointIndex = 1;
            simPosition = route[0];
        }
        
        // Calculate new heading toward next waypoint
        if (nextWaypointIndex < route.size()) {
            simHeading = Geo::bearing(simPosition, route[nextWaypointIndex]);
        }
    } else {
        // Move toward waypoint
        simHeading = Geo::bearing(simPosition, target);
        simPosition = Geo::destination(simPosition, simHeading, travelDist);
    }
    
    // Add some heading noise for realism
    simHeading += (random(-10, 10) / 100.0f);  // +/- 0.1 deg
    simHeading = Geo::normalizeAngle(simHeading);
}

void Simulator::updatePositionData() {
    currentPosition.latitude = simPosition.lat;
    currentPosition.longitude = simPosition.lon;
    currentPosition.heading = simHeading;
    currentPosition.speed = simSpeed;
    currentPosition.accuracy = 5.0f;  // Simulated GPS accuracy
    currentPosition.timestamp = millis();
    currentPosition.valid = true;
    currentPosition.hasFix = true;
}