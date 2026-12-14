/**
 * @file CompassScreen.cpp
 * @brief Main compass screen implementation
 */

#include <Arduino.h>
#include "CompassScreen.h"
#include "../display/DisplayManager.h"
#include <math.h>

// Static member definitions (needed for ODR-use)
constexpr const char* CompassScreen::CARDINALS[4];
constexpr uint16_t CompassScreen::CARDINAL_COLORS[4];

CompassScreen::CompassScreen(TFT_eSPI* tft) : UIScreen(tft) {
    centerX = DISPLAY_WIDTH / 2;
    centerY = DISPLAY_HEIGHT / 2 - 20;  // Slightly higher to make room for data
    outerRadius = min(DISPLAY_WIDTH, DISPLAY_HEIGHT) / 2 - 10;
    innerRadius = outerRadius - 25;
}

CompassScreen::~CompassScreen() {
    if (compassSprite) {
        delete compassSprite;
        compassSprite = nullptr;
    }
    if (arrowSprite) {
        delete arrowSprite;
        arrowSprite = nullptr;
    }
}

void CompassScreen::init() {
    // Create sprites for anti-flicker drawing
    compassSprite = new TFT_eSprite(tft);
    compassSprite->createSprite(outerRadius * 2, outerRadius * 2);
    compassSprite->setColorDepth(16);
    
    arrowSprite = new TFT_eSprite(tft);
    arrowSprite->createSprite(80, 80);
    arrowSprite->setColorDepth(16);
    
    // Pre-draw static compass rose
    drawCompassRose();
    
    // Reset smoothing
    displayedHeading = 0.0f;
    displayedBearing = 0.0f;
    lastHeading = -1.0f;
    lastBearing = -1.0f;
}

void CompassScreen::onEnter() {
    // Request full redraw via DisplayManager (will be set by DisplayManager::setScreen)
}

void CompassScreen::onExit() {
    // Cleanup if needed
}

void CompassScreen::drawCompassRose() {
    compassSprite->fillScreen(TFT_BLACK);
    int16_t cx = outerRadius;
    int16_t cy = outerRadius;
    
    // Outer ring
    compassSprite->drawCircle(cx, cy, outerRadius, TFT_DARKGREY);
    compassSprite->drawCircle(cx, cy, outerRadius - 1, TFT_DARKGREY);
    
    // Inner ring
    compassSprite->drawCircle(cx, cy, innerRadius, TFT_DARKGREY);
    
    // Cardinal points (N, E, S, W)
    for (int i = 0; i < 4; i++) {
        float angle = i * 90.0f - 90.0f;  // 0 at top (North)
        float rad = angle * GEO_DEG_TO_RAD;
        
        int16_t xOuter = cx + (int16_t)(outerRadius * cos(rad));
        int16_t yOuter = cy + (int16_t)(outerRadius * sin(rad));
        int16_t xInner = cx + (int16_t)(innerRadius * cos(rad));
        int16_t yInner = cy + (int16_t)(innerRadius * sin(rad));
        
        // Tick marks
        compassSprite->drawLine(xInner, yInner, xOuter, yOuter, TFT_WHITE);
        
        // Labels
        int16_t labelRadius = outerRadius + 15;
        int16_t lx = cx + (int16_t)(labelRadius * cos(rad));
        int16_t ly = cy + (int16_t)(labelRadius * sin(rad));
        
        compassSprite->setTextColor(CARDINAL_COLORS[i], TFT_BLACK);
        compassSprite->setTextSize(2);
        compassSprite->setTextDatum(MC_DATUM);
        compassSprite->drawString(CARDINALS[i], lx, ly);
    }
    
    // Inter-cardinal points (NE, SE, SW, NW) - smaller ticks
    for (int i = 0; i < 4; i++) {
        float angle = i * 90.0f + 45.0f - 90.0f;
        float rad = angle * GEO_DEG_TO_RAD;
        
        int16_t xOuter = cx + (int16_t)(outerRadius * cos(rad));
        int16_t yOuter = cy + (int16_t)(outerRadius * sin(rad));
        int16_t xInner = cx + (int16_t)((innerRadius + 5) * cos(rad));
        int16_t yInner = cy + (int16_t)((innerRadius + 5) * sin(rad));
        
        compassSprite->drawLine(xInner, yInner, xOuter, yOuter, TFT_DARKGREY);
    }
    
    // Degree marks every 30 degrees
    for (int i = 0; i < 12; i++) {
        if (i % 3 == 0) continue;  // Skip cardinals
        float angle = i * 30.0f - 90.0f;
        float rad = angle * GEO_DEG_TO_RAD;
        
        int16_t xOuter = cx + (int16_t)(outerRadius * cos(rad));
        int16_t yOuter = cy + (int16_t)(outerRadius * sin(rad));
        int16_t xInner = cx + (int16_t)((outerRadius - 10) * cos(rad));
        int16_t yInner = cy + (int16_t)((outerRadius - 10) * sin(rad));
        
        compassSprite->drawLine(xInner, yInner, xOuter, yOuter, TFT_DARKGREY);
    }
    
    // Center dot
    compassSprite->fillCircle(cx, cy, 4, TFT_WHITE);
    compassSprite->fillCircle(cx, cy, 2, TFT_BLACK);
}

