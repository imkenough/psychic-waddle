/**
 * @file RouteMapScreen.cpp
 * @brief Route map screen implementation
 */

#include "RouteMapScreen.h"
#include "geo/Position.h"
#include <math.h>
#include <vector>

// Static test route (same as simulator)
static std::vector<Position> testRoute;
static bool routeInitialized = false;

static void initTestRoute() {
    if (routeInitialized) return;
    
    double baseLat = 37.7749;
    double baseLon = -122.4194;
    const double offset = 0.0045;
    
    testRoute.emplace_back(baseLat + offset, baseLon - offset);  // NW
    testRoute.emplace_back(baseLat + offset, baseLon + offset);  // NE
    testRoute.emplace_back(baseLat - offset, baseLon + offset);  // SE
    testRoute.emplace_back(baseLat - offset, baseLon - offset);  // SW
    testRoute.emplace_back(baseLat + offset, baseLon - offset);  // Back to NW
    
    routeInitialized = true;
}

RouteMapScreen::RouteMapScreen(TFT_eSPI* tft) : UIScreen(tft) {}

RouteMapScreen::~RouteMapScreen() {
    if (mapSprite) {
        delete mapSprite;
        mapSprite = nullptr;
    }
}

void RouteMapScreen::init() {
    mapSprite = new TFT_eSprite(tft);
    mapSprite->createSprite(DISPLAY_WIDTH, DISPLAY_HEIGHT - 40);
    mapSprite->setColorDepth(16);
    initTestRoute();
    updateBounds();
}

void RouteMapScreen::onEnter() {
    updateBounds();
    // Full redraw will be handled by DisplayManager
}

void RouteMapScreen::updateBounds() {
    const auto& route = testRoute;
    
    if (route.empty()) {
        boundsSet = false;
        return;
    }
    
    minLat = maxLat = route[0].lat;
    minLon = maxLon = route[0].lon;
    
    for (const auto& p : route) {
        if (p.lat < minLat) minLat = p.lat;
        if (p.lat > maxLat) maxLat = p.lat;
        if (p.lon < minLon) minLon = p.lon;
        if (p.lon > maxLon) maxLon = p.lon;
    }
    
    // Add 10% padding
    double latPad = (maxLat - minLat) * 0.1;
    double lonPad = (maxLon - minLon) * 0.1;
    if (latPad < 0.0001) latPad = 0.0001;
    if (lonPad < 0.0001) lonPad = 0.0001;
    
    minLat -= latPad;
    maxLat += latPad;
    minLon -= lonPad;
    maxLon += lonPad;
    
    boundsSet = true;
}

void RouteMapScreen::latLonToScreen(double lat, double lon, int16_t& x, int16_t& y) {
    if (!boundsSet) {
        x = DISPLAY_WIDTH / 2;
        y = (DISPLAY_HEIGHT - 40) / 2;
        return;
    }
    
    float px = (float)((lon - minLon) / (maxLon - minLon));
    float py = (float)((lat - minLat) / (maxLat - minLat));
    
    x = (int16_t)(px * DISPLAY_WIDTH);
    y = (int16_t)((1.0f - py) * (DISPLAY_HEIGHT - 40));  // Flip Y (screen origin at top)
}

void RouteMapScreen::draw(uint32_t now, const PositionData& position, bool forceFullRedraw) {
    if (forceFullRedraw) {
        tft->fillScreen(TFT_BLACK);
        mapSprite->fillScreen(TFT_BLACK);
        
        // Draw route
        drawRoute();
        
        // Draw waypoints
        drawWaypoints();
        
        // Push map to screen
        mapSprite->pushSprite(0, 0);
        
        // Draw legend/status bar at bottom
        tft->fillRect(0, DISPLAY_HEIGHT - 40, DISPLAY_WIDTH, 40, TFT_NAVY);
        tft->drawFastHLine(0, DISPLAY_HEIGHT - 40, DISPLAY_WIDTH, TFT_DARKGREY);
        
        tft->setTextColor(TFT_WHITE, TFT_NAVY);
        tft->setTextSize(1);
        tft->setTextDatum(TL_DATUM);
        tft->drawString("Route Map", 10, DISPLAY_HEIGHT - 35);
        
        char buf[32];
        snprintf(buf, sizeof(buf), "%zu pts", testRoute.size());
        tft->setTextDatum(TR_DATUM);
        tft->drawString(buf, DISPLAY_WIDTH - 10, DISPLAY_HEIGHT - 35);
    }
    
    // Always draw current position (animated)
    drawPosition(position);
}

