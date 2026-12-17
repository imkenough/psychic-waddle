#include "Display.h"
#include <SPI.h>
#include <stdarg.h>

Display::Display() {}

Display::~Display() {
    delete _tft;
}

void Display::initPins() {
    // Pins are passed to Adafruit_ILI9341 constructor
    // No additional pinMode needed for hardware SPI
}

bool Display::begin() {
    // Initialize SPI with custom pins
    SPI.begin(TFT_SCLK, TFT_MISO, TFT_MOSI, TFT_CS);

    _tft = new Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST, TFT_MISO);

    _tft->begin(); // Returns void on ESP32 Arduino core
    delay(100);

    _tft->setRotation(Config::instance().get().display.rotation);
    _tft->fillScreen(ILI9341_BLACK);
    setBrightness(Config::instance().get().display.brightness);

    Serial.println("[Display] Initialized OK");
    return true;
}

void Display::clear(uint16_t color) {
    if (_tft) _tft->fillScreen(color);
}

void Display::setRotation(uint8_t r) {
    if (_tft) {
        _tft->setRotation(r & 3);
        Config::instance().get().display.rotation = r & 3;
        Config::instance().save();
    }
}

void Display::setBrightness(uint8_t level) {
    _brightness = level;
    // Note: ILI9341 LED is hardwired to 3.3V on this board
    // For PWM control, would need a transistor on TFT_LED pin
    Config::instance().get().display.brightness = level;
    Config::instance().save();
}

void Display::showScreen(ScreenID screen) {
    _current_screen = screen;
    clear(ILI9341_BLACK);

    switch (screen) {
        case SCREEN_BOOT:
            showBootScreen();
            break;
        case SCREEN_CONNECTING:
            showConnecting("BLE");
            break;
        case SCREEN_NAVIGATION:
            updateNavigation(_last_status);
            break;
        case SCREEN_ROUTE_LIST:
            showRouteList(nullptr, 0, 0);
            break;
        case SCREEN_SETTINGS:
            showSettings(Config::instance().get(), 0);
            break;
        case SCREEN_ERROR:
            showError("Error", "Unknown screen");
            break;
    }
}

void Display::updateNavigation(const NavStatus& status) {
    _last_status = status;
    if (_current_screen != SCREEN_NAVIGATION) {
        showScreen(SCREEN_NAVIGATION);
        return;
    }

    // Status bar (top)
    updateStatusBar(status);

    // Large turn arrow (center)
    updateTurnArrow(status.next_turn, status.next_turn.distance_m);

    // Distance to turn (large text below arrow)
    updateDistance(status.next_turn.distance_m, Config::instance().get().nav.metric_units);

    // Street name
    updateStreetName(status.next_turn.street_name);

    // Progress bar / turn count
    updateProgressBar(status.current_turn, status.total_turns);

    // Footer: distance to dest + ETA
    char footer_left[32], footer_right[32];
    if (Config::instance().get().nav.metric_units) {
        if (status.dist_to_dest_m >= 1000) {
            snprintf(footer_left, sizeof(footer_left), "%.1f km", status.dist_to_dest_m / 1000.0f);
        } else {
            snprintf(footer_left, sizeof(footer_left), "%d m", status.dist_to_dest_m);
        }
    } else {
        uint16_t dist_ft = status.dist_to_dest_m * 3.28084f;
        if (dist_ft >= 5280) {
            snprintf(footer_left, sizeof(footer_left), "%.1f mi", dist_ft / 5280.0f);
        } else {
            snprintf(footer_left, sizeof(footer_left), "%d ft", dist_ft);
        }
    }

    uint32_t hrs = status.eta_seconds / 3600;
    uint32_t mins = (status.eta_seconds % 3600) / 60;
    if (hrs > 0) {
        snprintf(footer_right, sizeof(footer_right), "%lu:%02lu hr", hrs, mins);
    } else {
        snprintf(footer_right, sizeof(footer_right), "%lu min", mins);
    }
    drawFooter(footer_left, footer_right);
}

void Display::updateTurnArrow(const TurnData& turn, uint16_t distance_m) {
    // Clear arrow area (center of screen, approx 120x120)
    fillRect(100, 50, 120, 120, ILI9341_BLACK);

    // Determine color based on distance
    uint16_t arrow_color = ILI9341_WHITE;
    if (distance_m <= Config::instance().get().nav.turn_now_dist) {
        arrow_color = ILI9341_RED;      // Turn NOW
    } else if (distance_m <= Config::instance().get().nav.turn_warn_dist) {
        arrow_color = ILI9341_YELLOW;   // Turn soon
    } else {
        arrow_color = ILI9341_GREEN;    // Straight ahead
    }

    // Draw large direction arrow at center (160, 110)
    drawDirectionArrow(160, 110, 50, turn.direction, arrow_color);

    // Draw bearing indicator small
    if (turn.bearing_deg > 0) {
        setTextColor(ILI9341_LIGHTGREY);
        setTextSize(1);
        setCursor(100, 175);
        printf("BRG %03d", turn.bearing_deg);
    }
}

