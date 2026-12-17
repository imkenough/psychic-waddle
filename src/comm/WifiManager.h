#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <SPIFFS.h>
#include "config/Config.h"
#include "navigation/NavTypes.h"
#include "comm/Protocol.h"

class WifiManager {
public:
    using RouteListCallback = void(*)(const char* routes[], uint8_t count);
    using RouteLoadCallback = void(*)(const Protocol::RouteData& route);
    using StatusCallback = void(*)(bool connected, const char* ip);

    WifiManager();
    ~WifiManager();

    bool begin(RouteListCallback list_cb, RouteLoadCallback load_cb, StatusCallback status_cb);
    void end();
    void loop();

    bool isConnected() const { return _connected; }
    bool isAPMode() const { return _ap_mode; }
    const char* getIP() const { return _ip_str; }

    // Scan for WiFi networks
    void scanNetworks();

    // Switch between AP and Station mode
    void setAPMode(bool enable);
    bool connectToWiFi(const char* ssid, const char* pass);

    // Get stored routes list
    void refreshRouteList();

private:
    AsyncWebServer* _server = nullptr;
    
    RouteListCallback _list_callback = nullptr;
    RouteLoadCallback _load_callback = nullptr;
    StatusCallback _status_callback = nullptr;

    bool _ap_mode = true;
    bool _connected = false;
    bool _initialized = false;
    bool _scan_requested = false;
    char _ip_str[16] = "0.0.0.0";
    char _ap_ssid[32] = "NavDisplay-AP";
    char _ap_pass[64] = "navigate123";

    // Web handlers
    void handleRoot(AsyncWebServerRequest* request);
    void handleUpload(AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool is_final);
    void handleStatus(AsyncWebServerRequest* request);
    void handleRouteList(AsyncWebServerRequest* request);
    void handleRouteDelete(AsyncWebServerRequest* request);
    void handleRouteLoad(AsyncWebServerRequest* request);
    void handleNotFound(AsyncWebServerRequest* request);

    // Route storage
    bool saveRoute(const Protocol::RouteData& route, String& route_id);
    bool loadRoute(const char* route_id, Protocol::RouteData& route);
    void deleteRoute(const char* route_id);
    void listRoutes(String routes[], uint8_t& count);

    // GPX parsing
    bool parseGPX(const String& gpx_content, Protocol::RouteData& route);

    // JSON parsing (phone app format)
    bool parseRouteJSON(const String& json_content, Protocol::RouteData& route);

    static constexpr const char* ROUTES_DIR = "/routes";
};