void CompassScreen::draw(uint32_t now, const PositionData& position, bool forceFullRedraw) {
    // Calculate navigation data
    NavigationData nav;
    nav.currentPos = Position(position.latitude, position.longitude);
    nav.heading = position.heading;
    nav.speed = position.speed;
    nav.hasValidFix = position.hasFix;
    nav.lastFixAge = (position.timestamp > 0) ? (millis() - position.timestamp) : 0;
    
    // Target waypoint - for v0.1/v0.2 use a fixed target from simulator
    // We'll use a static target position for now (first waypoint of test route)
    // In later versions this comes from route manager
    static Position defaultTarget(37.7749 + 0.0045, -122.4194 - 0.0045); // NW corner
    nav.targetPos = defaultTarget;
    
    if (nav.currentPos.isValid() && nav.targetPos.isValid()) {
        nav.bearingToTarget = Geo::bearing(nav.currentPos, nav.targetPos);
        nav.distanceToTarget = Geo::haversineDistance(nav.currentPos, nav.targetPos);
    } else {
        nav.bearingToTarget = 0;
        nav.distanceToTarget = 0;
    }
    
    // Smooth heading and bearing for display
    displayedHeading = Geo::angleLerp(displayedHeading, nav.heading, HEADING_FILTER_ALPHA);
    displayedBearing = Geo::angleLerp(displayedBearing, nav.bearingToTarget, HEADING_FILTER_ALPHA);
    
    // Check if we need to redraw rotating elements
    bool headingChanged = fabs(displayedHeading - lastHeading) > 0.5f;
    bool bearingChanged = fabs(displayedBearing - lastBearing) > 0.5f;
    bool distanceChanged = fabs(nav.distanceToTarget - lastDistance) > 1.0f;
    bool speedChanged = fabs(nav.speed - lastSpeed) > 0.1f;
    bool fixChanged = nav.hasValidFix != lastHasFix;
    bool offRouteChanged = nav.offRoute != lastOffRoute;
    
    if (forceFullRedraw || headingChanged || bearingChanged || distanceChanged || 
        speedChanged || fixChanged || offRouteChanged) {
        
        // Draw static compass rose to screen (only on full redraw)
        if (forceFullRedraw) {
            tft->fillScreen(TFT_BLACK);
            compassSprite->pushSprite(centerX - outerRadius, centerY - outerRadius);
        }
        
        // Draw rotating elements (needle, bearing arrow)
        drawRotatingElements(displayedHeading, displayedBearing, nav.offRoute);
        
        // Draw data fields
        drawDataFields(position, nav.offRoute, nav.lastFixAge);
        
        // Draw off-route warning if needed
        if (nav.offRoute) {
            drawOffRouteWarning(nav.crossTrackDistance);
        }
        
        // Update last values
        lastHeading = displayedHeading;
        lastBearing = displayedBearing;
        lastDistance = nav.distanceToTarget;
        lastSpeed = nav.speed;
        lastHasFix = nav.hasValidFix;
        lastOffRoute = nav.offRoute;
    }
}