void Display::updateDistance(uint16_t distance_m, bool metric) {
    char buf[16];
    if (metric) {
        if (distance_m >= 1000) {
            snprintf(buf, sizeof(buf), "%.1f km", distance_m / 1000.0f);
        } else {
            snprintf(buf, sizeof(buf), "%d m", distance_m);
        }
    } else {
        uint16_t dist_ft = distance_m * 3.28084f;
        if (dist_ft >= 5280) {
            snprintf(buf, sizeof(buf), "%.2f mi", dist_ft / 5280.0f);
        } else {
            snprintf(buf, sizeof(buf), "%d ft", dist_ft);
        }
    }

    // Large distance text below arrow
    setTextColor(ILI9341_WHITE);
    setTextSize(3);
    int16_t x = (width() - strlen(buf) * 18) / 2; // approximate
    setCursor(x, 180);
    print(buf);
}

void Display::updateStreetName(const char* name) {
    if (!name || !name[0]) return;

    setTextColor(ILI9341_CYAN);
    setTextSize(2);
    int16_t x = (width() - strlen(name) * 12) / 2;
    if (x < 10) x = 10;
    setCursor(x, 215);
    print(name);
}

void Display::updateStatusBar(const NavStatus& status) {
    // Top bar background
    fillRect(0, 0, width(), 30, ILI9341_NAVY);

    // Left: GPS status
    setTextColor(status.gps_fix ? ILI9341_GREEN : ILI9341_RED);
    setTextSize(1);
    setCursor(5, 8);
    print(status.gps_fix ? "GPS" : "NO GPS");
    setCursor(40, 8);
    printf("%d SAT", status.gps_sats);

    // Center: Device name / route name
    setTextColor(ILI9341_YELLOW);
    setCursor(100, 8);
    print("NAV");

    // Right: BLE + WiFi + Battery
    int16_t x = width() - 80;
    setTextColor(status.ble_connected ? ILI9341_BLUE : ILI9341_DARKGREY);
    setCursor(x, 8);
    print(status.ble_connected ? "BLE" : "---");
    x += 35;
    setTextColor(status.wifi_connected ? ILI9341_GREEN : ILI9341_DARKGREY);
    setCursor(x, 8);
    print(status.wifi_connected ? "WiFi" : "----");
    x += 40;
    setTextColor(ILI9341_WHITE);
    setCursor(x, 8);
    printf("%d%%", status.battery_pct);
}

void Display::updateProgressBar(uint8_t current, uint8_t total) {
    if (total == 0) return;

    int16_t bar_w = width() - 20;
    int16_t bar_h = 6;
    int16_t x = 10;
    int16_t y = height() - 40;

    // Background
    fillRect(x, y, bar_w, bar_h, ILI9341_DARKGREY);

    // Progress
    int16_t fill_w = (bar_w * current) / total;
    fillRect(x, y, fill_w, bar_h, ILI9341_BLUE);

    // Turn count text
    setTextColor(ILI9341_LIGHTGREY);
    setTextSize(1);
    setCursor(x, y - 12);
    printf("Turn %d of %d", current, total);
}

void Display::showConnecting(const char* mode) {
    drawHeader("CONNECTING", ILI9341_NAVY);
    setTextColor(ILI9341_WHITE);
    setTextSize(2);
    setCursor(40, 80);
    printf("Waiting for %s...", mode);
    setTextSize(1);
    setTextColor(ILI9341_LIGHTGREY);
    setCursor(20, 120);
    print("Open phone app and connect");
    drawFooter(Config::instance().get().comm.ble_name, "v0.1");
}

void Display::showRouteList(const char* routes[], uint8_t count, uint8_t selected) {
    drawHeader("ROUTES", ILI9341_NAVY);

    if (count == 0) {
        setTextColor(ILI9341_LIGHTGREY);
        setTextSize(2);
        setCursor(30, 100);
        print("No routes saved");
        setTextSize(1);
        setCursor(20, 130);
        print("Upload via WiFi or BLE");
    } else {
        setTextSize(2);
        for (uint8_t i = 0; i < count && i < 6; i++) {
            setCursor(20, 55 + i * 30);
            if (i == selected) {
                setTextColor(ILI9341_BLACK, ILI9341_WHITE);
                printf("> %s", routes[i] ? routes[i] : "Unnamed");
            } else {
                setTextColor(ILI9341_WHITE);
                printf("  %s", routes[i] ? routes[i] : "Unnamed");
            }
        }
    }
    drawFooter("UP/DOWN to select", "SELECT to load");
}

