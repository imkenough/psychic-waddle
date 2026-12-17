/*
 * NavDisplay - ESP32-C3 SuperMini + ILI9341 Navigation Display
 * Milestone M3: Navigation Engine + WiFi + BLE + Display
 */

#define CURRENT_MILESTONE 3

#include <Arduino.h>
#include "config/Config.h"
#include "display/Display.h"
#include "navigation/NavTypes.h"
#include "navigation/NavEngine.h"
#include "navigation/Route.h"
#include "comm/BleService.h"
#include "comm/Protocol.h"
#include "comm/WifiManager.h"

// Global instances
Display display;
NavStatus current_status;
BleService ble;
WifiManager wifi;
NavEngine::Engine nav_engine;

// Serial command buffer
#define CMD_BUF_SIZE 128
char cmd_buf[CMD_BUF_SIZE];
uint8_t cmd_len = 0;

// Forward declarations
void handleCommand(const char* cmd);
void printHelp();
void cmdConfig(const char* args);
void cmdScreen(const char* args);
void cmdBrightness(const char* args);
void cmdWiFi(const char* args);
void cmdBLE(const char* args);
void cmdGPS(const char* args);
void cmdFactoryReset();
void simulateGPS(float lat, float lon);
void updateSimulatedNav();

// BLE callbacks
void onBleCommand(Protocol::CmdType type, JsonDocument& doc);
void onBleConnection(bool connected);

// WiFi callbacks
void onWifiRouteList(const char* routes[], uint8_t count);
void onWifiRouteLoad(const Protocol::RouteData& route);
void onWifiStatus(bool connected, const char* ip);

unsigned long last_nav_update = 0;
bool nav_sim_running = false;
float sim_lat = 40.7128f;
float sim_lon = -74.0060f;

// Global route for simulation
Route::RouteData sim_route;

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== NavDisplay M0 - Display Test ===");
    Serial.printf("Free heap: %d bytes\n", ESP.getFreeHeap());

    // Initialize config
    if (!Config::instance().begin()) {
        Serial.println("[ERROR] Config init failed!");
    }
    Config::instance().printTo(Serial);

    // Initialize display
    if (!display.begin()) {
        Serial.println("[ERROR] Display init failed!");
        while (1) delay(1000);
    }

    // Initialize BLE
    if (!ble.begin(Config::instance().get().comm.ble_name, onBleCommand, onBleConnection)) {
        Serial.println("[ERROR] BLE init failed!");
    } else {
        Serial.println("[BLE] Ready for connections");
    }

    // Initialize WiFi
    if (!wifi.begin(onWifiRouteList, onWifiRouteLoad, onWifiStatus)) {
        Serial.println("[ERROR] WiFi init failed!");
    } else {
        Serial.println("[WiFi] Ready");
    }

    // Initialize NavEngine
    NavEngine::Config nav_cfg;
    nav_cfg.warn_distance_m = Config::instance().get().nav.turn_warn_dist;
    nav_cfg.now_distance_m = Config::instance().get().nav.turn_now_dist;
    nav_cfg.metric_units = Config::instance().get().nav.metric_units;
    nav_cfg.auto_start = Config::instance().get().nav.auto_start_nav;
    nav_engine.begin(nav_cfg);
    
    // Set NavEngine callbacks
    nav_engine.onTurn([](const NavEngine::TurnInfo& turn, uint8_t warn_level) {
        // Update display turn info
        current_status.next_turn.distance_m = turn.distance_m;
        strlcpy(current_status.next_turn.direction, turn.direction, sizeof(current_status.next_turn.direction));
        strlcpy(current_status.next_turn.street_name, turn.street, sizeof(current_status.next_turn.street_name));
        current_status.next_turn.bearing_deg = turn.bearing;
        current_status.next_turn.is_final = turn.is_final;
        current_status.current_turn = turn.index + 1;
        current_status.total_turns = turn.total;
        current_status.dist_to_dest_m = turn.distance_to_dest_m;
        current_status.eta_seconds = turn.eta_seconds;
        
        // Update display
        if (display.currentScreen() == SCREEN_NAVIGATION) {
            display.updateNavigation(current_status);
        }
        
        // Send BLE update
        if (ble.isConnected()) {
            ble.sendTurnUpdate(current_status);
        }
    });
    
    nav_engine.onArrival([]() {
        Serial.println("[Main] Navigation ARRIVED!");
        current_status.next_turn.distance_m = 0;
        strlcpy(current_status.next_turn.direction, "arrive", sizeof(current_status.next_turn.direction));
        strlcpy(current_status.next_turn.street_name, "Destination", sizeof(current_status.next_turn.street_name));
        current_status.next_turn.is_final = true;
        if (display.currentScreen() == SCREEN_NAVIGATION) {
            display.updateNavigation(current_status);
        }
    });
    
    nav_engine.onOffRoute([](double distance) {
        Serial.printf("[Main] Off route: %.0fm\n", distance);
        // Could trigger recalculation here
    });
    
    nav_engine.onStateChange([](NavEngine::State old_state, NavEngine::State new_state) {
        if (new_state == NavEngine::STATE_ACTIVE) {
            display.showScreen(SCREEN_NAVIGATION);
        }
    });

    // Show boot screen
    display.showScreen(SCREEN_BOOT);

    Serial.println("\n=== NavDisplay M3 - Navigation Engine + WiFi + BLE + Display ===");
    Serial.println("Type 'help' for commands");
    Serial.print("> ");
}

