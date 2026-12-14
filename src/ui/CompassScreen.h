/**
 * @file CompassScreen.h
 * @brief Main compass/bearing screen - Beeline Moto style
 * Large rotating compass ring with bearing arrow, distance, speed
 */

#pragma once

#include "UIScreen.h"
#include "geo/Position.h"

class CompassScreen : public UIScreen {
public:
    CompassScreen(TFT_eSPI* tft);
    ~CompassScreen();
    
    void init() override;
    void draw(uint32_t now, const PositionData& position, bool forceFullRedraw) override;
    void onEnter() override;
    void onExit() override;
    
private:
    // Compass geometry
    int16_t centerX, centerY;
    int16_t outerRadius;
    int16_t innerRadius;
    
    // Smoothed heading for animation
    float displayedHeading = 0.0f;
    float displayedBearing = 0.0f;
    
    // Last values for dirty rect optimization
    float lastHeading = -1.0f;
    float lastBearing = -1.0f;
    float lastDistance = -1.0f;
    float lastSpeed = -1.0f;
    bool lastOffRoute = false;
    bool lastHasFix = false;
    
    // Sprite for compass dial (to avoid flicker)
    TFT_eSprite* compassSprite = nullptr;
    TFT_eSprite* arrowSprite = nullptr;
    
    // Draw compass rose (static parts) into sprite
    void drawCompassRose();
    
    // Draw rotating elements
    void drawRotatingElements(float heading, float bearing, bool offRoute);
    
    // Draw data fields
    void drawDataFields(const PositionData& position, bool offRoute, uint32_t fixAge);
    
    // Draw off-route indicator
    void drawOffRouteWarning(float crossTrackDistance);
    
    // Cardinal direction markers
    static constexpr const char* CARDINALS[4] = {"N", "E", "S", "W"};
    static constexpr uint16_t CARDINAL_COLORS[4] = {TFT_RED, TFT_WHITE, TFT_WHITE, TFT_WHITE};
};