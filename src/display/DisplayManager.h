/**
 * @file DisplayManager.h
 * @brief Display management for ILI9341 via TFT_eSPI
 * Handles initialization, screen management, and drawing primitives
 */

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "config.h"
#include "geo/Position.h"

// Forward declarations
class UIScreen;

enum ScreenType {
    SCREEN_COMPASS = 0,      // Main compass/bearing screen
    SCREEN_ROUTE_MAP = 1,    // Route overview map
    SCREEN_STATUS = 2,       // Status/info screen
    SCREEN_NO_ROUTE = 3,     // No route loaded
    SCREEN_SPLASH = 4,       // Startup splash
    SCREEN_COUNT             // Total number of screens
};

struct PositionData {
    double latitude = 0.0;
    double longitude = 0.0;
    float heading = 0.0;        // Degrees 0-360, from phone
    float speed = 0.0;          // m/s
    float accuracy = 0.0;       // meters
    uint32_t timestamp = 0;     // milliseconds since boot
    bool valid = false;
    bool hasFix = false;
};

class DisplayManager {
public:
    DisplayManager();
    ~DisplayManager();
    
    // Initialize display hardware
    bool begin();
    
    // Set current screen
    void setScreen(ScreenType screen);
    
    // Cycle to next screen
    void cycleScreen();
    
    // Get current screen
    ScreenType getCurrentScreen() const { return currentScreen; }
    
    // Main update call - draws current screen with position data
    void update(uint32_t now, const PositionData& position);
    
    // Show a temporary message overlay
    void showMessage(const char* message, uint32_t durationMs = 2000);
    
    // Show splash screen
    void showSplashScreen();
    
    // Get TFT instance for direct drawing (advanced)
    TFT_eSPI* getTFT() { return &tft; }
    
    // Get display dimensions
    int16_t width() const { return DISPLAY_WIDTH; }
    int16_t height() const { return DISPLAY_HEIGHT; }
    
    // Force full redraw
    void requestFullRedraw() { fullRedrawRequested = true; }
    
    // Check if full redraw is requested
    bool isFullRedrawRequested() const { return fullRedrawRequested; }
    
    // Set full redraw flag (for screens to request)
    void setFullRedrawRequested(bool v) { fullRedrawRequested = v; }
    
private:
    TFT_eSPI tft;
    ScreenType currentScreen = SCREEN_SPLASH;
    ScreenType previousScreen = SCREEN_SPLASH;
    
    // Screen instances
    UIScreen* screens[SCREEN_COUNT] = {nullptr};
    
    // Message overlay
    char messageBuffer[64] = "";
    uint32_t messageEndTime = 0;
    bool messageActive = false;
    
    // Redraw optimization
    bool fullRedrawRequested = true;
    uint32_t lastRedrawTime = 0;
    
    // Initialize all screen objects
    void initScreens();
    
    // Draw current screen
    void drawCurrentScreen(uint32_t now, const PositionData& position);
    
    // Draw message overlay if active
    void drawMessageOverlay();
    
    // Cleanup screens
    void cleanupScreens();
};

#endif // DISPLAY_MANAGER_H