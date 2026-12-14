/**
 * @file UIScreen.h
 * @brief Base class for all UI screens
 */

#ifndef UISCREEN_H
#define UISCREEN_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "config.h"
#include "../display/DisplayManager.h"

class UIScreen {
public:
    UIScreen(TFT_eSPI* tft) : tft(tft) {}
    virtual ~UIScreen() {}
    
    // Initialize screen (called once at startup)
    virtual void init() {}
    
    // Draw screen with current data
    // @param now Current time in milliseconds
    // @param position Current position data
    // @param forceFullRedraw If true, redraw everything from scratch
    virtual void draw(uint32_t now, const PositionData& position, bool forceFullRedraw) = 0;
    
    // Called when screen becomes active
    virtual void onEnter() {}
    
    // Called when screen becomes inactive
    virtual void onExit() {}
    
protected:
    TFT_eSPI* tft;
    
    // Helper drawing functions
    void drawCenteredText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bgColor, uint8_t size = 1);
    void drawRightAlignedText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bgColor, uint8_t size = 1);
    void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, float progress, uint16_t fgColor, uint16_t bgColor);
    void drawCardinalMarker(int16_t cx, int16_t cy, int16_t radius, float heading, const char* label, uint16_t color);
};

#endif // UISCREEN_H