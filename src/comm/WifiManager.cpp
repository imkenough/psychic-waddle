#include "WifiManager.h"
#include <ArduinoJson.h>
#include <FS.h>

// HTML page stored in flash (PROGMEM)
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>NavDisplay - Route Upload</title>
    <style>
        body { font-family: Arial, sans-serif; max-width: 600px; margin: 20px auto; padding: 20px; background: #1a1a2e; color: #eee; }
        h1 { color: #00d4ff; text-align: center; }
        .upload-area { border: 2px dashed #00d4ff; border-radius: 10px; padding: 40px; text-align: center; margin: 20px 0; background: #16213e; }
        .upload-area.dragover { border-color: #00ff88; background: #0f3460; }
        input[type=file] { display: none; }
        .btn { background: #00d4ff; color: #1a1a2e; border: none; padding: 12px 24px; border-radius: 5px; font-size: 16px; cursor: pointer; width: 100%; margin-top: 10px; }
        .btn:hover { background: #00ff88; }
        .btn:disabled { background: #555; cursor: not-allowed; }
        .routes-list { margin-top: 30px; }
        .route-item { background: #16213e; border-radius: 8px; padding: 15px; margin: 10px 0; display: flex; justify-content: space-between; align-items: center; }
        .route-info { flex: 1; }
        .route-name { font-weight: bold; color: #00d4ff; }
        .route-meta { font-size: 12px; color: #888; margin-top: 5px; }
        .btn-delete { background: #ff4444; color: white; border: none; padding: 8px 16px; border-radius: 4px; cursor: pointer; font-size: 12px; }
        .btn-load { background: #00ff88; color: #1a1a2e; border: none; padding: 8px 16px; border-radius: 4px; cursor: pointer; font-size: 12px; margin-left: 10px; }
        .status { text-align: center; padding: 10px; margin: 10px 0; border-radius: 5px; display: none; }
        .status.success { background: #0f3460; color: #00ff88; display: block; }
        .status.error { background: #3d0f0f; color: #ff4444; display: block; }
        .progress { width: 100%; height: 4px; background: #16213e; border-radius: 2px; overflow: hidden; display: none; }
        .progress-bar { height: 100%; background: #00d4ff; width: 0%; transition: width 0.3s; }
    </style>
</head>
<body>
    <h1>NavDisplay - Route Upload</h1>
    
    <div class="upload-area" id="dropZone">
        <p>Drag &amp; drop GPX or JSON route file here</p>
        <p>or <label for="fileInput" style="color: #00d4ff; cursor: pointer;">click to browse</label></p>
        <input type="file" id="fileInput" accept=".gpx,.json" onchange="handleFileSelect(this.files)">
        <button class="btn" id="uploadBtn" onclick="uploadFile()" disabled>Upload Route</button>
        <div class="progress" id="progress"><div class="progress-bar" id="progressBar"></div></div>
    </div>

    <div id="status" class="status"></div>

    <div class="routes-list">
        <h2>Saved Routes</h2>
        <div id="routesList">Loading...</div>
    </div>

    <script>
        let selectedFile = null;
        const dropZone = document.getElementById('dropZone');
        const fileInput = document.getElementById('fileInput');
        const uploadBtn = document.getElementById('uploadBtn');
        const progress = document.getElementById('progress');
        const progressBar = document.getElementById('progressBar');
        const status = document.getElementById('status');
        const routesList = document.getElementById('routesList');

        dropZone.addEventListener('dragover', (e) => { e.preventDefault(); dropZone.classList.add('dragover'); });
        dropZone.addEventListener('dragleave', () => dropZone.classList.remove('dragover'));
        dropZone.addEventListener('drop', (e) => { e.preventDefault(); dropZone.classList.remove('dragover'); handleFileSelect(e.dataTransfer.files); });

        function handleFileSelect(files) {
            if (files.length === 0) return;
            selectedFile = files[0];
            const ext = selectedFile.name.split('.').pop().toLowerCase();
            if (ext !== 'gpx' && ext !== 'json') {
                showStatus('Only .gpx and .json files allowed', true);
                return;
            }
            uploadBtn.disabled = false;
            uploadBtn.textContent = 'Upload ' + selectedFile.name;
            showStatus('Selected: ' + selectedFile.name + ' (' + (selectedFile.size/1024).toFixed(1) + ' KB)');
        }

        async function uploadFile() {
            if (!selectedFile) return;
            uploadBtn.disabled = true;
            progress.style.display = 'block';
            progressBar.style.width = '0%';

            const formData = new FormData();
            formData.append('route', selectedFile);

            try {
                const response = await fetch('/api/route', {
                    method: 'POST',
                    body: formData
                });
                const result = await response.json();
                if (response.ok) {
                    showStatus('Route "' + result.name + '" saved (' + result.turns + ' turns)');
                    loadRoutes();
                } else {
                    showStatus('Error: ' + (result.error || 'Upload failed'), true);
                }
            } catch (e) {
                showStatus('Upload failed: ' + e.message, true);
            }
            uploadBtn.disabled = false;
            progress.style.display = 'none';
        }

        function loadRoutes() {
            fetch('/api/routes')
                .then(r => r.json())
                .then(data => {
                    if (data.routes.length === 0) {
                        routesList.innerHTML = '<p style="text-align:center;color:#888;">No routes saved yet</p>';
                        return;
                    }
                    routesList.innerHTML = data.routes.map(r => 
                        '<div class="route-item">'
                        + '<div class="route-info">'
                        + '<div class="route-name">' + r.name + '</div>'
                        + '<div class="route-meta">' + r.turns + ' turns - ' + r.size + ' bytes - ' + r.id + '</div>'
                        + '</div>'
                        + '<button class="btn-load" onclick="loadRoute(\'' + r.id + '\')">Load</button>'
                        + '<button class="btn-delete" onclick="deleteRoute(\'' + r.id + '\')">Delete</button>'
                        + '</div>'
                    ).join('');
                });
        }

        async function loadRoute(id) {
            try {
                const response = await fetch('/api/route/' + id + '/load', { method: 'POST' });
                const result = await response.json();
                if (response.ok) {
                    showStatus('Route loaded on device!');
                } else {
                    showStatus('Error: ' + (result.error || 'Load failed'), true);
                }
            } catch (e) {
                showStatus('Load failed: ' + e.message, true);
            }
        }

        async function deleteRoute(id) {
            if (!confirm('Delete this route?')) return;
            try {
                const response = await fetch('/api/route/' + id, { method: 'DELETE' });
                if (response.ok) {
                    showStatus('Route deleted');
                    loadRoutes();
                } else {
                    showStatus('Delete failed', true);
                }
            } catch (e) {
                showStatus('Delete failed: ' + e.message, true);
            }
        }

        function showStatus(msg, isError) {
            status.textContent = msg;
            status.className = 'status ' + (isError ? 'error' : 'success');
            setTimeout(() => { status.className = 'status'; }, 5000);
        }

        loadRoutes();
    </script>
</body>
</html>
)rawliteral";

WifiManager::WifiManager() {}

WifiManager::~WifiManager() {
    end();
}

bool WifiManager::begin(RouteListCallback list_cb, RouteLoadCallback load_cb, StatusCallback status_cb) {
    if (_initialized) return true;

    _list_callback = list_cb;
    _load_callback = load_cb;
    _status_callback = status_cb;

    // Initialize SPIFFS
    if (!SPIFFS.begin(true)) {
        Serial.println("[WiFi] SPIFFS mount failed!");
        return false;
    }

    // Create routes directory
    if (!SPIFFS.exists(ROUTES_DIR)) {
        SPIFFS.mkdir(ROUTES_DIR);
    }

    // Load config
    _ap_mode = Config::instance().get().comm.wifi_ap_mode;
    strlcpy(_ap_ssid, Config::instance().get().comm.wifi_ap_ssid, sizeof(_ap_ssid));
    strlcpy(_ap_pass, Config::instance().get().comm.wifi_ap_pass, sizeof(_ap_pass));

    // Setup WiFi
    if (_ap_mode) {
        WiFi.mode(WIFI_AP);
        WiFi.softAP(_ap_ssid, _ap_pass);
        IPAddress ap_ip = WiFi.softAPIP();
        snprintf(_ip_str, sizeof(_ip_str), "%d.%d.%d.%d", ap_ip[0], ap_ip[1], ap_ip[2], ap_ip[3]);
        Serial.printf("[WiFi] AP mode: %s (%s)\n", _ap_ssid, _ip_str);
        _connected = true;
    } else {
        WiFi.mode(WIFI_STA);
        const char* ssid = Config::instance().get().comm.wifi_ssid;
        const char* pass = Config::instance().get().comm.wifi_pass;
        if (ssid[0]) {
            WiFi.begin(ssid, pass);
            Serial.printf("[WiFi] Connecting to %s...\n", ssid);
        }
    }

    // Setup web server
    _server = new AsyncWebServer(80);

    // Serve index.html
    _server->on("/", HTTP_GET, [this](AsyncWebServerRequest* request) { handleRoot(request); });
    
    // API endpoints
    _server->on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* request) { handleStatus(request); });
    _server->on("/api/routes", HTTP_GET, [this](AsyncWebServerRequest* request) { handleRouteList(request); });
    _server->on("/api/route", HTTP_POST, 
        [this](AsyncWebServerRequest* request) { handleUpload(request, "", 0, nullptr, 0, false); },
        [this](AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool is_final) { 
            handleUpload(request, filename, index, data, len, is_final); 
        }
    );
    _server->on("/api/route", HTTP_GET, [this](AsyncWebServerRequest* request) { handleRouteList(request); });
    
    // Route load/delete (with dynamic ID)
    _server->on("/api/route/", HTTP_ANY, [this](AsyncWebServerRequest* request) {
        String path = request->url();
        if (path.endsWith("/load")) {
            handleRouteLoad(request);
        } else if (request->method() == HTTP_DELETE) {
            handleRouteDelete(request);
        } else {
            request->send(404);
        }
    });

    _server->onNotFound([this](AsyncWebServerRequest* request) { handleNotFound(request); });

    _server->begin();
    Serial.println("[WiFi] Web server started on port 80");

    // Initial route list
    refreshRouteList();

    _initialized = true;
    return true;
}

void WifiManager::end() {
    if (!_initialized) return;
    
    if (_server) {
        _server->end();
        delete _server;
        _server = nullptr;
    }
    
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    
    _initialized = false;
    _connected = false;
    Serial.println("[WiFi] Stopped");
}

void WifiManager::loop() {
    // Check WiFi connection status in STA mode
    if (!_ap_mode && _initialized) {
        bool was_connected = _connected;
        _connected = (WiFi.status() == WL_CONNECTED);
        
        if (_connected && !was_connected) {
            IPAddress ip = WiFi.localIP();
            snprintf(_ip_str, sizeof(_ip_str), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
            Serial.printf("[WiFi] Connected: %s\n", _ip_str);
            if (_status_callback) _status_callback(true, _ip_str);
        } else if (!_connected && was_connected) {
            Serial.println("[WiFi] Disconnected");
            if (_status_callback) _status_callback(false, "0.0.0.0");
        }
    }
    
    // Handle async WiFi scan results
    if (_scan_requested) {
        int n = WiFi.scanComplete();
        if (n >= 0) {
            _scan_requested = false;
            Serial.printf("[WiFi] Found %d networks:\n", n);
            for (int i = 0; i < n; i++) {
                Serial.printf("  %d: %s (%ddBm) %s\n", i+1, WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "OPEN" : "SECURED");
            }
        }
    }
}

void WifiManager::scanNetworks() {
    Serial.println("[WiFi] Scanning...");
    WiFi.scanNetworks(true);  // Async scan
    // Results will be available via WiFi.scanComplete() in loop()
    _scan_requested = true;
}

void WifiManager::setAPMode(bool enable) {
    _ap_mode = enable;
    Config::instance().get().comm.wifi_ap_mode = enable;
    Config::instance().save();
    
    if (enable) {
        WiFi.mode(WIFI_AP);
        WiFi.softAP(_ap_ssid, _ap_pass);
        IPAddress ap_ip = WiFi.softAPIP();
        snprintf(_ip_str, sizeof(_ip_str), "%d.%d.%d.%d", ap_ip[0], ap_ip[1], ap_ip[2], ap_ip[3]);
        _connected = true;
        Serial.printf("[WiFi] Switched to AP mode: %s\n", _ip_str);
    } else {
        WiFi.mode(WIFI_STA);
        const char* ssid = Config::instance().get().comm.wifi_ssid;
        const char* pass = Config::instance().get().comm.wifi_pass;
        if (ssid[0]) {
            WiFi.begin(ssid, pass);
            _connected = false;
            Serial.printf("[WiFi] Switched to STA mode, connecting to %s...\n", ssid);
        }
    }
    if (_status_callback) _status_callback(_connected, _ip_str);
}

bool WifiManager::connectToWiFi(const char* ssid, const char* pass) {
    if (!ssid || !ssid[0]) return false;
    
    Config::instance().setWiFiCreds(ssid, pass);
    _ap_mode = false;
    setAPMode(false);
    return true;
}

void WifiManager::refreshRouteList() {
    String routes[20];
    uint8_t count = 0;
    listRoutes(routes, count);
    
    if (_list_callback) {
        const char* route_ptrs[20];
        for (uint8_t i = 0; i < count; i++) route_ptrs[i] = routes[i].c_str();
        _list_callback(route_ptrs, count);
    }
}

// Web Handlers

void WifiManager::handleRoot(AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(200, "text/html", INDEX_HTML);
    request->send(response);
}

void WifiManager::handleUpload(AsyncWebServerRequest* request, String filename, size_t index, uint8_t* data, size_t len, bool is_final) {
    static String upload_buffer;
    
    if (index == 0) {
        upload_buffer = "";
        upload_buffer.reserve(10240);
    }
    
    if (data && len > 0) {
        upload_buffer += String((char*)data, len);
    }
    
    if (is_final) {
        Protocol::RouteData route;
        bool parsed = false;
        
        // Try JSON first
        if (upload_buffer.startsWith("{")) {
            parsed = parseRouteJSON(upload_buffer, route);
        }
        // Try GPX
        else if (upload_buffer.indexOf("<gpx") >= 0 || upload_buffer.indexOf("<?xml") >= 0) {
            parsed = parseGPX(upload_buffer, route);
        }
        
        if (!parsed) {
            request->send(400, "application/json", "{\"error\":\"Invalid file format. Use GPX or JSON.\"}");
            return;
        }
        
        String route_id;
        if (!saveRoute(route, route_id)) {
            request->send(500, "application/json", "{\"error\":\"Failed to save route\"}");
            return;
        }
        
        // Notify callback
        if (_load_callback) _load_callback(route);
        
        // Response
        String resp = "{\"name\":\"" + String(route.name) + "\",\"turns\":" + String(route.turn_count) + ",\"id\":\"" + route_id + "\"}";
        request->send(200, "application/json", resp);
        
        // Refresh list
        refreshRouteList();
    }
}

void WifiManager::handleStatus(AsyncWebServerRequest* request) {
    JsonDocument doc;
    doc["wifi_mode"] = _ap_mode ? "AP" : "STA";
    doc["connected"] = _connected;
    doc["ip"] = _ip_str;
    doc["ap_ssid"] = _ap_ssid;
    doc["free_heap"] = ESP.getFreeHeap();
    
    String routes_dir = ROUTES_DIR;
    File dir = SPIFFS.open(routes_dir);
    int route_count = 0;
    if (dir) {
        File entry = dir.openNextFile();
        while (entry) {
            route_count++;
            entry.close();
            entry = dir.openNextFile();
        }
        dir.close();
    }
    doc["routes_count"] = route_count;
    
    String output;
    serializeJson(doc, output);
    request->send(200, "application/json", output);
}

void WifiManager::handleRouteList(AsyncWebServerRequest* request) {
    String routes[20];
    uint8_t count = 0;
    listRoutes(routes, count);
    
    JsonDocument doc;
    JsonArray arr = doc["routes"].to<JsonArray>();
    
    for (uint8_t i = 0; i < count; i++) {
        JsonObject obj = arr.add<JsonObject>();
        String r = routes[i];
        int underscore = r.lastIndexOf('_');
        int dot = r.lastIndexOf('.');
        String name = (underscore > 0) ? r.substring(0, underscore) : r;
        String id = (underscore > 0 && dot > underscore) ? r.substring(underscore + 1, dot) : r;
        
        File f = SPIFFS.open(String(ROUTES_DIR) + "/" + r);
        obj["id"] = id;
        obj["name"] = name;
        obj["size"] = f.size();
        obj["turns"] = 0;
        f.close();
    }
    
    String output;
    serializeJson(doc, output);
    request->send(200, "application/json", output);
}

void WifiManager::handleRouteDelete(AsyncWebServerRequest* request) {
    String path = request->url();
    String id = path.substring(String("/api/route/").length());
    id.replace("/", "");
    
    deleteRoute(id.c_str());
    refreshRouteList();
    request->send(200, "application/json", "{\"success\":true}");
}

void WifiManager::handleRouteLoad(AsyncWebServerRequest* request) {
    String path = request->url();
    String prefix = "/api/route/";
    String suffix = "/load";
    int start = path.indexOf(prefix);
    if (start >= 0) {
        start += prefix.length();
        int end = path.indexOf(suffix, start);
        if (end > start) {
            String id = path.substring(start, end);
            
            Protocol::RouteData route;
            if (loadRoute(id.c_str(), route)) {
                if (_load_callback) _load_callback(route);
                request->send(200, "application/json", "{\"success\":true,\"name\":\"" + String(route.name) + "\"}");
                return;
            }
        }
    }
    request->send(404, "application/json", "{\"error\":\"Route not found\"}");
}

void WifiManager::handleNotFound(AsyncWebServerRequest* request) {
    request->send(404, "text/plain", "Not found");
}

// Route Storage

bool WifiManager::saveRoute(const Protocol::RouteData& route, String& route_id) {
    route_id = String(millis()) + "_" + String(random(1000, 9999));
    String safe_name = route.name;
    safe_name.replace(" ", "_");
    safe_name.replace("/", "_");
    
    String filename = String(ROUTES_DIR) + "/" + safe_name + "_" + route_id + ".json";
    
    File f = SPIFFS.open(filename, FILE_WRITE);
    if (!f) {
        Serial.println("[WiFi] Failed to open route file for writing");
        return false;
    }
    
    JsonDocument doc;
    doc["name"] = route.name;
    doc["created"] = millis();
    JsonArray turns = doc["turns"].to<JsonArray>();
    
    for (uint8_t i = 0; i < route.turn_count; i++) {
        JsonObject t = turns.add<JsonObject>();
        t["lat"] = route.turns[i].lat;
        t["lon"] = route.turns[i].lon;
        t["dist"] = route.turns[i].distance_m;
        t["dir"] = route.turns[i].direction;
        t["street"] = route.turns[i].street;
    }
    
    serializeJson(doc, f);
    f.close();
    
    Serial.printf("[WiFi] Route saved: %s (%d turns)\n", filename.c_str(), route.turn_count);
    return true;
}

bool WifiManager::loadRoute(const char* route_id, Protocol::RouteData& route) {
    File dir = SPIFFS.open(ROUTES_DIR);
    if (!dir) return false;
    
    String target_id = route_id;
    String filepath;
    
    while (true) {
        File entry = dir.openNextFile();
        if (!entry) break;
        
        String name = entry.name();
        if (name.indexOf(target_id) >= 0 && name.endsWith(".json")) {
            filepath = String(ROUTES_DIR) + "/" + name;
            entry.close();
            break;
        }
        entry.close();
    }
    dir.close();
    
    if (filepath.isEmpty()) return false;
    
    File f = SPIFFS.open(filepath, FILE_READ);
    if (!f) return false;
    
    String content = f.readString();
    f.close();
    
    return parseRouteJSON(content, route);
}

void WifiManager::deleteRoute(const char* route_id) {
    File dir = SPIFFS.open(ROUTES_DIR);
    if (!dir) return;
    
    String target_id = route_id;
    
    while (true) {
        File entry = dir.openNextFile();
        if (!entry) break;
        
        String name = entry.name();
        if (name.indexOf(target_id) >= 0 && name.endsWith(".json")) {
            String filepath = String(ROUTES_DIR) + "/" + name;
            entry.close();
            SPIFFS.remove(filepath);
            Serial.printf("[WiFi] Route deleted: %s\n", filepath.c_str());
            break;
        }
        entry.close();
    }
    dir.close();
}

void WifiManager::listRoutes(String routes[], uint8_t& count) {
    count = 0;
    File dir = SPIFFS.open(ROUTES_DIR);
    if (!dir) return;
    
    while (count < 20) {
        File entry = dir.openNextFile();
        if (!entry) break;
        
        String name = entry.name();
        if (name.endsWith(".json")) {
            routes[count++] = name;
        }
        entry.close();
    }
    dir.close();
}

// GPX Parsing

bool WifiManager::parseGPX(const String& gpx_content, Protocol::RouteData& route) {
    memset(&route, 0, sizeof(route));
    strlcpy(route.name, "GPX Route", sizeof(route.name));
    
    int pos = 0;
    int trkpt_count = 0;
    double prev_lat = 0, prev_lon = 0;
    bool has_prev = false;
    
    while (true) {
        int trkpt_start = gpx_content.indexOf("<trkpt", pos);
        if (trkpt_start < 0) break;
        
        int lat_start = gpx_content.indexOf("lat=\"", trkpt_start);
        int lon_start = gpx_content.indexOf("lon=\"", trkpt_start);
        if (lat_start < 0 || lon_start < 0) break;
        
        lat_start += 5;
        lon_start += 5;
        
        int lat_end = gpx_content.indexOf("\"", lat_start);
        int lon_end = gpx_content.indexOf("\"", lon_start);
        if (lat_end < 0 || lon_end < 0) break;
        
        double lat = gpx_content.substring(lat_start, lat_end).toDouble();
        double lon = gpx_content.substring(lon_start, lon_end).toDouble();
        
        if (has_prev) {
            double dlat = (lat - prev_lat) * DEG_TO_RAD;
            double dlon = (lon - prev_lon) * DEG_TO_RAD;
            double a = sin(dlat/2) * sin(dlat/2) + cos(prev_lat * DEG_TO_RAD) * cos(lat * DEG_TO_RAD) * sin(dlon/2) * sin(dlon/2);
            double c = 2 * atan2(sqrt(a), sqrt(1-a));
            double dist_m = 6371000 * c;
            
            if (dist_m > 5 && trkpt_count < 50) {
                double bearing = atan2(sin(dlon) * cos(lat * DEG_TO_RAD), 
                                     cos(prev_lat * DEG_TO_RAD) * sin(lat * DEG_TO_RAD) - 
                                     sin(prev_lat * DEG_TO_RAD) * cos(lat * DEG_TO_RAD) * cos(dlon));
                bearing = bearing * RAD_TO_DEG;
                if (bearing < 0) bearing += 360;
                
                const char* dir = "straight";
                if (bearing > 315 || bearing <= 45) dir = "right";
                else if (bearing > 45 && bearing <= 135) dir = "uturn";
                else if (bearing > 135 && bearing <= 225) dir = "left";
                else if (bearing > 225 && bearing <= 315) dir = "straight";
                
                route.turns[trkpt_count].lat = lat;
                route.turns[trkpt_count].lon = lon;
                route.turns[trkpt_count].distance_m = (uint16_t)dist_m;
                strlcpy(route.turns[trkpt_count].direction, dir, sizeof(route.turns[trkpt_count].direction));
                snprintf(route.turns[trkpt_count].street, sizeof(route.turns[trkpt_count].street), "Turn %d", trkpt_count + 1);
                trkpt_count++;
            }
        }
        
        prev_lat = lat;
        prev_lon = lon;
        has_prev = true;
        pos = trkpt_start + 6;
    }
    
    route.turn_count = trkpt_count;
    return trkpt_count > 0;
}

// JSON Parsing

bool WifiManager::parseRouteJSON(const String& json_content, Protocol::RouteData& route) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, json_content);
    if (err) {
        Serial.printf("[WiFi] JSON parse error: %s\n", err.c_str());
        return false;
    }
    
    // Check if it's our route format (has "cmd" and "data") or direct route format
    if (doc["cmd"] == "route" && doc["data"]) {
        return parseRouteJSON(doc["data"].as<String>(), route);
    }
    
    memset(&route, 0, sizeof(route));
    const char* name = doc["name"];
    if (name) strlcpy(route.name, name, sizeof(route.name));
    else strlcpy(route.name, "Unnamed Route", sizeof(route.name));
    
    JsonArray turns = doc["turns"].as<JsonArray>();
    if (!turns) return false;
    
    route.turn_count = 0;
    for (JsonVariant turn : turns) {
        if (route.turn_count >= 50) break;
        
        Protocol::RouteData::Turn& t = route.turns[route.turn_count];
        t.lat = turn["lat"] | 0.0;
        t.lon = turn["lon"] | 0.0;
        t.distance_m = turn["dist"] | 0;
        
        const char* dir = turn["dir"];
        if (dir) strlcpy(t.direction, dir, sizeof(t.direction));
        else strcpy(t.direction, "straight");
        
        const char* street = turn["street"];
        if (street) strlcpy(t.street, street, sizeof(t.street));
        else t.street[0] = '\0';
        
        route.turn_count++;
    }
    
    return route.turn_count > 0;
}