void loop() {
    // Handle serial input
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (cmd_len > 0) {
                cmd_buf[cmd_len] = '\0';
                Serial.println();
                handleCommand(cmd_buf);
                cmd_len = 0;
            }
            Serial.print("> ");
        } else if (cmd_len < CMD_BUF_SIZE - 1) {
            cmd_buf[cmd_len++] = c;
            Serial.write(c); // echo
        }
    }

    // BLE loop (handles events)
    ble.loop();
    ble.checkPendingResponse();

    // WiFi loop
    wifi.loop();

    // NavEngine update (simulated GPS for testing)
    static unsigned long last_gps_update = 0;
    static int sim_point = 0;
    if (nav_sim_running && millis() - last_gps_update > 1000) {
        // Simulate moving along route
        if (sim_route.turn_count > 0 && sim_point < sim_route.turn_count) {
            // Move towards current turn
            const Route::Turn& t = sim_route.turns[sim_point];
            nav_engine.update(t.lat, t.lon, 5.0, 0, 8, true);
            sim_point++;
            if (sim_point >= sim_route.turn_count) sim_point = sim_route.turn_count - 1;
        }
        last_gps_update = millis();
    }

    // Update display status bar periodically (battery, etc)
    static unsigned long last_status_update = 0;
    if (millis() - last_status_update > 5000) {
        current_status.battery_pct = 100 - (millis() / 3600000) % 101; // fake drain
        current_status.ble_connected = ble.isConnected();
        current_status.wifi_connected = wifi.isConnected();
        if (display.currentScreen() == SCREEN_NAVIGATION) {
            display.updateStatusBar(current_status);
        }
        
        // Send battery via BLE
        if (ble.isConnected()) {
            ble.sendBattery(current_status.battery_pct);
        }
        
        last_status_update = millis();
    }

    delay(10);
}

