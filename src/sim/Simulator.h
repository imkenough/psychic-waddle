/**
 * @file Simulator.h
 * @brief Built-in simulator for testing without GPS/phone
 * Drives a rider along a hardcoded test route
 */

#pragma once

#include <Arduino.h>
#include <vector>
#include "geo/Position.h"
#include "display/DisplayManager.h"

class Simulator {
public:
    Simulator();
    
    void begin();
    void update(uint32_t now);
    
    // Get current simulated position data
    PositionData getPositionData() const { return currentPosition; }
    
    // Get route
    const std::vector<Position>& getRoute() const { return route; }
    
    // Get target waypoint
    Position getTargetWaypoint() const;
    
    // Get next waypoint index
    uint32_t getNextWaypointIndex() const { return nextWaypointIndex; }
    
    // Control
    void start() { running = true; }
    void stop() { running = false; }
    void toggle() { running = !running; }
    bool isRunning() const { return running; }
    
    // Set speed multiplier
    void setSpeedMultiplier(float mult) { speedMultiplier = mult; }
    
private:
    // Test route (simple loop around a block)
    std::vector<Position> route;
    uint32_t nextWaypointIndex = 0;
    
    // Simulation state
    bool running = false;
    float speedMultiplier = 1.0f;
    Position simPosition;
    float simHeading = 0.0f;
    float simSpeed = 0.0f;
    uint32_t lastUpdate = 0;
    
    // Current output position
    PositionData currentPosition;
    
    // Generate test route (square loop)
    void generateTestRoute();
    
    // Advance along route
    void advanceSimulation(uint32_t dtMs);
    
    // Calculate bearing to next waypoint
    float calculateBearingToNext() const;
    
    // Update position data struct
    void updatePositionData();
};