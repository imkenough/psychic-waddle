/**
 * @file UIScreen.cpp
 * @brief Base UI screen implementation
 */

#include "UIScreen.h"
#include <math.h>

void UIScreen::drawCenteredText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bgColor, uint8_t size) {
    tft->setTextColor(color, bgColor);
    tft->setTextSize(size);
    tft->setTextDatum(MC_DATUM);
    tft->drawString(text, x, y);
}

void UIScreen::drawRightAlignedText(const char* text, int16_t x, int16_t y, uint16_t color, uint16_t bgColor, uint8_t size) {
    tft->setTextColor(color, bgColor);
    tft->setTextSize(size);
    tft->setTextDatum(MR_DATUM);
    tft->drawString(text, x, y);
}

void UIScreen::drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, float progress, uint16_t fgColor, uint16_t bgColor) {
    // Clamp progress
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;
    
    // Background
    tft->fillRoundRect(x, y, w, h, h / 2, bgColor);
    tft->drawRoundRect(x, y, w, h, h / 2, TFT_DARKGREY);
    
    // Foreground
    int16_t fw = (int16_t)(w * progress);
    if (fw > 0) {
        tft->fillRoundRect(x, y, fw, h, h / 2, fgColor);
    }
}

void UIScreen::drawCardinalMarker(int16_t cx, int16_t cy, int16_t radius, float heading, const char* label, uint16_t color) {
    // Convert heading to radians (0 = North, clockwise)
    float rad = (heading - 90.0f) * DEG_TO_RAD; // Adjust for screen coordinates (0 at top)
    
    int16_t x = cx + (int16_t)(radius * cos(rad));
    int16_t y = cy + (int16_t)(radius * sin(rad));
    
    tft->setTextColor(color, TFT_BLACK);
    tft->setTextSize(1);
    tft->setTextDatum(MC_DATUM);
    tft->drawString(label, x, y);
}