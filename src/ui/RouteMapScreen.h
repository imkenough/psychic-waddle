/**
 * @file RouteMapScreen.h
 * @brief Route overview map screen
 */

#pragma once

#include "UIScreen.h"
#include "geo/Position.h"

class RouteMapScreen : public UIScreen {
public:
    RouteMapScreen(TFT_eSPI* tft);
    ~RouteMapScreen();
    
    void init() override;
    void draw(uint32_t now, const PositionData& position, bool forceFullRedraw) override;
    void onEnter() override;
    
private:
    // Map bounds
    double minLat, maxLat, minLon, maxLon;
    bool boundsSet = false;
    
    // Sprite for map
    TFT_eSprite* mapSprite = nullptr;
    
    // Convert lat/lon to screen coordinates
    void latLonToScreen(double lat, double lon, int16_t& x, int16_t& y);
    
    // Draw route polyline
    void drawRoute();
    
    // Draw current position
    void drawPosition(const PositionData& position);
    
    // Draw waypoints
    void drawWaypoints();
    
    // Update map bounds from route
    void updateBounds();
};