void Display::showSettings(const ConfigAppConfig& cfg, uint8_t selected_item) {
    drawHeader("SETTINGS", ILI9341_NAVY);

    const char* items[] = {
        "Units: Metric",
        "Brightness: 200",
        "BLE Name: NavDisplay",
        "WiFi: AP Mode",
        "Factory Reset"
    };
    // Update dynamic values
    static char item_buf[5][32];
    snprintf(item_buf[0], 32, "Units: %s", cfg.nav.metric_units ? "Metric" : "Imperial");
    snprintf(item_buf[1], 32, "Brightness: %d", cfg.display.brightness);
    snprintf(item_buf[2], 32, "BLE Name: %s", cfg.comm.ble_name);
    snprintf(item_buf[3], 32, "WiFi: %s", cfg.comm.wifi_ap_mode ? "AP Mode" : "Station");

    setTextSize(2);
    for (uint8_t i = 0; i < 5; i++) {
        setCursor(20, 55 + i * 30);
        if (i == selected_item) {
            setTextColor(ILI9341_BLACK, ILI9341_WHITE);
        } else {
            setTextColor(ILI9341_WHITE);
        }
        print(item_buf[i]);
    }
    drawFooter("UP/DOWN", "SELECT to edit");
}

void Display::showError(const char* title, const char* msg) {
    clear(ILI9341_DARKGREY);
    drawHeader(title, ILI9341_MAROON);

    setTextColor(ILI9341_WHITE);
    setTextSize(2);
    setCursor(20, 80);
    print(msg);

    setTextSize(1);
    setTextColor(ILI9341_YELLOW);
    setCursor(20, 130);
    print("Check serial for details");
    drawFooter("REBOOT to retry", "");
}

void Display::showBootScreen() {
    clear(ILI9341_BLACK);

    // Logo area
    fillRect(0, 0, width(), 60, ILI9341_NAVY);
    setTextColor(ILI9341_YELLOW);
    setTextSize(3);
    setCursor(30, 15);
    print("NavDisplay");

    // Divider
    drawFastHLine(10, 65, width() - 20, ILI9341_WHITE);

    // Status
    setTextColor(ILI9341_GREEN);
    setTextSize(2);
    setCursor(20, 85);
    print("System Ready");

    // Version
    setTextColor(ILI9341_CYAN);
    setTextSize(1);
    setCursor(20, 125);
    print("ESP32-C3 + ILI9341");
    setCursor(20, 145);
    print("M0 - Display Test");

    // Footer
    drawFooter("BLE: NavDisplay", "WiFi: NavDisplay-AP");

    Serial.println("[Display] Boot screen shown");
}

// Low-level drawing passthroughs
void Display::drawHeader(const char* title, uint16_t bg_color) {
    fillRect(0, 0, width(), 30, bg_color);
    setTextColor(ILI9341_YELLOW);
    setTextSize(2);
    setCursor(15, 5);
    print(title);
}

void Display::drawFooter(const char* left, const char* right, uint16_t bg_color) {
    int16_t y = height() - 25;
    fillRect(0, y, width(), 25, bg_color);
    setTextColor(ILI9341_LIGHTGREY);
    setTextSize(1);
    if (left) {
        setCursor(10, y + 6);
        print(left);
    }
    if (right && right[0]) {
        int16_t x = width() - strlen(right) * 6 - 10;
        setCursor(x, y + 6);
        print(right);
    }
}

void Display::drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    if (_tft) _tft->drawFastHLine(x, y, w, color);
}

void Display::drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    if (_tft) _tft->drawFastVLine(x, y, h, color);
}

void Display::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (_tft) _tft->fillRect(x, y, w, h, color);
}

void Display::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (_tft) _tft->drawRect(x, y, w, h, color);
}

void Display::drawCircle(int16_t x, int16_t y, int16_t r, uint16_t color) {
    if (_tft) _tft->drawCircle(x, y, r, color);
}

void Display::fillCircle(int16_t x, int16_t y, int16_t r, uint16_t color) {
    if (_tft) _tft->fillCircle(x, y, r, color);
}

void Display::drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (_tft) _tft->drawTriangle(x0, y0, x1, y1, x2, y2, color);
}

