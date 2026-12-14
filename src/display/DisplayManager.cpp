/**
 * @file DisplayManager.cpp
 * @brief Display management implementation
 */

#include <Arduino.h>
#include "DisplayManager.h"
#include "ui/CompassScreen.h"
#include "ui/RouteMapScreen.h"
#include "ui/StatusScreen.h"
#include "ui/NoRouteScreen.h"

DisplayManager::DisplayManager() {
    // Constructor - initialization in begin()
}

DisplayManager::~DisplayManager() {
    cleanupScreens();
}

bool DisplayManager::begin() {
    // Initialize TFT_eSPI
    tft.init();
    
    // Set rotation
    tft.setRotation(DISPLAY_ROTATION);
    
    // Set color order if needed
    // Note: TFT_eSPI handles RGB/BGR via build flags
    
    // Fill screen with black
    tft.fillScreen(TFT_BLACK);
    
    // Test display with color bars
    #if DEBUG_DISPLAY_INIT
    // Red bar
    tft.fillRect(0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT / 4, TFT_RED);
    delay(200);
    // Green bar
    tft.fillRect(0, DISPLAY_HEIGHT / 4, DISPLAY_WIDTH, DISPLAY_HEIGHT / 4, TFT_GREEN);
    delay(200);
    // Blue bar
    tft.fillRect(0, 2 * DISPLAY_HEIGHT / 4, DISPLAY_WIDTH, DISPLAY_HEIGHT / 4, TFT_BLUE);
    delay(200);
    // White bar
    tft.fillRect(0, 3 * DISPLAY_HEIGHT / 4, DISPLAY_WIDTH, DISPLAY_HEIGHT / 4, TFT_WHITE);
    delay(200);
    // Back to black
    tft.fillScreen(TFT_BLACK);
    #endif
    
    // Initialize screens
    initScreens();
    
    // Verify display is working by drawing text
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(10, 10);
    tft.println("MotoNav v" FIRMWARE_VERSION);
    tft.setCursor(10, 40);
    tft.printf("Display: %dx%d", DISPLAY_WIDTH, DISPLAY_HEIGHT);
    tft.setCursor(10, 70);
    tft.printf("Rotation: %d", DISPLAY_ROTATION);
    
    delay(500);
    
    return true;
}

void DisplayManager::initScreens() {
    screens[SCREEN_COMPASS] = new CompassScreen(&tft);
    screens[SCREEN_ROUTE_MAP] = new RouteMapScreen(&tft);
    screens[SCREEN_STATUS] = new StatusScreen(&tft);
    screens[SCREEN_NO_ROUTE] = new NoRouteScreen(&tft);
    // SCREEN_SPLASH doesn't need a persistent object
    
    // Initialize each screen
    for (int i = 0; i < SCREEN_COUNT; i++) {
        if (screens[i]) {
            screens[i]->init();
        }
    }
}

void DisplayManager::cleanupScreens() {
    for (int i = 0; i < SCREEN_COUNT; i++) {
        if (screens[i]) {
            delete screens[i];
            screens[i] = nullptr;
        }
    }
}

void DisplayManager::setScreen(ScreenType screen) {
    if (screen >= SCREEN_COUNT) return;
    
    previousScreen = currentScreen;
    currentScreen = screen;
    fullRedrawRequested = true;
}

void DisplayManager::cycleScreen() {
    ScreenType next = static_cast<ScreenType>((currentScreen + 1) % (SCREEN_COUNT - 1)); // Exclude splash
    if (next == SCREEN_SPLASH) next = SCREEN_COMPASS;
    setScreen(next);
}

void DisplayManager::update(uint32_t now, const PositionData& position) {
    // Handle message overlay timeout
    if (messageActive && now >= messageEndTime) {
        messageActive = false;
        fullRedrawRequested = true;
    }
    
    // Draw current screen
    drawCurrentScreen(now, position);
    
    // Draw message overlay if active
    drawMessageOverlay();
    
    lastRedrawTime = now;
}

void DisplayManager::drawCurrentScreen(uint32_t now, const PositionData& position) {
    // Splash screen is handled separately
    if (currentScreen == SCREEN_SPLASH) {
        showSplashScreen();
        return;
    }
    
    // Full redraw if requested or first time
    if (fullRedrawRequested) {
        tft.fillScreen(TFT_BLACK);
        fullRedrawRequested = false;
    }
    
    // Delegate to current screen
    if (screens[currentScreen]) {
        screens[currentScreen]->draw(now, position, fullRedrawRequested);
    }
}

void DisplayManager::showMessage(const char* message, uint32_t durationMs) {
    strncpy(messageBuffer, message, sizeof(messageBuffer) - 1);
    messageBuffer[sizeof(messageBuffer) - 1] = '\0';
    messageEndTime = millis() + durationMs;
    messageActive = true;
}

void DisplayManager::showSplashScreen() {
    tft.fillScreen(TFT_BLACK);
    
    // Centered logo/text
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextSize(3);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("MotoNav", DISPLAY_WIDTH / 2, DISPLAY_HEIGHT / 2 - 30);
    
    tft.setTextSize(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("Beeline Moto Style Navigator", DISPLAY_WIDTH / 2, DISPLAY_HEIGHT / 2 + 10);
    
    tft.setTextSize(1);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString("v" FIRMWARE_VERSION, DISPLAY_WIDTH / 2, DISPLAY_HEIGHT / 2 + 30);
    
    tft.setTextSize(1);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.drawString("ESP32-C3 + ILI9341", DISPLAY_WIDTH / 2, DISPLAY_HEIGHT / 2 + 50);
}

void DisplayManager::drawMessageOverlay() {
    if (!messageActive) return;
    
    // Semi-transparent overlay box
    int16_t boxWidth = DISPLAY_WIDTH - 40;
    int16_t boxHeight = 60;
    int16_t boxX = (DISPLAY_WIDTH - boxWidth) / 2;
    int16_t boxY = (DISPLAY_HEIGHT - boxHeight) / 2;
    
    // Draw rounded rect background
    tft.fillRoundRect(boxX, boxY, boxWidth, boxHeight, 8, TFT_NAVY);
    tft.drawRoundRect(boxX, boxY, boxWidth, boxHeight, 8, TFT_CYAN);
    
    // Draw message text
    tft.setTextColor(TFT_WHITE, TFT_NAVY);
    tft.setTextSize(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(messageBuffer, DISPLAY_WIDTH / 2, DISPLAY_HEIGHT / 2);
}