void CompassScreen::drawRotatingElements(float heading, float bearing, bool offRoute) {
    // Clear arrow sprite
    arrowSprite->fillScreen(TFT_BLACK);
    
    int16_t cx = 40;  // Sprite center
    int16_t cy = 40;
    int16_t arrowLen = 35;
    
    // Draw heading needle (thin, white) - points to North
    // Heading is where we're facing, so needle rotates opposite to heading
    float headingRad = (heading - 90.0f) * GEO_DEG_TO_RAD;
    int16_t hx = cx + (int16_t)(arrowLen * cos(headingRad));
    int16_t hy = cy + (int16_t)(arrowLen * sin(headingRad));
    arrowSprite->drawLine(cx, cy, hx, hy, TFT_WHITE);
    arrowSprite->fillCircle(cx, cy, 3, TFT_WHITE);
    
    // Draw bearing arrow (thick, cyan) - points to target
    float bearingRad = (bearing - 90.0f) * GEO_DEG_TO_RAD;
    int16_t bx = cx + (int16_t)(arrowLen * cos(bearingRad));
    int16_t by = cy + (int16_t)(arrowLen * sin(bearingRad));
    
    // Arrow head
    int16_t hx1 = bx + (int16_t)(8 * cos(bearingRad + 2.5));
    int16_t hy1 = by + (int16_t)(8 * sin(bearingRad + 2.5));
    int16_t hx2 = bx + (int16_t)(8 * cos(bearingRad - 2.5));
    int16_t hy2 = by + (int16_t)(8 * sin(bearingRad - 2.5));
    
    arrowSprite->fillTriangle(bx, by, hx1, hy1, hx2, hy2, TFT_CYAN);
    arrowSprite->drawLine(cx, cy, bx, by, TFT_CYAN);
    arrowSprite->drawLine(cx, cy, bx, by, TFT_CYAN);  // Thicker
    
    // Center dot
    arrowSprite->fillCircle(cx, cy, 4, TFT_CYAN);
    arrowSprite->fillCircle(cx, cy, 2, TFT_BLACK);
    
    // Push arrow sprite to screen center
    arrowSprite->pushSprite(centerX - 40, centerY - 40, TFT_BLACK);
}

void CompassScreen::drawDataFields(const PositionData& position, bool offRoute, uint32_t fixAge) {
    char buffer[32];
    
    // Distance to target (large, top area)
    tft->setTextDatum(TC_DATUM);
    Geo::formatDistance(lastDistance, buffer, sizeof(buffer), true);
    tft->setTextColor(offRoute ? TFT_RED : TFT_CYAN, TFT_BLACK);
    tft->setTextSize(3);
    tft->drawString(buffer, centerX, centerY + outerRadius + 15);
    
    // Speed (bottom left)
    tft->setTextDatum(BL_DATUM);
    Geo::formatSpeed(lastSpeed, buffer, sizeof(buffer), true);
    tft->setTextColor(TFT_WHITE, TFT_BLACK);
    tft->setTextSize(2);
    tft->drawString(buffer, 10, DISPLAY_HEIGHT - 10);
    
    // Heading (bottom right) - numeric
    tft->setTextDatum(BR_DATUM);
    snprintf(buffer, sizeof(buffer), "%.0f° %s", lastHeading, Geo::cardinalDirection(lastHeading));
    tft->setTextColor(TFT_YELLOW, TFT_BLACK);
    tft->setTextSize(2);
    tft->drawString(buffer, DISPLAY_WIDTH - 10, DISPLAY_HEIGHT - 10);
    
    // Fix status (top right)
    tft->setTextDatum(TR_DATUM);
    tft->setTextSize(1);
    if (position.hasFix) {
        tft->setTextColor(TFT_GREEN, TFT_BLACK);
        tft->drawString("GPS OK", DISPLAY_WIDTH - 5, 5);
    } else {
        tft->setTextColor(TFT_RED, TFT_BLACK);
        tft->drawString("NO FIX", DISPLAY_WIDTH - 5, 5);
    }
    
    // Fix age
    if (position.hasFix && fixAge > 0) {
        tft->setTextDatum(TR_DATUM);
        tft->setTextSize(1);
        tft->setTextColor(TFT_DARKGREY, TFT_BLACK);
        snprintf(buffer, sizeof(buffer), "%lu s ago", fixAge / 1000);
        tft->drawString(buffer, DISPLAY_WIDTH - 5, 20);
    }
}

void CompassScreen::drawOffRouteWarning(float crossTrackDistance) {
    char buffer[32];
    
    // Warning banner at top
    tft->fillRect(0, 0, DISPLAY_WIDTH, 30, TFT_RED);
    tft->setTextColor(TFT_WHITE, TFT_RED);
    tft->setTextSize(2);
    tft->setTextDatum(TC_DATUM);
    tft->drawString("OFF ROUTE", DISPLAY_WIDTH / 2, 4);
    
    // Cross-track distance
    tft->setTextSize(1);
    Geo::formatDistance(fabs(crossTrackDistance), buffer, sizeof(buffer), true);
    snprintf(buffer, sizeof(buffer), "X-track: %s %s", buffer, crossTrackDistance > 0 ? "R" : "L");
    tft->drawString(buffer, DISPLAY_WIDTH / 2, 22);
}