void Display::fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (_tft) _tft->fillTriangle(x0, y0, x1, y1, x2, y2, color);
}

void Display::setCursor(int16_t x, int16_t y) {
    if (_tft) _tft->setCursor(x, y);
}

void Display::setTextColor(uint16_t color, uint16_t bg) {
    if (_tft) _tft->setTextColor(color, bg);
}

void Display::setTextSize(uint8_t size) {
    if (_tft) _tft->setTextSize(size);
}

void Display::print(const char* str) {
    if (_tft && str) _tft->print(str);
}

void Display::println(const char* str) {
    if (_tft && str) _tft->println(str);
}

void Display::printf(const char* fmt, ...) {
    if (!_tft || !fmt) return;
    char buf[128];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    _tft->print(buf);
}

int16_t Display::getCursorX() const {
    return _tft ? _tft->getCursorX() : 0;
}

int16_t Display::getCursorY() const {
    return _tft ? _tft->getCursorY() : 0;
}

// Arrow drawing - Beeline style
void Display::drawDirectionArrow(int16_t cx, int16_t cy, uint16_t size, const char* dir, uint16_t color) {
    if (!dir) return;

    float angle = 0;
    bool is_turn = false;

    if (strcmp(dir, "left") == 0) { angle = 270; is_turn = true; }
    else if (strcmp(dir, "right") == 0) { angle = 90; is_turn = true; }
    else if (strcmp(dir, "straight") == 0) { angle = 0; }
    else if (strcmp(dir, "uturn") == 0) { angle = 180; is_turn = true; }
    else if (strcmp(dir, "arrive") == 0) { angle = 0; is_turn = false; }
    else { angle = 0; } // default straight

    // Draw arrow shaft (for straight) or turn arrow
    if (is_turn) {
        // Curved turn arrow - approximate with triangle + arc
        // Draw triangle pointing in turn direction
        int16_t tip_x = cx + cos((angle - 90) * DEG_TO_RAD) * size;
        int16_t tip_y = cy + sin((angle - 90) * DEG_TO_RAD) * size;
        int16_t base1_x = cx + cos((angle - 90 + 135) * DEG_TO_RAD) * (size * 0.6);
        int16_t base1_y = cy + sin((angle - 90 + 135) * DEG_TO_RAD) * (size * 0.6);
        int16_t base2_x = cx + cos((angle - 90 - 135) * DEG_TO_RAD) * (size * 0.6);
        int16_t base2_y = cy + sin((angle - 90 - 135) * DEG_TO_RAD) * (size * 0.6);

        fillTriangle(tip_x, tip_y, base1_x, base1_y, base2_x, base2_y, color);

        // Draw arc indicator
        for (int i = 0; i < 3; i++) {
            drawCircle(cx, cy, size + 10 + i * 8, color);
        }
    } else {
        // Straight arrow (up = North/forward)
        int16_t tip_x = cx;
        int16_t tip_y = cy - size;
        int16_t base1_x = cx - size * 0.6;
        int16_t base1_y = cy + size * 0.4;
        int16_t base2_x = cx + size * 0.6;
        int16_t base2_y = cy + size * 0.4;

        fillTriangle(tip_x, tip_y, base1_x, base1_y, base2_x, base2_y, color);

        // Shaft
        fillRect(cx - 4, cy - size, 8, size * 0.8, color);
    }
}

void Display::drawCompassRose(int16_t cx, int16_t cy, uint16_t radius, uint16_t heading, uint16_t color) {
    // Cardinal points
    const char* dirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int i = 0; i < 8; i++) {
        float angle = (i * 45.0f - 90) * DEG_TO_RAD;
        int16_t x = cx + cos(angle) * (radius + 5);
        int16_t y = cy + sin(angle) * (radius + 5);
        setTextColor(color);
        setTextSize(1);
        setCursor(x - 6, y - 4);
        print(dirs[i]);
    }

    // Heading indicator (red triangle)
    float h_angle = (heading - 90) * DEG_TO_RAD;
    int16_t hx = cx + cos(h_angle) * radius;
    int16_t hy = cy + sin(h_angle) * radius;
    int16_t b1x = cx + cos(h_angle + 2.5) * (radius * 0.3);
    int16_t b1y = cy + sin(h_angle + 2.5) * (radius * 0.3);
    int16_t b2x = cx + cos(h_angle - 2.5) * (radius * 0.3);
    int16_t b2y = cy + sin(h_angle - 2.5) * (radius * 0.3);
    fillTriangle(hx, hy, b1x, b1y, b2x, b2y, ILI9341_RED);
}