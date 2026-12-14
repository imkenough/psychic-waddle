/**
 * @file NoRouteScreen.cpp
 * @brief No route screen implementation
 */

#include "NoRouteScreen.h"

NoRouteScreen::NoRouteScreen(TFT_eSPI* tft) : UIScreen(tft) {}

void NoRouteScreen::init() {}

void NoRouteScreen::onEnter() {
    // Full redraw handled by DisplayManager
}

void NoRouteScreen::draw(uint32_t now, const PositionData& position, bool forceFullRedraw) {
    if (forceFullRedraw) {
        tft->fillScreen(TFT_BLACK);
        
        // Icon area - draw a simple route icon
        int16_t cx = DISPLAY_WIDTH / 2;
        int16_t cy = DISPLAY_HEIGHT / 2 - 40;
        
        // Draw route-like icon
        tft->drawLine(cx - 30, cy + 20, cx - 10, cy - 10, TFT_DARKGREY);
        tft->drawLine(cx - 10, cy - 10, cx + 10, cy + 5, TFT_DARKGREY);
        tft->drawLine(cx + 10, cy + 5, cx + 30, cy - 15, TFT_DARKGREY);
        
        // Waypoint dots
        tft->fillCircle(cx - 30, cy + 20, 4, TFT_BLUE);
        tft->fillCircle(cx - 10, cy - 10, 4, TFT_BLUE);
        tft->fillCircle(cx + 10, cy + 5, 4, TFT_BLUE);
        tft->fillCircle(cx + 30, cy - 15, 4, TFT_RED);
        
        // Text
        tft->setTextColor(TFT_WHITE, TFT_BLACK);
        tft->setTextSize(2);
        tft->setTextDatum(TC_DATUM);
        tft->drawString("No Route Loaded", cx, cy + 50);
        
        tft->setTextSize(1);
        tft->setTextColor(TFT_YELLOW, TFT_BLACK);
        tft->drawString("Connect phone to upload", cx, cy + 80);
        tft->drawString("a route via BLE or WiFi", cx, cy + 95);
        
        // Instructions
        tft->setTextColor(TFT_DARKGREY, TFT_BLACK);
        tft->drawString("Short press: Next screen", cx, DISPLAY_HEIGHT - 40);
        tft->drawString("Long press: WiFi upload mode", cx, DISPLAY_HEIGHT - 25);
        
        // Simulator status (always show in test mode)
        tft->setTextColor(TFT_GREEN, TFT_BLACK);
        tft->drawString("SIMULATOR ACTIVE (test route)", cx, cy + 115);
    }
}