#pragma once

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "config/Config.h"
#include "navigation/NavTypes.h"

enum ScreenID {
    SCREEN_BOOT = 0,
    SCREEN_CONNECTING,
    SCREEN_NAVIGATION,
    SCREEN_ROUTE_LIST,
    SCREEN_SETTINGS,
    SCREEN_ERROR,
    SCREEN_COUNT
};

class Display {
public:
    Display();
    ~Display();

    bool begin();
    void clear(uint16_t color = ILI9341_BLACK);
    void setRotation(uint8_t r);
    void setBrightness(uint8_t level); // 0-255

    // Screen management
    void showScreen(ScreenID screen);
    ScreenID currentScreen() const { return _current_screen; }

    // Navigation screen updates
    void updateNavigation(const NavStatus& status);
    void updateTurnArrow(const TurnData& turn, uint16_t distance_m);
    void updateDistance(uint16_t distance_m, bool metric);
    void updateStreetName(const char* name);
    void updateStatusBar(const NavStatus& status);
    void updateProgressBar(uint8_t current, uint8_t total);

    // Other screens
    void showConnecting(const char* mode); // "BLE" or "WiFi"
    void showRouteList(const char* routes[], uint8_t count, uint8_t selected);
    void showSettings(const ConfigAppConfig& cfg, uint8_t selected_item);
    void showError(const char* title, const char* msg);
    void showBootScreen();

    // Low-level drawing helpers
    void drawHeader(const char* title, uint16_t bg_color = ILI9341_NAVY);
    void drawFooter(const char* left, const char* right, uint16_t bg_color = ILI9341_NAVY);
    void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color);
    void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color);
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    void drawCircle(int16_t x, int16_t y, int16_t r, uint16_t color);
    void fillCircle(int16_t x, int16_t y, int16_t r, uint16_t color);
    void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);
    void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);
    void setCursor(int16_t x, int16_t y);
    void setTextColor(uint16_t color, uint16_t bg = ILI9341_BLACK);
    void setTextSize(uint8_t size);
    void print(const char* str);
    void println(const char* str);
    void printf(const char* fmt, ...);
    int16_t getCursorX() const;
    int16_t getCursorY() const;
    uint16_t width() const { return _tft ? _tft->width() : 320; }
    uint16_t height() const { return _tft ? _tft->height() : 240; }

    // Arrow drawing (Beeline style)
    void drawLargeArrow(int16_t cx, int16_t cy, uint16_t size, const char* direction, uint16_t color = ILI9341_WHITE, uint16_t bg = ILI9341_BLACK);
    void drawCompassRose(int16_t cx, int16_t cy, uint16_t radius, uint16_t heading, uint16_t color = ILI9341_WHITE);

private:
    Adafruit_ILI9341* _tft = nullptr;
    ScreenID _current_screen = SCREEN_BOOT;
    NavStatus _last_status;
    uint8_t _brightness = 200;

    // Pin definitions from pinss.txt
    static constexpr int8_t TFT_CS = 10;
    static constexpr int8_t TFT_DC = 7;
    static constexpr int8_t TFT_RST = 20;
    static constexpr int8_t TFT_MOSI = 6;
    static constexpr int8_t TFT_SCLK = 4;
    static constexpr int8_t TFT_MISO = 5;

    void initPins();
    void drawArrowHead(int16_t cx, int16_t cy, uint16_t size, float angle_deg, uint16_t color);
    void drawDirectionArrow(int16_t cx, int16_t cy, uint16_t size, const char* dir, uint16_t color);
};