void handleCommand(const char* cmd) {
    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "?") == 0) {
        printHelp();
    }
    else if (strncmp(cmd, "config", 6) == 0) {
        cmdConfig(cmd + 6);
    }
    else if (strncmp(cmd, "screen", 6) == 0) {
        cmdScreen(cmd + 6);
    }
    else if (strncmp(cmd, "bright", 6) == 0) {
        cmdBrightness(cmd + 6);
    }
    else if (strncmp(cmd, "wifi", 4) == 0) {
        cmdWiFi(cmd + 4);
    }
    else if (strcmp(cmd, "ble") == 0 || strncmp(cmd, "ble ", 4) == 0) {
        cmdBLE(cmd + 3);
    }
    else if (strncmp(cmd, "gps", 3) == 0) {
        cmdGPS(cmd + 3);
    }
    else if (strcmp(cmd, "reset") == 0 || strcmp(cmd, "factory") == 0) {
        cmdFactoryReset();
    }
    else if (strcmp(cmd, "bletest") == 0) {
        // Simulate phone sending a route via BLE
        JsonDocument doc;
        doc["cmd"] = "route";
        JsonObject data = doc["data"].to<JsonObject>();
        data["name"] = "Test Route";
        JsonArray turns = data["turns"].to<JsonArray>();
        
        JsonObject t1 = turns.add<JsonObject>();
        t1["lat"] = 40.7128; t1["lon"] = -74.0060;
        t1["dist"] = 500; t1["dir"] = "left"; t1["street"] = "Main St";
        
        JsonObject t2 = turns.add<JsonObject>();
        t2["lat"] = 40.7135; t2["lon"] = -74.0055;
        t2["dist"] = 300; t2["dir"] = "right"; t2["street"] = "2nd Ave";
        
        JsonObject t3 = turns.add<JsonObject>();
        t3["lat"] = 40.7140; t3["lon"] = -74.0050;
        t3["dist"] = 800; t3["dir"] = "straight"; t3["street"] = "Broadway";
        
        JsonObject t4 = turns.add<JsonObject>();
        t4["lat"] = 40.7145; t4["lon"] = -74.0045;
        t4["dist"] = 200; t4["dir"] = "uturn"; t4["street"] = "Park Rd";
        
        JsonObject t5 = turns.add<JsonObject>();
        t5["lat"] = 40.7150; t5["lon"] = -74.0040;
        t5["dist"] = 100; t5["dir"] = "left"; t5["street"] = "Elm St";
        
        String json;
        serializeJson(doc, json);
        Serial.printf("[Test] Sending route via BLE: %s\n", json.c_str());
        onBleCommand(Protocol::CMD_ROUTE, doc);
        
        // Also populate sim_route for simulation
        Route::parseJSON(json, sim_route);
        nav_engine.setRoute(sim_route);
    }
    else if (strcmp(cmd, "bletestrx") == 0) {
        // Test RX callback directly with a JSON string
        const char* test_json = "{\"cmd\":\"route\",\"data\":{\"name\":\"Direct Test\",\"turns\":[{\"lat\":40.7128,\"lon\":-74.0060,\"dist\":500,\"dir\":\"right\",\"street\":\"Test Ave\"}]}}";
        Serial.printf("[Test] Testing RX callback directly: %s\n", test_json);
        ble.testCommand(test_json);
    }
    else if (strcmp(cmd, "nav") == 0 || strncmp(cmd, "nav ", 4) == 0) {
        const char* args = cmd + 3;
        while (*args == ' ') args++;
        
        if (strcmp(args, "start") == 0 || strcmp(args, "") == 0) {
            if (sim_route.turn_count > 0) {
                nav_sim_running = true;
                nav_engine.setRoute(sim_route);
                nav_engine.start();
                display.showScreen(SCREEN_NAVIGATION);
                Serial.println("Navigation STARTED with NavEngine");
            } else {
                Serial.println("No route loaded! Use 'bletest' first.");
            }
        } else if (strcmp(args, "stop") == 0) {
            nav_engine.stop();
            nav_sim_running = false;
            display.showScreen(SCREEN_BOOT);
            Serial.println("Navigation STOPPED");
        } else if (strcmp(args, "next") == 0) {
            nav_engine.nextTurn();
        } else if (strcmp(args, "prev") == 0) {
            nav_engine.prevTurn();
        } else {
            // Toggle
            nav_sim_running = !nav_sim_running;
            if (nav_sim_running) {
                if (sim_route.turn_count > 0) {
                    nav_engine.setRoute(sim_route);
                    nav_engine.start();
                    display.showScreen(SCREEN_NAVIGATION);
                    Serial.println("Navigation STARTED with NavEngine");
                } else {
                    Serial.println("No route loaded! Use 'bletest' first.");
                    nav_sim_running = false;
                }
            } else {
                nav_engine.stop();
                display.showScreen(SCREEN_BOOT);
                Serial.println("Navigation STOPPED");
            }
        }
    }
    else if (strcmp(cmd, "heap") == 0) {
        Serial.printf("Free heap: %d bytes\n", ESP.getFreeHeap());
        Serial.printf("Min free heap: %d bytes\n", ESP.getMinFreeHeap());
    }
    else if (strcmp(cmd, "reboot") == 0) {
        ESP.restart();
    }
    else if (cmd[0] != '\0') {
        Serial.printf("Unknown command: %s\n", cmd);
        printHelp();
    }
}

