/**
 * @file StatusScreen.cpp
 * @brief Status screen implementation
 */

#include "StatusScreen.h"
#include "geo/Position.h"

StatusScreen::StatusScreen(TFT_eSPI* tft) : UIScreen(tft) {}

void StatusScreen::init() {
    lastDrawTime = 0;
}

void StatusScreen::onEnter() {
    // Full redraw handled by DisplayManager
}

void StatusScreen::draw(uint32_t now, const PositionData& position, bool forceFullRedraw) {
    if (forceFullRedraw || now - lastDrawTime >= 1000) {
        tft->fillScreen(TFT_BLACK);
        
        // Title
        tft->setTextColor(TFT_CYAN, TFT_BLACK);
        tft->setTextSize(2);
        tft->setTextDatum(TC_DATUM);
        tft->drawString("STATUS", DISPLAY_WIDTH / 2, 10);
        
        tft->drawFastHLine(10, 35, DISPLAY_WIDTH - 20, TFT_DARKGREY);
        
        // System info
        tft->setTextColor(TFT_WHITE, TFT_BLACK);
        tft->setTextSize(1);
        tft->setTextDatum(TL_DATUM);
        
        int16_t y = 45;
        int16_t lineH = 20;
        char buf[64];
        
        // Firmware version
        snprintf(buf, sizeof(buf), "Firmware: v%s", FIRMWARE_VERSION);
        tft->drawString(buf, 10, y); y += lineH;
        
        // Free heap
        snprintf(buf, sizeof(buf), "Free Heap: %d bytes", ESP.getFreeHeap());
        tft->drawString(buf, 10, y); y += lineH;
        
        // Min free heap
        snprintf(buf, sizeof(buf), "Min Heap: %d bytes", ESP.getMinFreeHeap());
        tft->drawString(buf, 10, y); y += lineH;
        
        // Flash size
        snprintf(buf, sizeof(buf), "Flash: %d MB", ESP.getFlashChipSize() / (1024 * 1024));
        tft->drawString(buf, 10, y); y += lineH;
        
        // CPU freq
        snprintf(buf, sizeof(buf), "CPU: %d MHz", ESP.getCpuFreqMHz());
        tft->drawString(buf, 10, y); y += lineH;
        
        // Uptime
        snprintf(buf, sizeof(buf), "Uptime: %lu s", millis() / 1000);
        tft->drawString(buf, 10, y); y += lineH;
        
        // Display info
        snprintf(buf, sizeof(buf), "Display: %dx%d rot=%d", DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_ROTATION);
        tft->drawString(buf, 10, y); y += lineH;
        
        // Simulator status (static test data)
        snprintf(buf, sizeof(buf), "Simulator: RUNNING (test mode)");
        tft->drawString(buf, 10, y); y += lineH;
        
        // Static test route info
        snprintf(buf, sizeof(buf), "Route pts: 5 (test route)");
        tft->drawString(buf, 10, y); y += lineH;
        
        snprintf(buf, sizeof(buf), "Next WP: 1");
        tft->drawString(buf, 10, y); y += lineH;
        
        // Position data
        tft->drawFastHLine(10, y + 5, DISPLAY_WIDTH - 20, TFT_DARKGREY);
        y += 15;
        
        tft->setTextColor(TFT_YELLOW, TFT_BLACK);
        tft->drawString("Position Data:", 10, y); y += lineH;
        
        tft->setTextColor(TFT_WHITE, TFT_BLACK);
        if (position.hasFix) {
            snprintf(buf, sizeof(buf), "Lat: %.7f", position.latitude);
            tft->drawString(buf, 10, y); y += lineH;
            snprintf(buf, sizeof(buf), "Lon: %.7f", position.longitude);
            tft->drawString(buf, 10, y); y += lineH;
            snprintf(buf, sizeof(buf), "Heading: %.1f°", position.heading);
            tft->drawString(buf, 10, y); y += lineH;
            snprintf(buf, sizeof(buf), "Speed: %.1f m/s", position.speed);
            tft->drawString(buf, 10, y); y += lineH;
            snprintf(buf, sizeof(buf), "Accuracy: %.1f m", position.accuracy);
            tft->drawString(buf, 10, y); y += lineH;
            snprintf(buf, sizeof(buf), "Age: %lu ms", millis() - position.timestamp);
            tft->drawString(buf, 10, y); y += lineH;
        } else {
            tft->drawString("No GPS fix", 10, y); y += lineH;
        }
        
        // Buttons hint
        tft->setTextColor(TFT_DARKGREY, TFT_BLACK);
        tft->setTextDatum(BC_DATUM);
        tft->drawString("Short press: Cycle screens", DISPLAY_WIDTH / 2, DISPLAY_HEIGHT - 15);
        
        lastDrawTime = now;
    }
}