void RouteMapScreen::drawRoute() {
    const auto& route = testRoute;
    
    if (route.size() < 2) return;
    
    int16_t prevX, prevY;
    latLonToScreen(route[0].lat, route[0].lon, prevX, prevY);
    
    for (size_t i = 1; i < route.size(); i++) {
        int16_t x, y;
        latLonToScreen(route[i].lat, route[i].lon, x, y);
        mapSprite->drawLine(prevX, prevY, x, y, TFT_CYAN);
        prevX = x;
        prevY = y;
    }
}

void RouteMapScreen::drawWaypoints() {
    const auto& route = testRoute;
    // For v0.1, just show all waypoints - next waypoint is index 1
    uint32_t nextWp = 1;
    
    for (size_t i = 0; i < route.size(); i++) {
        int16_t x, y;
        latLonToScreen(route[i].lat, route[i].lon, x, y);
        
        if (i == nextWp) {
            // Next waypoint - larger, pulsing
            mapSprite->fillCircle(x, y, 8, TFT_YELLOW);
            mapSprite->drawCircle(x, y, 8, TFT_ORANGE);
            mapSprite->drawCircle(x, y, 9, TFT_ORANGE);
        } else if (i < nextWp) {
            // Passed waypoints - dim
            mapSprite->fillCircle(x, y, 4, TFT_DARKGREY);
        } else {
            // Upcoming waypoints
            mapSprite->fillCircle(x, y, 4, TFT_BLUE);
            mapSprite->drawCircle(x, y, 4, TFT_WHITE);
        }
    }
    
    // Start/end markers
    if (!route.empty()) {
        int16_t x, y;
        latLonToScreen(route[0].lat, route[0].lon, x, y);
        mapSprite->fillTriangle(x, y - 8, x - 6, y + 2, x + 6, y + 2, TFT_GREEN);
        
        latLonToScreen(route.back().lat, route.back().lon, x, y);
        mapSprite->fillCircle(x, y, 6, TFT_RED);
        mapSprite->drawCircle(x, y, 6, TFT_WHITE);
    }
}

void RouteMapScreen::drawPosition(const PositionData& position) {
    if (!position.hasFix || !position.valid) return;
    
    int16_t x, y;
    latLonToScreen(position.latitude, position.longitude, x, y);
    
    // Erase previous position (draw black circle slightly larger)
    static int16_t lastX = -1, lastY = -1;
    if (lastX >= 0 && (abs(x - lastX) > 1 || abs(y - lastY) > 1)) {
        mapSprite->fillCircle(lastX, lastY, 10, TFT_BLACK);
        // Redraw route segment if needed (simplified - just redraw nearby)
        // For v0.1, we'll accept slight trails
    }
    
    // Draw position marker (triangle pointing in heading direction)
    float headingRad = (position.heading - 90.0f) * GEO_DEG_TO_RAD;
    int16_t tx = x + (int16_t)(12 * cos(headingRad));
    int16_t ty = y + (int16_t)(12 * sin(headingRad));
    int16_t lx = x + (int16_t)(8 * cos(headingRad + 2.5));
    int16_t ly = y + (int16_t)(8 * sin(headingRad + 2.5));
    int16_t rx = x + (int16_t)(8 * cos(headingRad - 2.5));
    int16_t ry = y + (int16_t)(8 * sin(headingRad - 2.5));
    
    mapSprite->fillTriangle(tx, ty, lx, ly, rx, ry, TFT_GREEN);
    mapSprite->fillCircle(x, y, 4, TFT_GREEN);
    mapSprite->drawCircle(x, y, 6, TFT_WHITE);
    
    // Push updated map area
    mapSprite->pushSprite(0, 0);
    
    lastX = x;
    lastY = y;
}