void printHelp() {
    Serial.println("\n=== NavDisplay M3 Commands ===");
    Serial.println("  help          - Show this help");
    Serial.println("  config        - Show current config");
    Serial.println("  screen <id>   - Switch screen (0=boot, 1=conn, 2=nav, 3=list, 4=settings, 5=error)");
    Serial.println("  bright <0-255> - Set display brightness");
    Serial.println("  wifi <ssid> <pass> - Set WiFi credentials (station mode)");
    Serial.println("  wifi ap       - Enable AP mode");
    Serial.println("  wifi scan     - Scan for networks");
    Serial.println("  wifi status   - Show WiFi status");
    Serial.println("  wifi routes   - List stored routes");
    Serial.println("  wifi refresh  - Refresh route list");
    Serial.println("  ble <name>    - Set BLE device name");
    Serial.println("  bletest       - Send test route via BLE (simulate phone)");
    Serial.println("  bletestrx     - Test RX callback directly (debug)");
    Serial.println("  gps <lat> <lon> - Simulate GPS position");
    Serial.println("  nav           - Toggle navigation (NavEngine)");
    Serial.println("  nav start     - Start navigation");
    Serial.println("  nav stop      - Stop navigation");
    Serial.println("  nav next      - Next turn (manual)");
    Serial.println("  nav prev      - Previous turn (manual)");
    Serial.println("  heap          - Show memory info");
    Serial.println("  reset         - Factory reset config");
    Serial.println("  reboot        - Restart device");
    Serial.println();
}

void cmdConfig(const char* args) {
    Config::instance().printTo(Serial);
}

void cmdScreen(const char* args) {
    while (*args == ' ') args++;
    int screen_id = atoi(args);
    if (screen_id >= 0 && screen_id < SCREEN_COUNT) {
        display.showScreen((ScreenID)screen_id);
        Serial.printf("Switched to screen %d\n", screen_id);
    } else {
        Serial.printf("Invalid screen ID. Valid: 0-%d\n", SCREEN_COUNT - 1);
    }
}

void cmdBrightness(const char* args) {
    while (*args == ' ') args++;
    int level = atoi(args);
    if (level >= 0 && level <= 255) {
        display.setBrightness(level);
        Serial.printf("Brightness set to %d\n", level);
    } else {
        Serial.println("Brightness must be 0-255");
    }
}

void cmdWiFi(const char* args) {
    while (*args == ' ') args++;
    
    if (strcmp(args, "ap") == 0) {
        wifi.setAPMode(true);
        Serial.println("WiFi set to AP mode");
    } else if (strcmp(args, "scan") == 0) {
        wifi.scanNetworks();
    } else if (strcmp(args, "status") == 0) {
        Serial.printf("WiFi mode: %s\n", wifi.isAPMode() ? "AP" : "STA");
        Serial.printf("Connected: %s\n", wifi.isConnected() ? "YES" : "NO");
        Serial.printf("IP: %s\n", wifi.getIP());
    } else if (strcmp(args, "routes") == 0) {
        wifi.refreshRouteList();
        Serial.println("Route list refreshed");
    } else if (strcmp(args, "refresh") == 0) {
        wifi.refreshRouteList();
        Serial.println("Route list refreshed");
    } else {
        char ssid[32], pass[64];
        if (sscanf(args, "%31s %63s", ssid, pass) == 2) {
            if (wifi.connectToWiFi(ssid, pass)) {
                Serial.printf("Connecting to %s...\n", ssid);
            } else {
                Serial.println("Invalid SSID");
            }
        } else {
            Serial.println("Usage: wifi <ssid> <pass>  OR  wifi ap  OR  wifi scan  OR  wifi status  OR  wifi routes");
        }
    }
}

void cmdBLE(const char* args) {
    while (*args == ' ') args++;
    if (args[0]) {
        Config::instance().setBLEName(args);
        Serial.printf("BLE name set to: %s\n", args);
    } else {
        Serial.printf("Current BLE name: %s\n", Config::instance().get().comm.ble_name);
    }
}

void cmdGPS(const char* args) {
    while (*args == ' ') args++;
    float lat, lon;
    if (sscanf(args, "%f %f", &lat, &lon) == 2) {
        simulateGPS(lat, lon);
    } else {
        Serial.println("Usage: gps <lat> <lon>");
    }
}

void cmdFactoryReset() {
    Config::instance().factoryReset();
    Serial.println("Factory reset done. Reboot to apply.");
}

void simulateGPS(float lat, float lon) {
    sim_lat = lat;
    sim_lon = lon;
    current_status.gps_fix = true;
    current_status.gps_sats = 8;
    Serial.printf("Sim GPS: %.6f, %.6f\n", lat, lon);
}

void updateSimulatedNav() {
    // Simple simulation: count down distance to turn
    if (current_status.next_turn.distance_m > 10) {
        current_status.next_turn.distance_m -= random(5, 20);
    } else {
        // Turn completed, advance to next
        current_status.current_turn++;
        if (current_status.current_turn > current_status.total_turns) {
            current_status.current_turn = current_status.total_turns;
        }

        // Cycle through turn types
        const char* dirs[] = {"left", "right", "straight", "uturn"};
        uint8_t idx = current_status.current_turn % 4;
        strcpy(current_status.next_turn.direction, dirs[idx]);

        const char* streets[] = {"Main St", "2nd Ave", "Broadway", "Park Rd", "Elm St"};
        strcpy(current_status.next_turn.street_name, streets[idx % 5]);

        current_status.next_turn.distance_m = random(100, 500);
        current_status.next_turn.bearing_deg = (idx == 0) ? 270 : (idx == 1) ? 90 : (idx == 2) ? 0 : 180;

        current_status.dist_to_dest_m = (uint16_t)max(0L, (long)current_status.dist_to_dest_m - random(50, 150));
        current_status.eta_seconds = max(0, (int)current_status.eta_seconds - 2);
    }

    display.updateNavigation(current_status);
}

// BLE callbacks
void onBleCommand(Protocol::CmdType type, JsonDocument& doc) {
    Serial.printf("[Main] BLE command: %d\n", type);
    
    switch (type) {
        case Protocol::CMD_ROUTE: {
            // Parse route data
            Protocol::RouteData route;
            if (Protocol::parseRoute(doc["data"], route)) {
                Serial.printf("[Main] Route loaded: %s (%d turns)\n", route.name, route.turn_count);
                
                // Load first turn into nav status
                current_status.total_turns = route.turn_count;
                current_status.current_turn = 1;
                if (route.turn_count > 0) {
                    Protocol::RouteData::Turn& t = route.turns[0];
                    strlcpy(current_status.next_turn.direction, t.direction, sizeof(current_status.next_turn.direction));
                    strlcpy(current_status.next_turn.street_name, t.street, sizeof(current_status.next_turn.street_name));
                    current_status.next_turn.distance_m = t.distance_m;
                    current_status.next_turn.bearing_deg = 0; // Will be calculated from GPS
                }
                current_status.dist_to_dest_m = 0;
                for (int i = 0; i < route.turn_count; i++) {
                    current_status.dist_to_dest_m += route.turns[i].distance_m;
                }
                current_status.eta_seconds = current_status.dist_to_dest_m / 2; // rough estimate
                
                // Switch to navigation screen
                display.showScreen(SCREEN_NAVIGATION);
                current_status.gps_fix = true;
                current_status.gps_sats = 8;
                display.updateNavigation(current_status);
            }
            break;
        }
        
        case Protocol::CMD_NAV_START:
            Serial.println("[Main] Navigation START via BLE");
            nav_sim_running = true;
            display.showScreen(SCREEN_NAVIGATION);
            break;
            
        case Protocol::CMD_NAV_STOP:
            Serial.println("[Main] Navigation STOP via BLE");
            nav_sim_running = false;
            display.showScreen(SCREEN_BOOT);
            break;
            
        case Protocol::CMD_CONFIG: {
            const char* key = doc["key"];
            const char* val = doc["val"];
            if (key && val) {
                if (strcmp(key, Protocol::CFG_UNITS) == 0) {
                    Config::instance().setUnitsMetric(strcmp(val, "metric") == 0);
                } else if (strcmp(key, Protocol::CFG_BRIGHTNESS) == 0) {
                    display.setBrightness(atoi(val));
                } else if (strcmp(key, Protocol::CFG_BLE_NAME) == 0) {
                    Config::instance().setBLEName(val);
                    ble.setDeviceName(val);
                } else if (strcmp(key, Protocol::CFG_TURN_WARN) == 0) {
                    Config::instance().get().nav.turn_warn_dist = atoi(val);
                    Config::instance().save();
                } else if (strcmp(key, Protocol::CFG_TURN_NOW) == 0) {
                    Config::instance().get().nav.turn_now_dist = atoi(val);
                    Config::instance().save();
                } else if (strcmp(key, Protocol::CFG_AUTO_START) == 0) {
                    Config::instance().get().nav.auto_start_nav = strcmp(val, "true") == 0;
                    Config::instance().save();
                }
                Serial.printf("[Main] Config updated: %s = %s\n", key, val);
            }
            break;
        }
        
        default:
            break;
    }
}

void onBleConnection(bool connected) {
    current_status.ble_connected = connected;
    if (display.currentScreen() == SCREEN_NAVIGATION) {
        display.updateStatusBar(current_status);
    }
    Serial.printf("[Main] BLE %s\n", connected ? "connected" : "disconnected");
    
    if (!connected) {
        display.showScreen(SCREEN_CONNECTING);
    }
}

// WiFi callbacks
void onWifiRouteList(const char* routes[], uint8_t count) {
    Serial.printf("[Main] WiFi route list updated: %d routes\n", count);
    for (uint8_t i = 0; i < count; i++) {
        Serial.printf("  %d: %s\n", i, routes[i] ? routes[i] : "(null)");
    }
    // Update route list screen if visible
    if (display.currentScreen() == SCREEN_ROUTE_LIST) {
        display.showRouteList(routes, count, 0);
    }
}

void onWifiRouteLoad(const Protocol::RouteData& route) {
    Serial.printf("[Main] WiFi route loaded: %s (%d turns)\n", route.name, route.turn_count);
    
    // Load first turn into nav status
    current_status.total_turns = route.turn_count;
    current_status.current_turn = 1;
    if (route.turn_count > 0) {
        const Protocol::RouteData::Turn& t = route.turns[0];
        strlcpy(current_status.next_turn.direction, t.direction, sizeof(current_status.next_turn.direction));
        strlcpy(current_status.next_turn.street_name, t.street, sizeof(current_status.next_turn.street_name));
        current_status.next_turn.distance_m = t.distance_m;
        current_status.next_turn.bearing_deg = 0;
    }
    current_status.dist_to_dest_m = 0;
    for (int i = 0; i < route.turn_count; i++) {
        current_status.dist_to_dest_m += route.turns[i].distance_m;
    }
    current_status.eta_seconds = current_status.dist_to_dest_m / 2;
    
    // Switch to navigation screen
    display.showScreen(SCREEN_NAVIGATION);
    current_status.gps_fix = true;
    current_status.gps_sats = 8;
    display.updateNavigation(current_status);
}

void onWifiStatus(bool connected, const char* ip) {
    Serial.printf("[Main] WiFi %s: %s\n", connected ? "connected" : "disconnected", ip);
    current_status.wifi_connected = connected;
    if (display.currentScreen() == SCREEN_NAVIGATION) {
        display.updateStatusBar(current_status);
    }
}